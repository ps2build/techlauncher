#pragma once

#include "Storage/Pins.h"
#include "Ui/ConfirmDialog.h"
#include "Ui/FilesScreen.h"
#include "Ui/OptionsMenu.h"
#include "Ui/TextEntry.h"

namespace Ui
{
    // Opens the options of the focused row in Files. The first row is the sort order. The menu has only the actions
    // that work now: Copy, Move, Paste
    // here, Rename (one file or folder), View as hex (one file), Delete, New folder, and the pin action if `pin` is a program. The actions use the marked rows, or the focused row if no
    // row is marked. The menu keeps those items and the open folder while it is open, also if the listing changes.
    void OpenFilesMenu(OptionsMenu& menu, const FilesState& state, const Storage::Pin& pin);

    // Does the action that the menu returned. An action of another screen is ignored. View as hex opens the viewer of
    // `state`. Delete, and Paste here over names
    // that exist, open `confirm` with a title and two buttons. Rename and New folder open `entry`. A step of the sort
    // row changes the sort order and shows the new value in `menu`. `pin` is the pin of the rows of `menu`.
    void RunFilesAction(MenuAction action, FilesState& state, ConfirmDialog& confirm, TextEntry& entry,
                        OptionsMenu& menu, const Storage::Pin& pin);

    // Does the delete or the replace if the user accepted. Call it with the choice that `UpdateConfirm` returned.
    void AnswerFilesConfirm(ConfirmChoice choice);

    // Starts the rename or the new folder if the user accepted. Call it with the result that `UpdateEntry` returned.
    // After a rename it watches the rename in `state`.
    void AnswerFilesEntry(EntryResult result, const TextEntry& entry, FilesState& state);
}
