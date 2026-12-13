#include "Ui/ConfirmQuestion.h"

namespace Ui
{
    Question TakeAcceptedQuestion(Question& pending, const ConfirmChoice choice)
    {
        if (choice == ConfirmChoice::NONE) return Question::NONE;

        const Question asked = pending;

        pending = Question::NONE;
        return choice == ConfirmChoice::ACCEPT ? asked : Question::NONE;
    }
}
