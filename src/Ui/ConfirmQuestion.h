#pragma once

#include "Core/Types.h"
#include "Ui/ConfirmDialog.h"

namespace Ui
{
    enum class Question : u8
    {
        NONE,
        DELETE_ITEMS,
        REPLACE_ITEMS,
    };

    // The shell calls the answer every frame while the dialog is open. A choice of `NONE` keeps `pending`. Another
    // choice clears `pending`. Returns the question that the user accepted, or `NONE` if the user declined or did not
    // choose yet.
    [[nodiscard]] Question TakeAcceptedQuestion(Question& pending, ConfirmChoice choice);
}
