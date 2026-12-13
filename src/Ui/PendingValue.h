#pragma once

namespace Ui
{
    // A value that a row shows before the user applies it. The row shows `Value` while `IsPending` is true. If not,
    // the row shows the active value.
    template <typename T>
    struct PendingValue
    {
        bool IsPending = false;
        T Value{};
    };

    template <typename T>
    [[nodiscard]] T ShownValue(const PendingValue<T>& pending, const T& active)
    {
        return pending.IsPending ? pending.Value : active;
    }

    // A value that is equal to the active value is not pending.
    template <typename T>
    void ShowPending(PendingValue<T>& pending, const T& value, const T& active)
    {
        pending.Value = value;
        pending.IsPending = value != active;
    }

    template <typename T>
    void DiscardPending(PendingValue<T>& pending)
    {
        pending.IsPending = false;
    }

    // Returns true and gives the value if it is different from the active value. The value is not pending after
    // the call.
    template <typename T>
    [[nodiscard]] bool TakePending(PendingValue<T>& pending, const T& active, T& value)
    {
        const bool isApplied = pending.IsPending && pending.Value != active;

        value = pending.Value;
        pending.IsPending = false;
        return isApplied;
    }
}
