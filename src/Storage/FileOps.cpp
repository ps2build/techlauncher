#include "Storage/FileOps.h"

#include "Core/Log.h"
#include "Platform/Lock.h"
#include "Storage/AppDiscovery.h"
#include "Storage/FileTree.h"
#include "Storage/Monitor.h"
#include "Storage/OperationPlan.h"
#include "Storage/TreeSupport.h"
#include "Storage/ReplaceItem.h"
#include "Storage/TreeCopy.h"
#include "Storage/TreeDelete.h"
#include "Storage/Worker.h"

#include <sys/stat.h>


namespace Storage
{
    namespace
    {
        struct OperationRequest
        {
            OperationKind Kind = OperationKind::COPY;
            ItemList Items;
            Path Destination;

            // The name of the first item at its place. It is empty if each item keeps its name.
            Core::FixedString<128> TargetName;

            // True if an existing file can be replaced by a file.
            bool ReplaceExisting = false;
        };

        enum class Outcome : u8
        {
            COMPLETE,
            FAILED,
            STOPPED,
        };

        // The lock guards `pending`, `hasPending`, `progress`, `result` and `finishedCount`. The frame thread writes `pending`.
        // The worker writes the others.
        Platform::Lock lock;
        OperationRequest pending;
        bool hasPending = false;
        OperationProgress progress;
        volatile u32 finishedCount = 0;
        OperationResult result = OperationResult::NONE;
        OperationKind resultKind = OperationKind::COPY;
        Core::FixedString<48> reason;

        // Only the frame thread uses this value.
        u32 seenFinishedCount = 0;

        enum class Phase : u8
        {
            IDLE,
            PLAN,
            RUN,
        };

        // A move first copies an item, and then removes its source.
        enum class Stage : u8
        {
            COPYING,
            REMOVING,
        };

        // A launch or a power off waits at most this long for a replace to finish after its old file is removed. The
        // frame thread waits the same time at most.
        constexpr u32 CRITICAL_MILLISECONDS = 5000;

        // The worker does this many steps of one operation in one tick. A step is one block or one entry. The other
        // services of the worker run between the ticks.
        constexpr u32 STEPS_PER_TICK = 8;

        // Only the worker thread uses these values. They keep the operation between the ticks.
        OperationRequest job;
        OperationPlan plan;
        u32 doneCount = 0;
        Phase phase = Phase::IDLE;
        usize planIndex = 0;
        usize runIndex = 0;
        bool isItemOpen = false;
        Stage stage = Stage::COPYING;
        Path itemSource;
        bool isTemporaryLeft = false;
        const char* failReason = "Failed";
        Verdict firstSkip = Verdict::OK;
        Transfer transfer;
        Transfer silent;

        const char* VerbOf(const OperationKind kind)
        {
            if (kind == OperationKind::COPY) return "Copy";
            if (kind == OperationKind::MOVE) return "Move";
            if (kind == OperationKind::RENAME) return "Rename";

            return kind == OperationKind::MAKE_FOLDER ? "Make folder" : "Delete";
        }

        bool CopiesItems(const OperationKind kind)
        {
            return kind == OperationKind::COPY || kind == OperationKind::MOVE || kind == OperationKind::RENAME;
        }

        bool RemovesSource(const OperationKind kind)
        {
            return kind == OperationKind::MOVE || kind == OperationKind::RENAME;
        }

        std::string_view TargetNameOf(const usize index)
        {
            return job.TargetName.IsEmpty() ? job.Items.Names[index].View() : job.TargetName.View();
        }

        bool HasDestination(const OperationKind kind)
        {
            return kind != OperationKind::REMOVE;
        }

        void ArmPending(const OperationKind kind, const std::string_view destination, const std::string_view targetName,
                        const bool replaceExisting)
        {
            pending.Kind = kind;
            pending.Destination.Assign(destination);
            pending.TargetName.Assign(targetName);
            pending.ReplaceExisting = replaceExisting;
            hasPending = true;
        }

        bool Queue(const OperationKind kind, const ItemList& items, const std::string_view destination,
                   const bool replaceExisting)
        {
            const Platform::ScopedLock scope(lock);

            if (hasPending) return false;

            pending.Items = items;
            ArmPending(kind, destination, "", replaceExisting);
            return true;
        }

