#include "Ui/FilesActions.h"

#include "Core/Log.h"
#include "Ui/ConfirmBody.h"
#include "Ui/ConfirmQuestion.h"
#include "Storage/Clipboard.h"
#include "Storage/Directory.h"
#include "Storage/FileName.h"
#include "Storage/FileOps.h"
#include "Storage/Path.h"
#include "Storage/Settings.h"
#include "Storage/TransferRules.h"
#include "Ui/PinMenu.h"

#include <algorithm>
#include <cstdio>

namespace Ui
{
    namespace
    {
        constexpr std::string_view SORT_LABEL = "Sort";
        constexpr std::string_view SORT_VALUES[] = {"Name", "Changed", "Size", "Title"};

        static_assert(std::size(SORT_VALUES) == static_cast<usize>(Storage::SortMode::COUNT));

        constexpr MenuRow COPY_ROW = {MenuAction::COPY, "Copy"};
        constexpr MenuRow MOVE_ROW = {MenuAction::MOVE, "Move"};
        constexpr MenuRow PASTE_ROW = {MenuAction::PASTE_HERE, "Paste here"};
        constexpr MenuRow RENAME_ROW = {MenuAction::RENAME, "Rename"};
        constexpr MenuRow HEX_ROW = {MenuAction::VIEW_AS_HEX, "View as hex"};
        constexpr MenuRow DELETE_ROW = {MenuAction::DELETE_ITEMS, "Delete"};
        constexpr MenuRow NEW_FOLDER_ROW = {MenuAction::NEW_FOLDER, "New folder"};

        enum class Naming : u8
        {
            RENAME,
            NEW_FOLDER,
        };

        // The lists are large, thus they are not on the stack. `menuTargets` is what the menu showed when it opened. The
        // actions use it, not the live listing. `pendingDelete` waits for the answer of the confirm dialog.
        Storage::ItemList menuTargets;
        Storage::ItemList pendingDelete;
        Storage::ItemList pendingReplace;
        Question question = Question::NONE;
        Naming naming = Naming::NEW_FOLDER;

        const Storage::Entry* FindListed(const std::string_view name)
        {
            if (Storage::StateOfListing() != Storage::ListingState::READY) return nullptr;

            const Storage::Listing& listing = Storage::CurrentListing();

            for (usize i = 0; i < listing.Count; i++)
            {
                if (Storage::CompareNames(listing.Entries[i].Name.View(), name) == 0) return &listing.Entries[i];
            }

            return nullptr;
        }

        bool IsSingleEntry(const Storage::ItemList& items)
        {
            return items.Count == 1 && FindListed(items.Names[0].View()) != nullptr;
        }

        bool IsSingleFile(const Storage::ItemList& items)
        {
            if (items.Count != 1) return false;

            const Storage::Entry* const entry = FindListed(items.Names[0].View());
            return entry != nullptr && !entry->IsDirectory;
        }

        bool IsInOpenFolder(const std::string_view folder)
        {
            return Storage::StateOfListing() == Storage::ListingState::READY &&
                   Storage::IsSamePath(Storage::CurrentListing().Folder.View(), folder);
        }

        // Marked rows, or the focused row if no row is marked. The folder of `items` is the open folder.
        void CollectTargets(const FilesState& state, Storage::ItemList& items)
        {
            const Storage::Listing& listing = Storage::CurrentListing();

            Storage::ResetItems(items, state.Folder.View());
            if (listing.Count == 0) return;

            if (state.Marks.Count == 0)
            {
                Storage::AddItem(items, listing.Entries[state.Focus].Name.View());
                return;
            }

            for (usize i = 0; i < listing.Count; i++)
            {
                if (IsMarked(state.Marks, static_cast<i32>(i))) Storage::AddItem(items, listing.Entries[i].Name.View());
            }
        }

        // The paste does nothing if every item is in the open folder already.
        bool CanPaste(const std::string_view folder)
        {
            if (Storage::IsClipboardEmpty() || !Storage::CanAcceptOperation()) return false;

            return !Storage::IsSamePath(Storage::ItemsOnClipboard().Folder.View(), folder);
        }

