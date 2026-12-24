module;

#include <algorithm>
#include <functional>
#include <utility>
#include <vector>

export module Core:KeyPress;

import KeyCode;

namespace HaKey::Core
{
    export class KeyOutput;

    constexpr unsigned ModifierMask(KeyCode code)
    {
        switch (code)
        {
        case KeyCode::LEFTSHIFT:  return 1u << 0;
        case KeyCode::RIGHTSHIFT: return 1u << 1;
        case KeyCode::LEFTCTRL:   return 1u << 2;
        case KeyCode::RIGHTCTRL:  return 1u << 3;
        case KeyCode::LEFTALT:    return 1u << 4;
        case KeyCode::RIGHTALT:   return 1u << 5;
        case KeyCode::LEFTMETA:   return 1u << 6;
        case KeyCode::RIGHTMETA:  return 1u << 7;
        default: return 0;
        }
    }

    constexpr bool IsModifier(KeyCode code)
    {
        return ModifierMask(code) != 0;
    }

    struct KeyPress
    {
        using RepeatAction = std::function<void(const KeyOutput&)>;

        explicit KeyPress(KeyCode code) : source(code) {}

        KeyCode source;
        unsigned consumed_modifiers = 0;
        bool owns_pass_through = false;
        bool modifier_suppressed = false;
        bool hotkey_used = false;

        /// Actions count as mappings even when they produce no key output.
        bool HasMapping() const
        {
            return has_mapping;
        }

        bool HasMappedOutput(KeyCode code) const
        {
            return code != KeyCode::NONE && (first.output == code
                || std::ranges::find(rest, code, &Mapping::output) != rest.end());
        }

        void AddMapping(KeyCode output, RepeatAction action = {})
        {
            if (!has_mapping)
            {
                first = {output, std::move(action)};
                has_mapping = true;
            }
            else
                rest.push_back({output, std::move(action)});
        }

        /// Preserve binding order across held outputs and actions.
        void ForEachMapping(auto visit) const
        {
            if (has_mapping)
                visit(first.output, first.action);
            for (const auto& mapping : rest)
                visit(mapping.output, mapping.action);
        }

        /// Drop ownership of each mapped output before calling release for it.
        void ReleaseOutputs(auto release)
        {
            if (first.output != KeyCode::NONE)
                release(std::exchange(first.output, KeyCode::NONE));
            for (auto& mapping : rest)
                if (mapping.output != KeyCode::NONE)
                    release(std::exchange(mapping.output, KeyCode::NONE));
        }

        /// Drop pass-through ownership before checking whether to release the key.
        void ReleasePassThrough(auto release)
        {
            owns_pass_through = false;
            release(source);
        }

        /// Ownership includes both passed-through and mapped keys.
        bool OwnsOutput(KeyCode code) const
        {
            return (owns_pass_through && source == code) || HasMappedOutput(code);
        }

        /// Return whether an unconsumed source or any mapped output is a modifier.
        bool HasActiveModifier() const
        {
            if (!has_mapping)
                return IsModifier(source);
            return (owns_pass_through && IsModifier(source)) || IsModifier(first.output)
                || std::ranges::any_of(rest, IsModifier, &Mapping::output);
        }

        /// Mark the hotkey as used and return true only on its first use for this press.
        bool TakeUnusedHotKey()
        {
            return !std::exchange(hotkey_used, true);
        }

    private:
        struct Mapping
        {
            KeyCode output = KeyCode::NONE;
            RepeatAction action;
        };

        // One-shot actions consume repeats and release even with both fields empty.
        bool has_mapping = false;
        Mapping first;
        std::vector<Mapping> rest;
    };
}