        // The item list is built in place, because a second `ItemList` is more than 260 KB.
        bool QueueOneItem(const OperationKind kind, const std::string_view folder, const std::string_view name,
                          const std::string_view targetName)
        {
            const Platform::ScopedLock scope(lock);

            if (hasPending) return false;

            ResetItems(pending.Items, folder);
            if (!AddItem(pending.Items, name)) return false;

            ArmPending(kind, folder, targetName, false);
            return true;
        }

        bool TakeJob()
        {
            const Platform::ScopedLock scope(lock);

            if (!hasPending) return false;

            job = pending;
            hasPending = false;

            progress = OperationProgress();
            progress.IsActive = true;
            progress.Kind = job.Kind;
            if (job.Items.Count != 0) progress.Name.Assign(TargetNameOf(0));
            result = OperationResult::NONE;
            reason.Clear();

            const std::string_view where = HasDestination(job.Kind) ? job.Destination.View() : job.Items.Folder.View();
            progress.HasDevice = FindDevice(where, progress.Device);
            return true;
        }

        void ReportProgress(const std::string_view name, const u64 bytesDone)
        {
            const Platform::ScopedLock scope(lock);

            progress.Name.Assign(name);
            progress.BytesDone = bytesDone;
        }

        void PublishTotal(const u64 total)
        {
            const Platform::ScopedLock scope(lock);

            progress.BytesTotal = total;
        }

        // The launch handshake waits for the worker. The operation ends at its next step, or in
        // `StopFileOperationForLaunch`.
        bool IsLaunchWaiting()
        {
            return IsWorkerPauseRequested();
        }

        Verdict JudgeNewName(const std::string_view name, const bool exists)
        {
            DeviceId device = {};
            const bool hasDevice = FindDevice(job.Destination.View(), device);

            return JudgeName(name, hasDevice, device, exists);
        }

        // A file replaces a file only if the operation asks for it.
        bool CanReplace(const Path& source, const Path& target)
        {
            return job.ReplaceExisting && IsFile(source) && IsFile(target);
        }

        Verdict JudgeNewFolder(const usize index)
        {
            const std::string_view name = job.Items.Names[index].View();
            const Path folder = JoinPath(job.Destination.View(), name);

            if (folder.IsCut()) return Verdict::PATH_TOO_LONG;

            return JudgeNewName(name, PathExists(folder));
        }

        // The verdict for the source and, if the operation has a destination, for the place of the item there.
        // `isReplace` is true if the item replaces a file that exists.
        Verdict JudgeItem(const Path& source, const usize index, const TreeStats& stats, bool& isReplace)
        {
            isReplace = false;

            const Verdict sourceVerdict = JudgeSource(source.View(), stats);
            if (sourceVerdict != Verdict::OK || !HasDestination(job.Kind)) return sourceVerdict;

            const std::string_view name = TargetNameOf(index);
            if (!job.TargetName.IsEmpty() && JudgeNewName(name, false) != Verdict::OK) return JudgeNewName(name, false);

            const Path target = JoinPath(job.Destination.View(), name);
            const bool exists = PathExists(target);
            isReplace = exists && CanReplace(source, target);

            Placement placement;
            placement.ItemPath = source.View();
            placement.DestinationFolder = job.Destination.View();
            placement.DestinationPath = target.View();
            placement.HasDevice = FindDevice(job.Destination.View(), placement.Device);
            placement.Exists = exists && !isReplace;

            return JudgePlacement(placement, stats);
        }

        // `COMPLETE` means that the item is measured. A new folder has nothing to measure.
        Outcome MeasureItem(const Path& source, TreeStats& stats)
        {
            if (job.Kind == OperationKind::MAKE_FOLDER) return Outcome::COMPLETE;

            const TreeResult measured = MeasureTree(source, stats, IsLaunchWaiting);
            if (measured == TreeResult::STOPPED) return Outcome::STOPPED;

            if (measured != TreeResult::FAILED) return Outcome::COMPLETE;

            failReason = "Read failed";
            return Outcome::FAILED;
        }

        u64 SizeOfOldFile(const usize index)
        {
            EntryInfo info;
            const Path target = JoinPath(job.Destination.View(), TargetNameOf(index));

            return ReadDetails(target, info) ? info.Size : 0;
        }

