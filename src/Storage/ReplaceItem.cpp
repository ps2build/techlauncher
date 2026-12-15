#include "Storage/ReplaceItem.h"

#include "Core/Crc32.h"
#include "Core/Log.h"
#include "Storage/BlockRead.h"
#include "Platform/Deadline.h"
#include "Storage/FileTree.h"
#include "Storage/ReplaceFlow.h"
#include "Storage/TreeCopy.h"
#include "Storage/TreeDelete.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Storage
{
    namespace
    {
        constexpr usize BLOCK_BYTES = 32 * 1024;
        constexpr u32 TEMPORARY_ATTEMPTS = 100;

        // The IOP reads into these blocks by DMA, thus their addresses are aligned.
        alignas(64) u8 sourceBlock[BLOCK_BYTES];
        alignas(64) u8 temporaryBlock[BLOCK_BYTES];

        struct Verification
        {
            Path First;
            Path Second;
            u64 Offset = 0;
            u64 Size = 0;
            u32 SourceCrc = Core::CRC32_START;
            u32 TemporaryCrc = Core::CRC32_START;
        };

        ReplaceFlow flow;
        bool isStageBegun = false;
        bool wasStopped = false;
        bool isTemporaryLeft = false;
        Path source;
        Path destination;
        Path temporary;
        TreeStats planned;
        Verification verification;

        // The stages after the removal of the old file ignore a stop request. `FinishReplaceCritical` bounds them.
        Transfer uninterruptible;

        bool IsFileOfSize(const Path& path, const u64 size)
        {
            EntryInfo info;
            if (!ReadDetails(path, info)) return false;

            return info.Kind == EntryKind::FILE && info.Size == size;
        }

        // Returns false if the file cannot be read. `count` is the number of bytes that were read.
        bool ReadBlockAt(const Path& path, const u64 offset, u8* const block, usize& count)
        {
            const int file = open(path.CStr(), O_RDONLY);
            if (file < 0) return false;

            const bool isRead = lseek(file, static_cast<off_t>(offset), SEEK_SET) == static_cast<off_t>(offset);
            const usize piece = ReadPieceOf(path.View(), BLOCK_BYTES);
            const int result = isRead ? ReadPieces(file, block, BLOCK_BYTES, piece) : -1;

            close(file);
            count = result > 0 ? static_cast<usize>(result) : 0;
            return result >= 0;
        }

        Path ChooseTemporary()
        {
            const Path folder = ParentOf(destination.View());

            for (u32 attempt = 0; attempt < TEMPORARY_ATTEMPTS; attempt++)
            {
                const Path candidate = JoinPath(folder.View(), TemporaryName(attempt).View());
                if (!PathExists(candidate)) return candidate;
            }

            return Path();
        }

        void BeginVerification(const Path& first, const Path& second)
        {
            verification = Verification();
            verification.First = first;
            verification.Second = second;
            verification.Size = planned.Bytes;
        }

        TreeResult StepVerification()
        {
            if (verification.Offset == 0 && !IsFileOfSize(verification.Second, verification.Size))
            {
                Core::Log("Storage: The size of %s is not %llu bytes", verification.Second.CStr(),
                          static_cast<unsigned long long>(verification.Size));
                return TreeResult::FAILED;
            }

            usize sourceCount = 0;
            usize temporaryCount = 0;
            if (!ReadBlockAt(verification.First, verification.Offset, sourceBlock, sourceCount) ||
                !ReadBlockAt(verification.Second, verification.Offset, temporaryBlock, temporaryCount))
            {
                Core::Log("Storage: Failed to read back %s", verification.Second.CStr());
                return TreeResult::FAILED;
            }

            verification.SourceCrc = Core::UpdateCrc32(verification.SourceCrc, {sourceBlock, sourceCount});
            verification.TemporaryCrc = Core::UpdateCrc32(verification.TemporaryCrc, {temporaryBlock, temporaryCount});
            verification.Offset += sourceCount;

            if (sourceCount != temporaryCount) return TreeResult::FAILED;
            if (sourceCount != 0 && verification.Offset < verification.Size) return TreeResult::PENDING;

            const bool isSame = verification.Offset == verification.Size &&
                                Core::FinishCrc32(verification.SourceCrc) == Core::FinishCrc32(verification.TemporaryCrc);
            if (!isSame)
            {
                Core::Log("Storage: The read-back of %s does not match %s", verification.Second.CStr(),
                          verification.First.CStr());
            }

            return isSame ? TreeResult::DONE : TreeResult::FAILED;
        }

        TreeResult DiscardTemporary()
        {
            if (!PathExists(temporary)) return TreeResult::DONE;

            return RemoveTree(temporary, nullptr);
        }

        void BeginStage()
        {
            switch (flow.Stage)
            {
                case ReplaceStage::COPY_TEMP: BeginCopy(source, temporary, planned); break;
                case ReplaceStage::VERIFY: BeginVerification(source, temporary); break;
                case ReplaceStage::REMOVE_OLD: BeginDelete(destination); break;
                case ReplaceStage::COPY_FINAL: BeginCopy(temporary, destination, planned); break;
                case ReplaceStage::VERIFY_FINAL: BeginVerification(temporary, destination); break;
                case ReplaceStage::REMOVE_FINAL: BeginDelete(destination); break;
                case ReplaceStage::REMOVE_TEMP: BeginDelete(temporary); break;
                case ReplaceStage::DISCARD_TEMP:
                case ReplaceStage::ENDED: break;
            }

            isStageBegun = true;
        }

        TreeResult StepStage(Transfer& copyProgress, Transfer& quiet)
        {
            switch (flow.Stage)
            {
                case ReplaceStage::COPY_TEMP: return StepCopy(copyProgress);
                case ReplaceStage::VERIFY: return IsStopRequested(quiet) ? TreeResult::STOPPED : StepVerification();
                case ReplaceStage::REMOVE_OLD: return StepDelete(uninterruptible);
                case ReplaceStage::COPY_FINAL: return StepCopy(uninterruptible);
                case ReplaceStage::VERIFY_FINAL: return StepVerification();
                case ReplaceStage::REMOVE_FINAL: return StepDelete(uninterruptible);
                case ReplaceStage::REMOVE_TEMP: return StepDelete(quiet);
                case ReplaceStage::DISCARD_TEMP: return DiscardTemporary();
                case ReplaceStage::ENDED: break;
            }

            return TreeResult::DONE;
        }

        void LogOutcome()
        {
            if (flow.Outcome == ReplaceOutcome::TEMP_KEPT)
            {
                isTemporaryLeft = true;
                Core::Log("Storage: The old %s is removed and the new file stays in %s", destination.CStr(),
                          temporary.CStr());
            }

            if (flow.Outcome == ReplaceOutcome::OLD_KEPT)
            {
                Core::Log("Storage: The old %s is kept", destination.CStr());
            }
        }

        TreeResult ResultOfEnd()
        {
            if (flow.Outcome == ReplaceOutcome::REPLACED) return TreeResult::DONE;

            LogOutcome();
            return wasStopped ? TreeResult::STOPPED : TreeResult::FAILED;
        }

        void NoteTemporaryRemoval(const TreeResult result)
        {
            if (result != TreeResult::FAILED) return;

            isTemporaryLeft = true;
            Core::Log("Storage: Failed to remove %s", temporary.CStr());
        }

        // A stop leaves the discard of the temporary file, and this runs it at once.
        void FinishStop()
        {
            wasStopped = true;
            AbortReplace(flow);

            if (flow.Stage != ReplaceStage::DISCARD_TEMP) return;

            NoteTemporaryRemoval(DiscardTemporary());
            FinishStage(flow, true);
        }

        bool IsTemporaryStage()
        {
            return flow.Stage == ReplaceStage::REMOVE_TEMP || flow.Stage == ReplaceStage::DISCARD_TEMP;
        }

        // The old file is not removed before a stop request. After that, the stages run to the end.
        TreeResult StopBeforeRemoval()
        {
            isStageBegun = false;
            FinishStop();
            return ResultOfEnd();
        }

        bool IsStopBeforeRemoval(const Transfer& quiet)
        {
            return flow.Stage == ReplaceStage::REMOVE_OLD && IsStopRequested(quiet);
        }
    }

    void BeginReplace(const Path& newSource, const Path& newDestination, const TreeStats& newPlanned)
    {
        flow = ReplaceFlow();
        isStageBegun = false;
        wasStopped = false;
        isTemporaryLeft = false;
        verification = Verification();
        source = newSource;
        destination = newDestination;
        planned = newPlanned;
        temporary = ChooseTemporary();

        if (temporary.IsEmpty()) Core::Log("Storage: No free temporary name next to %s", destination.CStr());
    }

    TreeResult StepReplace(Transfer& copyProgress, Transfer& quiet)
    {
        if (temporary.IsEmpty()) return TreeResult::FAILED;

        if (!isStageBegun && IsStopBeforeRemoval(quiet)) return StopBeforeRemoval();

        if (!isStageBegun) BeginStage();

        const TreeResult result = StepStage(copyProgress, quiet);
        if (result == TreeResult::PENDING) return TreeResult::PENDING;

        isStageBegun = false;
        if (IsTemporaryStage() && result != TreeResult::STOPPED) NoteTemporaryRemoval(result);

        if (result == TreeResult::STOPPED)
        {
            FinishStop();
            return ResultOfEnd();
        }

        FinishStage(flow, result == TreeResult::DONE);
        return IsReplaceEnded(flow) ? ResultOfEnd() : TreeResult::PENDING;
    }

    TreeResult SuspendReplace()
    {
        const bool isCopying = flow.Stage == ReplaceStage::COPY_TEMP || flow.Stage == ReplaceStage::COPY_FINAL;
        if (!isStageBegun || !isCopying) return TreeResult::PENDING;

        return SuspendCopy();
    }

    void CancelReplace()
    {
        const bool isCopying = flow.Stage == ReplaceStage::COPY_TEMP || flow.Stage == ReplaceStage::COPY_FINAL;
        if (isStageBegun && isCopying) CancelCopy();

        const bool isDeleting = flow.Stage == ReplaceStage::REMOVE_OLD || flow.Stage == ReplaceStage::REMOVE_FINAL ||
                                flow.Stage == ReplaceStage::REMOVE_TEMP;
        if (isStageBegun && isDeleting) CancelDelete();

        isStageBegun = false;
        FinishStop();
    }

    bool IsReplaceInCriticalSection()
    {
        return IsReplaceCritical(flow) && (flow.Stage != ReplaceStage::REMOVE_OLD || isStageBegun);
    }

    TreeResult FinishReplaceCritical(Transfer& copyProgress, Transfer& quiet, const u32 milliseconds)
    {
        const u32 start = Platform::ReadCycleCount();
        TreeResult result = TreeResult::PENDING;

        while (result == TreeResult::PENDING && IsReplaceInCriticalSection())
        {
            if (Platform::HasElapsed(start, Platform::ReadCycleCount(), milliseconds))
            {
                Core::Log("Storage: The replace of %s did not end in %u ms", destination.CStr(),
                          static_cast<unsigned>(milliseconds));
                return TreeResult::PENDING;
            }

            result = StepReplace(copyProgress, quiet);
        }

        return result;
    }

    bool IsTemporaryLeftBehind()
    {
        return isTemporaryLeft;
    }
}
