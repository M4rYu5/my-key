module;

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

export module Core:KeyPress;

import :KeyResult;
import KeyCode;

namespace HaKey::Core
{
    export class KeyboardState;

    constexpr bool IsModifier(KeyCode code)
    {
        return code == KeyCode::LEFTSHIFT || code == KeyCode::RIGHTSHIFT
            || code == KeyCode::LEFTCTRL || code == KeyCode::RIGHTCTRL
            || code == KeyCode::LEFTALT || code == KeyCode::RIGHTALT
            || code == KeyCode::LEFTMETA || code == KeyCode::RIGHTMETA;
    }

    struct KeyPress
    {
        using RepeatAction = std::function<void(const KeyboardState&, KeyResult&)>;

        explicit KeyPress(KeyCode code) : source(code) {}

        KeyCode source;
        RepeatAction repeat_action = nullptr;
        bool has_mapped_action = false; // One-shot actions still consume repeats and release.
        bool owns_pass_through = false;
        KeyCode consumed_modifier = KeyCode::NONE;
        bool modifier_suppressed = false;
        bool hotkey_used = false;

        /// Actions count as mappings even when they produce no key output.
        bool HasMapping() const
        {
            return first_output != KeyCode::NONE || has_mapped_action;
        }

        bool HasMappedOutput(KeyCode code) const
        {
            if (first_output == KeyCode::NONE)
                return false;
            return first_output == code
                || std::ranges::find(extra_outputs, code) != extra_outputs.end();
        }

        void AddMappedOutput(KeyCode code)
        {
            if (first_output == KeyCode::NONE)
                first_output = code;
            else
                extra_outputs.push_back(code);
        }

        /// Visit mapped outputs in the order they were added.
        void ForEachOutput(auto visit) const
        {
            if (first_output != KeyCode::NONE)
                visit(first_output);
            for (KeyCode code : extra_outputs)
                visit(code);
        }

        /// Drop ownership of each mapped output before calling release for it.
        void ReleaseOutputs(auto release)
        {
            const auto first = std::exchange(first_output, KeyCode::NONE);
            if (first != KeyCode::NONE)
                release(first);
            for (KeyCode code : std::exchange(extra_outputs, {}))
                release(code);
        }

        /// Ownership includes both passed-through and mapped keys.
        bool OwnsOutput(KeyCode code) const
        {
            return (owns_pass_through && source == code) || HasMappedOutput(code);
        }

        /// Return whether the source or any mapped output is a modifier.
        bool HasActiveModifier() const
        {
            return IsModifier(source) || IsModifier(first_output)
                || std::ranges::any_of(extra_outputs, IsModifier);
        }

        /// Mark the hotkey as used and return true only on its first use for this press.
        bool TakeUnusedHotKey()
        {
            return !std::exchange(hotkey_used, true);
        }

    private:
        // Most mappings have one output. Only overlapping layers need more.
        KeyCode first_output = KeyCode::NONE;
        std::vector<KeyCode> extra_outputs;
    };
}