        u64 RoomNeededFor(const usize index, const TreeStats& stats)
        {
            const u64 bytes = plan.Replaces[index] ? ReplaceRoomNeeded(stats.Bytes, SizeOfOldFile(index)) : stats.Bytes;

            return IsMemoryCardPath(job.Destination.View()) ? CardRoomNeeded(bytes, stats) : bytes;
        }

        // The free space that the monitor reads from a memory card is exact. The file system does not report it.
        bool FreeRoomOf(const Path& folder, u64& free)
        {
            DeviceId device = {};
            u32 bytes = 0;

            if (FindDevice(folder.View(), device) && FreeBytesOf(device, bytes))
            {
                free = bytes;
                return true;
            }

            return FreeSpaceOf(folder, free);
        }

        // `COMPLETE` means that the item is judged. The item can be skipped.
        Outcome PlanItem(const usize index)
        {
            const Path source = JoinPath(job.Items.Folder.View(), job.Items.Names[index].View());

            TreeStats stats;
            const Outcome measured = MeasureItem(source, stats);
            if (measured != Outcome::COMPLETE) return measured;

            plan.Stats[index] = stats;

            if (job.Kind == OperationKind::MAKE_FOLDER)
            {
                plan.Verdicts[index] = JudgeNewFolder(index);
            }
            else
            {
                plan.Verdicts[index] = JudgeItem(source, index, stats, plan.Replaces[index]);
            }

            if (plan.Verdicts[index] != Verdict::OK)
            {
                Core::Log("Storage: Skipped %s, %s", source.CStr(), DescribeVerdict(plan.Verdicts[index]));
                if (plan.Skipped == 0) firstSkip = plan.Verdicts[index];
                plan.Skipped++;
                return Outcome::COMPLETE;
            }

            plan.TotalBytes += stats.Bytes;
            plan.RoomBytes += RoomNeededFor(index, stats);
            return Outcome::COMPLETE;
        }

        bool HasRoomForPlan()
        {
            if (!HasDestination(job.Kind)) return true;

            u64 free = 0;
            const bool isKnown = FreeRoomOf(job.Destination, free);
            if (HasRoom(plan.RoomBytes, isKnown, free)) return true;

            failReason = IsMemoryCardPath(job.Destination.View()) ? "Card full" : "No room";

            Core::Log("Storage: No room on %s for %llu bytes, %llu bytes are free", job.Destination.CStr(),
                      static_cast<unsigned long long>(plan.RoomBytes), static_cast<unsigned long long>(free));
            return false;
        }

        void BeginItem()
        {
            const std::string_view name = job.Items.Names[runIndex].View();
            itemSource = JoinPath(job.Items.Folder.View(), name);
            stage = Stage::COPYING;

            if (job.Kind == OperationKind::REMOVE)
            {
                BeginDelete(itemSource);
                return;
            }

            if (job.Kind == OperationKind::MAKE_FOLDER) return;

            const Path target = JoinPath(job.Destination.View(), TargetNameOf(runIndex));

            if (plan.Replaces[runIndex])
            {
                BeginReplace(itemSource, target, plan.Stats[runIndex]);
                return;
            }

            BeginCopy(itemSource, target, plan.Stats[runIndex]);
        }

        // A move removes the source only after a copy that has the files and bytes that the plan measured. The removal
        // does not add to the progress.
        TreeResult BeginMoveRemoval()
        {
            BeginDelete(itemSource);
            stage = Stage::REMOVING;
            return TreeResult::PENDING;
        }

        TreeResult StepItem()
        {
            if (job.Kind == OperationKind::REMOVE) return StepDelete(transfer);
            if (job.Kind == OperationKind::MAKE_FOLDER) return MakeFolder(itemSource) ? TreeResult::DONE : TreeResult::FAILED;
            if (stage == Stage::REMOVING) return StepDelete(silent);

            const TreeResult copied = plan.Replaces[runIndex] ? StepReplace(transfer, silent) : StepCopy(transfer);
            if (copied != TreeResult::PENDING && plan.Replaces[runIndex] && IsTemporaryLeftBehind()) isTemporaryLeft = true;
            if (copied != TreeResult::DONE || !RemovesSource(job.Kind)) return copied;

            return BeginMoveRemoval();
        }

