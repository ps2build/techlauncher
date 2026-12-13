#pragma once

#include "Core/FixedString.h"
#include "Storage/Device.h"
#include "Storage/ItemList.h"

#include <string_view>

namespace Storage
{
    enum class OperationKind : u8
    {
        COPY,

        // Copies the items, and then removes the sources. A device here has no rename.
        MOVE,
        REMOVE,

        // Gives one file or folder a new name in its folder. No device here can rename, thus it copies the item to the
        // new name and then removes the old item. The device needs room for the copy.
        RENAME,

        // Makes one new folder.
        MAKE_FOLDER,
    };

    // What the worker does now. The frame thread reads it for the button strip.
    struct OperationProgress
    {
        bool IsActive = false;
        OperationKind Kind = OperationKind::COPY;

        // The file that the worker works on. Before the first file, it is the name of the first item.
        Core::FixedString<128> Name;

        // The device of the destination folder. For `REMOVE`, the device of the items. Do not use it if `HasDevice` is
        // false.
        bool HasDevice = false;
        DeviceId Device = DeviceId::MEMORY_CARD_1;

        u64 BytesDone = 0;
        u64 BytesTotal = 0;
    };

    // How the last operation ended. A new operation sets `NONE`.
    enum class OperationResult : u8
    {
        NONE,
        DONE,
        FAILED,

        // A safe replace left its temporary file on the device. The log has its path.
        TEMPORARY_KEPT,
    };

    // The frame thread calls these functions.

    // The worker does one operation at a time and keeps one more. This is false if both places are taken.
    [[nodiscard]] bool CanAcceptOperation();

    // Queues an operation. `destination` is the folder for `COPY` and `MOVE`, and it is not used for `REMOVE`. The
    // function copies the items. An item whose name exists in the destination is skipped and logged. If
    // `replaceExisting` is true, a file replaces a file that has its name, as in ReplaceItem.h. Folders are still
    // skipped. Returns false if the queue is full.
    bool SubmitOperation(OperationKind kind, const ItemList& items, std::string_view destination,
                         bool replaceExisting = false);

    // Queue a `RENAME` of the file or folder `name` in `folder`, or a `MAKE_FOLDER` of `name` in `folder`. The name
    // rules of TransferRules.h apply, and a name that exists is skipped and logged. Return false if the queue is full.
    bool SubmitRename(std::string_view folder, std::string_view name, std::string_view newName);
    bool SubmitMakeFolder(std::string_view folder, std::string_view name);

    [[nodiscard]] OperationProgress ProgressOfOperation();

    [[nodiscard]] OperationResult ResultOfLastOperation();

    // Returns true one time after each operation that ended, also an operation that stopped on an error.
    [[nodiscard]] bool TakeFinishedOperation();

    // The kind of the operation that `ResultOfLastOperation` tells about.
    [[nodiscard]] OperationKind KindOfLastOperation();

    // The short text for the result line: why the last operation failed, or how many items it skipped. It is empty if
    // the operation did neither.
    [[nodiscard]] Core::FixedString<48> ReasonOfLastOperation();

    // The worker thread calls this function when a launch pause is requested, before it reports that it is idle. It
    // ends a running or planning operation as stopped and closes all handles. A safe replace whose old file is
    // removed runs on for 5 s at most, because a stop would leave the file missing under its name. A partial copy of more than
    // `CLEANUP_ENTRY_LIMIT` entries (CopyResume.h) stays on the device and is logged. The queued operation stays queued and starts
    // after the worker resumes.
    void StopFileOperationForLaunch();

    // The worker thread calls this function before a power off. It stops the operation as for a launch, and drops the
    // queued operation.
    void HaltFileOperationForPowerOff();

    // The worker thread calls this function one time in each tick. It does a bounded part of the queued operation and
    // keeps the state for the next tick. A launch request ends the operation at its next step. The operation then
    // removes the item that it did not finish copying.
    void ServiceFileOperation();
}