        usize AddRows(const FilesState& state, const Storage::Pin& pin, MenuRow (&rows)[MAX_MENU_ROWS])
        {
            usize count = 0;
            const bool isWritable = Storage::IsWritablePath(state.Folder.View());
            const bool canQueue = Storage::CanAcceptOperation() && isWritable;

            const bool hasTargets = menuTargets.Count > 0;

            const std::string_view sortValue = SORT_VALUES[static_cast<usize>(FilesSortOf(state))];
            rows[count++] = {MenuAction::VALUE_NEXT, SORT_LABEL, sortValue};
            if (hasTargets) rows[count++] = COPY_ROW;
            if (hasTargets && isWritable) rows[count++] = MOVE_ROW;
            if (isWritable && CanPaste(state.Folder.View())) rows[count++] = PASTE_ROW;
            if (canQueue && IsSingleEntry(menuTargets)) rows[count++] = RENAME_ROW;
            if (canQueue && hasTargets) rows[count++] = DELETE_ROW;
            if (canQueue) rows[count++] = NEW_FOLDER_ROW;
            if (IsSingleFile(menuTargets)) rows[count++] = HEX_ROW;

            MenuRow pinRow;
            if (state.Marks.Count <= 1 && !pin.File.IsEmpty() && FindPinRow(pin, pinRow)) rows[count++] = pinRow;

            return count;
        }

        // Steps the sort order and shows the new value in the row.
        void StepSort(const MenuAction action, FilesState& state, OptionsMenu& menu, const Storage::Pin& pin)
        {
            if (action != MenuAction::VALUE_PREVIOUS && action != MenuAction::VALUE_NEXT) return;

            state.SteppedSort = Storage::StepSortMode(FilesSortOf(state), action == MenuAction::VALUE_NEXT ? 1 : -1);
            state.IsSortStepped = true;

            MenuRow rows[MAX_MENU_ROWS];
            menu.Count = AddRows(state, pin, rows);
            std::copy(rows, rows + menu.Count, menu.Rows);
        }

        void OpenHexOfTarget(FilesState& state)
        {
            if (!IsSingleFile(menuTargets)) return;

            const Storage::Path path = Storage::JoinPath(menuTargets.Folder.View(), menuTargets.Names[0].View());
            if (!path.IsCut()) OpenHexView(state.Hex, path.View());
        }

        void SubmitPaste(const bool replaceExisting)
        {
            const std::string_view folder = menuTargets.Folder.View();
            if (!CanPaste(folder)) return;

            const bool isMove = Storage::ModeOfClipboard() == Storage::ClipboardMode::MOVE;
            const Storage::OperationKind kind = isMove ? Storage::OperationKind::MOVE : Storage::OperationKind::COPY;

            if (!Storage::SubmitOperation(kind, Storage::ItemsOnClipboard(), folder, replaceExisting))
            {
                Core::Log("Files: The operation queue is full");
                return;
            }

            if (isMove) Storage::ClearClipboard();
        }

        // The names on the clipboard that the open folder has already as a file. A folder is never replaced.
        void CollectConflicts(Storage::ItemList& conflicts)
        {
            const Storage::ItemList& clipboard = Storage::ItemsOnClipboard();

            Storage::ResetItems(conflicts, menuTargets.Folder.View());
            if (!IsInOpenFolder(menuTargets.Folder.View())) return;

            for (usize i = 0; i < clipboard.Count; i++)
            {
                const Storage::Entry* const listed = FindListed(clipboard.Names[i].View());

                if (listed != nullptr && !listed->IsDirectory) Storage::AddItem(conflicts, clipboard.Names[i].View());
            }
        }

        std::string_view DeviceLabelOf(const std::string_view folder)
        {
            Storage::DeviceId device = {};
            if (!Storage::FindDevice(folder, device)) return "this device";

            return Storage::Describe(device).Label;
        }

        void AskToReplace(ConfirmDialog& confirm)
        {
            char title[48];
            std::snprintf(title, sizeof(title), pendingReplace.Count == 1 ? "Replace %u item?" : "Replace %u items?",
                          static_cast<unsigned>(pendingReplace.Count));

            question = Question::REPLACE_ITEMS;
            const ConfirmText body = ReplaceBody(pendingReplace, DeviceLabelOf(menuTargets.Folder.View()));
            OpenConfirm(confirm, title, body.View(), "Replace", "Keep");
        }

        void Paste(ConfirmDialog& confirm)
        {
            if (!CanPaste(menuTargets.Folder.View())) return;

            CollectConflicts(pendingReplace);

            if (pendingReplace.Count == 0)
            {
                SubmitPaste(false);
                return;
            }

            AskToReplace(confirm);
        }

        void AskToDelete(ConfirmDialog& confirm)
        {
            pendingDelete = menuTargets;
            question = Question::DELETE_ITEMS;

            char title[48];
            std::snprintf(title, sizeof(title), pendingDelete.Count == 1 ? "Delete %u item?" : "Delete %u items?",
                          static_cast<unsigned>(pendingDelete.Count));

            const ConfirmText body = DeleteBody(pendingDelete, DeviceLabelOf(pendingDelete.Folder.View()));
            OpenConfirm(confirm, title, body.View(), "Delete", "Keep");
        }