        OperationResult ResultOf(const Outcome outcome)
        {
            if (isTemporaryLeft) return OperationResult::TEMPORARY_KEPT;

            return outcome == Outcome::COMPLETE ? OperationResult::DONE : OperationResult::FAILED;
        }

        void FinishJob(const Outcome outcome)
        {
            const Platform::ScopedLock scope(lock);

            progress = OperationProgress();
            result = ResultOf(outcome);
            resultKind = job.Kind;
            reason = outcome == Outcome::FAILED ? Core::FixedString<48>(failReason) : DescribeSkips(plan.Skipped, firstSkip);
            finishedCount = finishedCount + 1;
        }

        void RescanDevice(const std::string_view where)
        {
            DeviceId device = {};
            if (FindDevice(where, device)) RequestAppRescan(device);
        }

        void RescanAffectedDevices()
        {
            if (doneCount == 0) return;

            if (HasDestination(job.Kind)) RescanDevice(job.Destination.View());
            if (job.Kind != OperationKind::COPY) RescanDevice(job.Items.Folder.View());
        }

        void LogOutcome(const Outcome outcome)
        {
            const char* const result = outcome == Outcome::COMPLETE ? "finished"
                                       : outcome == Outcome::FAILED ? "stopped on an error"
                                                                    : "stopped for a launch";

            Core::Log("Storage: %s %s, %u of %u items done, %u skipped", VerbOf(job.Kind), result,
                      static_cast<unsigned>(doneCount), static_cast<unsigned>(job.Items.Count),
                      static_cast<unsigned>(plan.Skipped));
        }

        void EndJob(const Outcome outcome)
        {
            LogOutcome(outcome);
            RescanAffectedDevices();
            FinishJob(outcome);

            isItemOpen = false;
            phase = Phase::IDLE;
        }

        void FailRun()
        {
            failReason = job.Kind == OperationKind::REMOVE ? "Delete failed" : "Write failed";
            EndJob(Outcome::FAILED);
        }

        bool StartJob()
        {
            if (IsLaunchWaiting()) return false;

            if (!TakeJob()) return false;

            doneCount = 0;
            isTemporaryLeft = false;
            failReason = "Failed";
            firstSkip = Verdict::OK;
            ResetPlan(plan);
            transfer = Transfer();
            transfer.OnProgress = ReportProgress;
            transfer.ShouldStop = IsLaunchWaiting;
            silent = Transfer();
            silent.ShouldStop = IsLaunchWaiting;

            planIndex = 0;
            phase = Phase::PLAN;
            return true;
        }

        bool CanChangeDevices()
        {
            const bool changesSource = job.Kind == OperationKind::REMOVE || RemovesSource(job.Kind);

            if (HasDestination(job.Kind) && !IsWritablePath(job.Destination.View())) return false;

            return !changesSource || IsWritablePath(job.Items.Folder.View());
        }

        // Measures one item. After the last item, checks the room and starts the run.
        void AdvancePlan()
        {
            if (planIndex == 0 && !CanChangeDevices())
            {
                failReason = "Read only";
                EndJob(Outcome::FAILED);
                return;
            }

            if (planIndex < job.Items.Count)
            {
                const Outcome outcome = PlanItem(planIndex);

                if (outcome == Outcome::COMPLETE) planIndex++;
                if (outcome != Outcome::COMPLETE) EndJob(outcome);
                return;
            }

            if (!HasRoomForPlan())
            {
                EndJob(Outcome::FAILED);
                return;
            }

            PublishTotal(plan.TotalBytes);
            runIndex = 0;
            phase = Phase::RUN;
        }

        // Returns false if every item is done. Starts the item if it is new.
        bool SelectItem()
        {
            while (runIndex < job.Items.Count && plan.Verdicts[runIndex] != Verdict::OK)
            {
                runIndex++;
            }

            if (runIndex >= job.Items.Count) return false;

            if (!isItemOpen) BeginItem();

            isItemOpen = true;
            return true;
        }

