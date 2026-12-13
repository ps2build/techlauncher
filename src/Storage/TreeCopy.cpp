#include "Storage/TreeCopy.h"

#include "Core/FixedString.h"
#include "Core/Log.h"
#include "Storage/CopyResume.h"
#include "Storage/FileTree.h"
#include "Storage/TransferRules.h"
#include "Storage/TreeDelete.h"

#include <cerrno>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Storage
{
    namespace
    {
        constexpr usize BLOCK_BYTES = 64 * 1024;
        constexpr usize MAX_FRAMES = MAX_TREE_DEPTH + 1;

        // The IOP reads into and writes from this block by DMA, thus its address is aligned.
        alignas(64) u8 block[BLOCK_BYTES];

        using EntryName = Core::FixedString<128>;

        struct Frame
        {
            DIR* Directory = nullptr;
            Path Source;
            Path Destination;

            // The entries that the copy took from this folder. A reopened folder skips this many.
            u32 Consumed = 0;

            // The name of the last entry that the copy took from this folder. A reopened folder must have it at the
            // place `Consumed`.
            EntryName Last;
        };

        // The path of one frame is 272 bytes, thus all frames are static.
        Frame frames[MAX_FRAMES];
        usize frameCount = 0;

        // The entry that `StepCopy` opens next.
        bool hasEntry = false;
        Path entrySource;
        Path entryDestination;

        // A file is active from its open to its last block. Between two ticks a file on a memory card is closed, and
        // `input` and `output` are -1.
        bool isFileActive = false;
        int input = -1;
        int output = -1;
        Path openSource;
        Path openFile;
        FileResume fileResume;

        // The first thing that the copy made. Only a copy that made it removes it on a failure.
        Path root;
        bool isRootMade = false;
        PartialCopy partial;

        TreeTotals totals;
        TreeStats planned;

        // The stop check of the last `StepCopy`. A removal uses it to see a launch request.
        bool (*stopCheck)() = nullptr;

        bool IsLaunchWaiting()
        {
            return stopCheck != nullptr && stopCheck();
        }

        bool CloseFiles()
        {
            bool isClosed = true;

            if (input >= 0) close(input);
            if (output >= 0) isClosed = IsCloseSuccessful(close(output));

            input = -1;
            output = -1;
            return isClosed;
        }

        void CloseFolder(Frame& frame)
        {
            if (frame.Directory != nullptr) closedir(frame.Directory);

            frame.Directory = nullptr;
        }

        void CloseFolders()
        {
            for (usize i = 0; i < frameCount; i++)
            {
                CloseFolder(frames[i]);
            }

            frameCount = 0;
        }

        // A memory card folder is closed and reopened, because an open folder uses one of the 3 card handles.
        void SuspendCardFolders()
        {
            for (usize i = 0; i < frameCount; i++)
            {
                if (IsMemoryCardPath(frames[i].Source.View())) CloseFolder(frames[i]);
            }
        }

        // A bounded removal has at most `CLEANUP_ENTRY_LIMIT` entries and runs to its end. An unbounded removal stops
        // at the next entry if a launch is requested.
        void RemovePartialCopy(const bool isBounded)
        {
            Core::Log("Storage: Removing the partial copy %s", root.CStr());

            const TreeResult removed = RemoveTree(root, isBounded ? nullptr : IsLaunchWaiting);
            if (removed == TreeResult::FAILED) Core::Log("Storage: Failed to remove the partial copy %s", root.CStr());

            if (removed == TreeResult::STOPPED)
            {
                Core::Log("Storage: The removal of the partial copy %s stopped for a launch, the entries that are left "
                          "stay on the device, the copy made %u files and %u folders",
                          root.CStr(), static_cast<unsigned>(partial.Files), static_cast<unsigned>(partial.Folders));
            }
        }

        void LogLeftPartialCopy()
        {
            Core::Log("Storage: Left the partial copy %s, it has %u files, %u folders and %llu bytes, the limit is %u "
                      "entries",
                      root.CStr(), static_cast<unsigned>(partial.Files), static_cast<unsigned>(partial.Folders),
                      static_cast<unsigned long long>(partial.Bytes), static_cast<unsigned>(CLEANUP_ENTRY_LIMIT));

            if (isFileActive)
            {
                Core::Log("Storage: The file %s is cut at %llu bytes", openFile.CStr(),
                          static_cast<unsigned long long>(fileResume.Offset));
            }
        }

        // A bounded end is for a launch. The frame thread waits, thus a large partial copy stays on the device. The end
        // is also bounded if a launch is requested now.
        TreeResult EndCopy(const TreeResult result, const bool isLaunchEnd)
        {
            const bool isBounded = isLaunchEnd || IsLaunchWaiting();
            const bool isCleanup = result != TreeResult::DONE && isRootMade;
            const bool isRemoved = partial.IsRemovable(isBounded);

            if (isCleanup && !isRemoved) LogLeftPartialCopy();

            (void)CloseFiles();
            CloseFolders();
            hasEntry = false;
            isFileActive = false;

            if (isCleanup && isRemoved) RemovePartialCopy(isBounded);

            isRootMade = false;
            partial = PartialCopy();
            return result;
        }

        bool IsCardFileOpen()
        {
            if (!isFileActive || input < 0) return false;

            return IsMemoryCardPath(openSource.View()) || IsMemoryCardPath(openFile.View());
        }

        bool SeekTo(const int file, const u64 offset, const int origin)
        {
            return lseek(file, static_cast<off_t>(offset), origin) == static_cast<off_t>(offset);
        }

        // The output is opened without `O_CREAT` and `O_TRUNC`, thus the card and the USB driver keep its bytes.
        TreeResult ReopenFile()
        {
            input = open(openSource.CStr(), O_RDONLY);
            if (input < 0 || !SeekTo(input, fileResume.Offset, SEEK_SET))
            {
                Core::Log("Storage: Failed to reopen %s at %llu", openSource.CStr(),
                          static_cast<unsigned long long>(fileResume.Offset));
                return TreeResult::FAILED;
            }

            output = open(openFile.CStr(), O_WRONLY);
            if (output < 0)
            {
                Core::Log("Storage: Failed to reopen %s", openFile.CStr());
                return TreeResult::FAILED;
            }

            const off_t size = lseek(output, 0, SEEK_END);
            if (size < 0 || !fileResume.IsOutputSizeValid(static_cast<u64>(size)))
            {
                Core::Log("Storage: %s has not the %llu bytes that the copy wrote", openFile.CStr(),
                          static_cast<unsigned long long>(fileResume.Offset));
                return TreeResult::FAILED;
            }

            return TreeResult::PENDING;
        }

        TreeResult OpenFile(const Path& source, const Path& destination, Transfer& transfer)
        {
            ReportTransfer(transfer, destination);

            input = open(source.CStr(), O_RDONLY);
            if (input < 0)
            {
                Core::Log("Storage: Failed to open %s", source.CStr());
                return TreeResult::FAILED;
            }

            output = open(destination.CStr(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
            if (output < 0)
            {
                Core::Log("Storage: Failed to create %s", destination.CStr());
                return TreeResult::FAILED;
            }

            if (frameCount == 0) isRootMade = true;

            partial.Files++;
            isFileActive = true;
            openSource = source;
            openFile = destination;
            fileResume = FileResume();
            return TreeResult::PENDING;
        }

        TreeResult PushFolder(const Path& source, const Path& destination)
        {
            if (frameCount >= MAX_FRAMES)
            {
                Core::Log("Storage: %s is deeper than %u levels and is not copied", source.CStr(),
                          static_cast<unsigned>(MAX_TREE_DEPTH));
                return TreeResult::FAILED;
            }

            if (mkdir(destination.CStr(), 0777) != 0)
            {
                Core::Log("Storage: Failed to create folder %s", destination.CStr());
                return TreeResult::FAILED;
            }

            if (frameCount == 0) isRootMade = true;

            partial.Folders++;

            if (IsMemoryCardPath(source.View())) SuspendCardFolders();

            DIR* const directory = opendir(source.CStr());
            if (directory == nullptr)
            {
                Core::Log("Storage: Failed to open %s", source.CStr());
                return TreeResult::FAILED;
            }

            frames[frameCount].Directory = directory;
            frames[frameCount].Source = source;
            frames[frameCount].Destination = destination;
            frames[frameCount].Consumed = 0;
            frames[frameCount].Last.Clear();
            frameCount++;
            return TreeResult::PENDING;
        }

        // Does not touch the destination of the root if it exists, thus a failure here removes nothing.
        TreeResult OpenEntry(Transfer& transfer)
        {
            hasEntry = false;

            if (entrySource.IsCut() || entryDestination.IsCut())
            {
                Core::Log("Storage: The path %s is too long and is not copied", entrySource.CStr());
                return TreeResult::FAILED;
            }

            if (frameCount == 0) root = entryDestination;

            if (PathExists(entryDestination))
            {
                Core::Log("Storage: %s exists and is not replaced", entryDestination.CStr());
                return TreeResult::FAILED;
            }

            struct stat details = {};
            if (!ReadDetails(entrySource, details)) return TreeResult::FAILED;

            if (S_ISDIR(details.st_mode)) return PushFolder(entrySource, entryDestination);

            return OpenFile(entrySource, entryDestination, transfer);
        }

        TreeResult FinishFile()
        {
            if (!CloseFiles())
            {
                Core::Log("Storage: Failed to write %s", openFile.CStr());
                return TreeResult::FAILED;
            }

            isFileActive = false;
            totals.Files++;
            return frameCount == 0 ? TreeResult::DONE : TreeResult::PENDING;
        }

        bool WriteBlock(const int count)
        {
            int written = 0;
            while (written < count)
            {
                const int step = static_cast<int>(write(output, block + written, static_cast<usize>(count - written)));
                if (step <= 0) return false;

                written += step;
            }

            return true;
        }

        TreeResult CopyBlock(Transfer& transfer)
        {
            if (input < 0)
            {
                const TreeResult reopened = ReopenFile();
                if (reopened != TreeResult::PENDING) return reopened;
            }

            const int count = static_cast<int>(read(input, block, BLOCK_BYTES));
            if (count < 0)
            {
                Core::Log("Storage: Failed to read for %s", openFile.CStr());
                return TreeResult::FAILED;
            }

            if (count == 0) return FinishFile();

            if (!WriteBlock(count))
            {
                Core::Log("Storage: Failed to write %s", openFile.CStr());
                return TreeResult::FAILED;
            }

            fileResume.Advance(static_cast<u64>(count));
            partial.Bytes += static_cast<u64>(count);
            transfer.BytesDone += static_cast<u64>(count);
            totals.Bytes += static_cast<u64>(count);
            ReportTransfer(transfer, openFile);
            return TreeResult::PENDING;
        }

        // A read error ends the folder with `errno` set. The end of the folder leaves `errno` at 0.
        const dirent* ReadEntry(DIR* const directory)
        {
            for (;;)
            {
                errno = 0;

                const dirent* const item = readdir(directory);
                if (item == nullptr || !IsNavigationEntry(item->d_name)) return item;
            }
        }

        TreeResult ReopenFolder(Frame& frame)
        {
            frame.Directory = opendir(frame.Source.CStr());
            if (frame.Directory == nullptr)
            {
                Core::Log("Storage: Failed to reopen %s", frame.Source.CStr());
                return TreeResult::FAILED;
            }

            DIR* const directory = frame.Directory;
            EntryName name;
            const auto readName = [directory, &name]() -> const char* {
                const dirent* const item = ReadEntry(directory);
                if (item == nullptr) return nullptr;

                name.Assign(item->d_name);
                return name.CStr();
            };
            const ResumeCheck check = SkipToResume(frame.Consumed, frame.Last.View(), readName);
            if (check == ResumeCheck::MATCHED) return TreeResult::PENDING;

            if (check == ResumeCheck::CHANGED)
            {
                Core::Log("Storage: %s has %s at place %u after the reopen, the copy took %s", frame.Source.CStr(),
                          name.CStr(), static_cast<unsigned>(frame.Consumed), frame.Last.CStr());
                return TreeResult::FAILED;
            }

            Core::Log("Storage: %s has less than %u entries after the reopen", frame.Source.CStr(),
                      static_cast<unsigned>(frame.Consumed));
            return TreeResult::FAILED;
        }

        TreeResult TakeNextEntry()
        {
            Frame& frame = frames[frameCount - 1];

            if (frame.Directory == nullptr)
            {
                const TreeResult reopened = ReopenFolder(frame);
                if (reopened != TreeResult::PENDING) return reopened;
            }

            const dirent* const item = ReadEntry(frame.Directory);
            if (item != nullptr)
            {
                frame.Consumed++;
                frame.Last.Assign(item->d_name);
                entrySource = JoinPath(frame.Source.View(), item->d_name);
                entryDestination = JoinPath(frame.Destination.View(), item->d_name);
                hasEntry = true;
                return TreeResult::PENDING;
            }

            const int error = errno;
            if (error != 0)
            {
                Core::Log("Storage: Failed to read folder %s, error %d", frame.Source.CStr(), error);
                return TreeResult::FAILED;
            }

            CloseFolder(frame);
            frameCount--;
            return frameCount == 0 ? TreeResult::DONE : TreeResult::PENDING;
        }
    }

    void BeginCopy(const Path& source, const Path& destination, const TreeStats& plan)
    {
        (void)EndCopy(TreeResult::DONE, false);

        totals = TreeTotals();
        planned = plan;
        stopCheck = nullptr;
        entrySource = source;
        entryDestination = destination;
        hasEntry = true;
    }

    TreeResult StepCopy(Transfer& transfer)
    {
        stopCheck = transfer.ShouldStop;

        if (IsStopRequested(transfer)) return EndCopy(TreeResult::STOPPED, true);

        TreeResult result = TreeResult::PENDING;
        if (isFileActive)
        {
            result = CopyBlock(transfer);
        }
        else
        {
            result = hasEntry ? OpenEntry(transfer) : TakeNextEntry();
        }

        if (result == TreeResult::DONE && !IsCopyComplete(planned, totals.Files, totals.Bytes))
        {
            Core::Log("Storage: %s is not complete, the copy has %u files and %llu bytes, the plan had %u and %llu",
                      root.CStr(), static_cast<unsigned>(totals.Files), static_cast<unsigned long long>(totals.Bytes),
                      static_cast<unsigned>(planned.Files), static_cast<unsigned long long>(planned.Bytes));
            result = TreeResult::FAILED;
        }

        return result == TreeResult::PENDING ? result : EndCopy(result, false);
    }

    TreeResult SuspendCopy()
    {
        if (IsCardFileOpen() && !CloseFiles())
        {
            Core::Log("Storage: Failed to write %s", openFile.CStr());
            return EndCopy(TreeResult::FAILED, false);
        }

        SuspendCardFolders();
        return TreeResult::PENDING;
    }

    void CancelCopy()
    {
        (void)EndCopy(TreeResult::STOPPED, true);
    }
}