        const char* LabelOfVerdict(const Storage::Verdict verdict)
        {
            if (verdict == Storage::Verdict::OK) return nullptr;
            if (verdict == Storage::Verdict::EXISTS) return "Exists";
            if (verdict == Storage::Verdict::NAME_EMPTY) return "Empty";

            return verdict == Storage::Verdict::NAME_TOO_LONG ? "Too long" : "Not valid";
        }

        // The renamed item matches its own name. The name is a conflict only if another item has it.
        bool IsOwnName(const Storage::Entry* const listed)
        {
            return naming == Naming::RENAME && listed != nullptr &&
                   Storage::CompareNames(listed->Name.View(), menuTargets.Names[0].View()) == 0;
        }

        const char* CheckName(const std::string_view text)
        {
            Storage::DeviceId device = {};
            const bool hasDevice = Storage::FindDevice(menuTargets.Folder.View(), device);
            const Storage::Entry* const listed = FindListed(text);
            const bool isOwn = IsOwnName(listed);

            if (isOwn && text != menuTargets.Names[0].View()) return "Same name";

            return LabelOfVerdict(Storage::JudgeName(text, hasDevice, device, listed != nullptr && !isOwn));
        }

        void AskForName(TextEntry& entry, const Naming kind)
        {
            Storage::DeviceId device = {};
            const bool hasDevice = Storage::FindDevice(menuTargets.Folder.View(), device);
            const bool isRename = kind == Naming::RENAME;

            naming = kind;
            OpenEntry(entry, isRename ? "Rename" : "New folder", isRename ? menuTargets.Names[0].View() : "",
                      Storage::NameLimitOf(hasDevice, device), Storage::IsNameCharacterValid, CheckName);
        }
    }

    void OpenFilesMenu(OptionsMenu& menu, const FilesState& state, const Storage::Pin& pin)
    {
        CollectTargets(state, menuTargets);

        MenuRow rows[MAX_MENU_ROWS];
        const usize count = AddRows(state, pin, rows);

        OpenMenu(menu, std::span<const MenuRow>(rows, count));

        if (state.Marks.Count == 0) return;

        char header[24];
        std::snprintf(header, sizeof(header), state.Marks.Count == 1 ? "%d marked item" : "%d marked items",
                      static_cast<int>(state.Marks.Count));
        SetMenuHeader(menu, header);
    }

    void RunFilesAction(const MenuAction action, FilesState& state, ConfirmDialog& confirm, TextEntry& entry,
                        OptionsMenu& menu, const Storage::Pin& pin)
    {
        StepSort(action, state, menu, pin);

        if (action == MenuAction::VIEW_AS_HEX) OpenHexOfTarget(state);

        if (action == MenuAction::COPY) Storage::SetClipboard(Storage::ClipboardMode::COPY, menuTargets);
        if (action == MenuAction::MOVE) Storage::SetClipboard(Storage::ClipboardMode::MOVE, menuTargets);
        if (action == MenuAction::PASTE_HERE) Paste(confirm);
        if (action == MenuAction::DELETE_ITEMS) AskToDelete(confirm);
        if (action == MenuAction::RENAME) AskForName(entry, Naming::RENAME);
        if (action == MenuAction::NEW_FOLDER) AskForName(entry, Naming::NEW_FOLDER);
    }

    void AnswerFilesConfirm(const ConfirmChoice choice)
    {
        const Question asked = TakeAcceptedQuestion(question, choice);

        if (asked == Question::REPLACE_ITEMS) SubmitPaste(true);
        if (asked != Question::DELETE_ITEMS) return;

        if (!Storage::SubmitOperation(Storage::OperationKind::REMOVE, pendingDelete, ""))
        {
            Core::Log("Files: The operation queue is full");
        }
    }

    void AnswerFilesEntry(const EntryResult result, const TextEntry& entry, FilesState& state)
    {
        if (result != EntryResult::ACCEPTED) return;

        const std::string_view folder = menuTargets.Folder.View();
        if (naming == Naming::RENAME && entry.Text.View() == menuTargets.Names[0].View()) return;

        const bool isQueued = naming == Naming::RENAME
                                  ? Storage::SubmitRename(folder, menuTargets.Names[0].View(), entry.Text.View())
                                  : Storage::SubmitMakeFolder(folder, entry.Text.View());

        if (!isQueued) Core::Log("Files: The operation queue is full");
        if (isQueued && naming == Naming::RENAME)
        {
            WatchRename(state, folder, menuTargets.Names[0].View(), entry.Text.View());
        }
    }
}