        // A running copy holds no file or folder between two ticks, because the memory card driver has 3 handles.
        TreeResult SuspendItem()
        {
            const bool isCopying = isItemOpen && CopiesItems(job.Kind) && stage == Stage::COPYING;
            if (!isCopying) return TreeResult::PENDING;

            return plan.Replaces[runIndex] ? SuspendReplace() : SuspendCopy();
        }

        void CancelItem()
        {
            if (job.Kind == OperationKind::MAKE_FOLDER) return;

            if (job.Kind == OperationKind::REMOVE || stage == Stage::REMOVING)
            {
                CancelDelete();
                return;
            }

            if (plan.Replaces[runIndex])
            {
                CancelReplace();
                return;
            }

            CancelCopy();
        }

        bool IsReplacingItem()
        {
            return job.Kind != OperationKind::REMOVE && job.Kind != OperationKind::MAKE_FOLDER &&
                   stage == Stage::COPYING && plan.Replaces[runIndex];
        }

        // A replace whose old file is removed ends first, for at most `CRITICAL_MILLISECONDS`. Other items stop at once.
        void StopRunningItem()
        {
            if (IsReplacingItem() && IsReplaceInCriticalSection())
            {
                const TreeResult finished = FinishReplaceCritical(transfer, silent, CRITICAL_MILLISECONDS);

                if (finished == TreeResult::DONE) doneCount++;
                if (IsTemporaryLeftBehind()) isTemporaryLeft = true;
                if (finished != TreeResult::PENDING) return;
            }

            CancelItem();
            if (IsReplacingItem() && IsTemporaryLeftBehind()) isTemporaryLeft = true;
        }

        void AdvanceRun()
        {
            for (u32 step = 0; step < STEPS_PER_TICK; step++)
            {
                if (!SelectItem())
                {
                    EndJob(Outcome::COMPLETE);
                    return;
                }

                const TreeResult result = StepItem();
                if (result == TreeResult::PENDING) continue;

                if (result != TreeResult::DONE)
                {
                    if (result == TreeResult::FAILED) FailRun();
                    if (result != TreeResult::FAILED) EndJob(Outcome::STOPPED);
                    return;
                }

                doneCount++;
                runIndex++;
                isItemOpen = false;
            }

            if (SuspendItem() == TreeResult::FAILED) FailRun();
        }
    }

    bool CanAcceptOperation()
    {
        const Platform::ScopedLock scope(lock);

        return !hasPending;
    }

    bool SubmitOperation(const OperationKind kind, const ItemList& items, const std::string_view destination,
                         const bool replaceExisting)
    {
        return Queue(kind, items, destination, replaceExisting);
    }

    bool SubmitRename(const std::string_view folder, const std::string_view name, const std::string_view newName)
    {
        return QueueOneItem(OperationKind::RENAME, folder, name, newName);
    }

    bool SubmitMakeFolder(const std::string_view folder, const std::string_view name)
    {
        return QueueOneItem(OperationKind::MAKE_FOLDER, folder, name, "");
    }

    OperationProgress ProgressOfOperation()
    {
        const Platform::ScopedLock scope(lock);

        return progress;
    }

    bool TakeFinishedOperation()
    {
        if (seenFinishedCount == finishedCount) return false;

        seenFinishedCount = finishedCount;
        return true;
    }

    OperationResult ResultOfLastOperation()
    {
        const Platform::ScopedLock scope(lock);

        return result;
    }

    OperationKind KindOfLastOperation()
    {
        const Platform::ScopedLock scope(lock);

        return resultKind;
    }

    Core::FixedString<48> ReasonOfLastOperation()
    {
        const Platform::ScopedLock scope(lock);

        return reason;
    }

    void StopFileOperationForLaunch()
    {
        if (phase == Phase::IDLE) return;

        if (phase == Phase::RUN && isItemOpen) StopRunningItem();

        EndJob(Outcome::STOPPED);
    }

    void HaltFileOperationForPowerOff()
    {
        StopFileOperationForLaunch();

        const Platform::ScopedLock scope(lock);

        hasPending = false;
    }

    void ServiceFileOperation()
    {
        if (phase == Phase::IDLE && !StartJob()) return;

        if (phase == Phase::PLAN)
        {
            AdvancePlan();
            return;
        }

        AdvanceRun();
    }
}
