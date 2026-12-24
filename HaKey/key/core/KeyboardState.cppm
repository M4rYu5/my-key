module;

#include <algorithm>
#include <cassert>
#include <span>
#include <utility>
#include <vector>

export module Core:KeyboardState;

import :Key;
export import :KeyPress;
import :KeyResult;
import KeyCode;
import KeyState;

namespace HaKey::Core
{
    export class KeyboardState
    {
    public:
        using RepeatAction = KeyPress::RepeatAction;

    private:
        std::vector<KeyPress> presses;

        /// Find the press for a physical key or return presses.end() if absent.
        auto FindPress(KeyCode code)
        {
            return std::ranges::find(presses, code, &KeyPress::source);
        }

        /// Clear references to this modifier press and return the next iterator after erasure.
        auto ErasePress(std::vector<KeyPress>::iterator press)
        {
            // A mapping consumes only the modifier press that selected it.
            if (press->modifier_suppressed)
                for (auto& other : presses)
                    if (other.consumed_modifier == press->source)
                        other.consumed_modifier = KeyCode::NONE;
            return presses.erase(press);
        }

        /// Return the press for a key that must already be tracked.
        KeyPress& RequirePress(KeyCode code)
        {
            const auto press = FindPress(code);
            assert(press != presses.end());
            return *press;
        }

        /// Press a new output or repeat a held output unless it is a modifier.
        void PressOutput(KeyCode code, KeyResult& result) const
        {
            if (!IsOutputHeld(code))
                result.AddPressed(code);
            else if (!IsModifier(code))
                result.AddRepeated(code);
        }

        /// Emit a release only after the last owner lets go.
        void ReleaseOutputIfUnused(KeyCode code, KeyResult& result) const
        {
            if (!IsOutputHeld(code))
                result.AddReleased(code);
        }

    public:
        /// Start with no tracked presses.
        KeyboardState()
        {
            presses.reserve(10);
        }

        /// Forget all presses and mappings without emitting releases.
        void Reset()
        {
            presses.clear();
        }

        /// Return whether any press holds this output through a mapping or pass-through.
        bool IsOutputHeld(KeyCode code) const
        {
            return std::ranges::any_of(presses, [code](const KeyPress& press)
            {
                return press.OwnsOutput(code);
            });
        }

        /// Return whether the physical key is tracked as down.
        bool IsKeyDown(KeyCode code) const
        {
            return std::ranges::find(presses, code, &KeyPress::source) != presses.end();
        }

        /// Return whether a physical or mapped modifier is held.
        bool HasActiveModifier() const
        {
            return std::ranges::any_of(presses, &KeyPress::HasActiveModifier);
        }

        /// Track new presses and return whether the key was already down.
        bool BeginEvent(const Key& key)
        {
            const bool was_down = IsKeyDown(key.code);
            if (key.IsDown() && !was_down)
                presses.emplace_back(key.code);
            return was_down;
        }

        /// Remove a released key after all layers have handled it.
        void EndEvent(const Key& key)
        {
            if (!key.IsUp())
                return;

            const auto press = FindPress(key.code);
            if (press != presses.end())
                ErasePress(press);
        }

        /// Add a distinct output that repeats and releases with the source.
        void AddMappedKey(KeyCode source, KeyCode output, KeyResult& result)
        {
            auto& press = RequirePress(source);
            if (press.HasMappedOutput(output))
                return;

            PressOutput(output, result);
            press.AddMappedOutput(output);
        }

        /// Run the action now and optionally repeat it with the source.
        void SetMappedAction(KeyCode source, RepeatAction action, KeyResult& result, bool repeat = true)
        {
            auto& press = RequirePress(source);
            press.has_mapped_action = true;
            action(*this, result);
            press.repeat_action = repeat ? std::move(action) : RepeatAction{};
        }

        /// Repeat or release the mapping and return whether it handled the event.
        bool ReplayMapping(const Key& key, KeyResult& result)
        {
            auto& press = RequirePress(key.code);
            if (!press.HasMapping())
                return false;

            if (key.IsUp())
                ReleaseMapping(press, result);
            else
                RepeatMapping(press, result);
            return true;
        }

        /// Prevent a standalone tap and record any modifier consumed by the source.
        void MarkHotKeyUsed(KeyCode source, KeyCode hotkey)
        {
            RequirePress(hotkey).hotkey_used = true;
            if (IsModifier(hotkey))
                RequirePress(source).consumed_modifier = hotkey;
        }

        /// Mark the hotkey as used and return whether it was previously unused.
        bool TakeUnusedHotKey(KeyCode code)
        {
            return RequirePress(code).TakeUnusedHotKey();
        }

        /// Defer a held modifier so it can be applied to later output.
        void SuppressModifier(KeyCode code)
        {
            if (IsModifier(code))
                RequirePress(code).modifier_suppressed = true;
        }

        /// Forward the original key event while respecting shared output ownership.
        void SendPassThrough(const Key& key, bool first_down, KeyResult& result)
        {
            const auto press = FindPress(key.code);
            if (press == presses.end())
            {
                // Interception may have started while this key was held.
                if (!IsOutputHeld(key.code))
                    result.AddKey(key.code, key.state);
                return;
            }

            if (!first_down && !press->owns_pass_through)
                return;

            if (key.IsUp())
            {
                ReleasePassThrough(*press, result);
                return;
            }

            if (first_down)
            {
                PressOutput(key.code, result);
                press->owns_pass_through = true;
            }
            else
                result.AddRepeated(key.code);
        }

        /// Wrap the output in suppressed modifiers the source did not consume.
        void ApplySuppressedModifiers(KeyCode source, KeyResult& result)
        {
            const auto press = FindPress(source);
            const auto consumed = press == presses.end() ? KeyCode::NONE : press->consumed_modifier;
            for (KeyPress& held : presses)
            {
                if (!held.modifier_suppressed || consumed == held.source)
                    continue;
                held.hotkey_used = true;
                if (!IsOutputHeld(held.source))
                {
                    result.keys.emplace(result.keys.begin(), held.source, KeyState::Down);
                    result.AddReleased(held.source);
                }
            }
        }

        /// Sync tracked presses with held keys without replaying missed taps.
        void Reconcile(std::span<const KeyCode> physical, KeyResult& result, const auto& is_hot_key)
        {
            // Claim shared outputs before releasing their previous owners.
            AdoptHeldKeys(physical, result, is_hot_key);
            ReleaseMissingKeys(physical, result);
        }

    private:
        /// Repeat mapped outputs in order, then run the repeat action if present.
        void RepeatMapping(const KeyPress& press, KeyResult& result) const
        {
            press.ForEachOutput([&result](KeyCode code) { result.AddRepeated(code); });
            if (press.repeat_action)
                press.repeat_action(*this, result);
        }

        /// Release mapped outputs that no other press holds.
        void ReleaseMapping(KeyPress& press, KeyResult& result) const
        {
            press.ReleaseOutputs([this, &result](KeyCode code) { ReleaseOutputIfUnused(code, result); });
        }

        /// Drop pass-through ownership before checking whether to release the key.
        void ReleasePassThrough(KeyPress& press, KeyResult& result) const
        {
            press.owns_pass_through = false;
            ReleaseOutputIfUnused(press.source, result);
        }

        /// Track newly discovered keys and restore modifiers without replaying taps.
        void AdoptHeldKeys(std::span<const KeyCode> physical, KeyResult& result, const auto& is_hot_key)
        {
            for (KeyCode code : physical)
            {
                if (IsKeyDown(code))
                    continue;

                auto& press = presses.emplace_back(code);
                if (IsOutputHeld(code))
                    press.owns_pass_through = true; // Adopt without generating a repeat.
                else if (!IsModifier(code))
                    continue; // Newly discovered ordinary keys stay silent until released.
                else if (is_hot_key(code))
                    press.modifier_suppressed = true;
                else
                {
                    result.AddPressed(code);
                    press.owns_pass_through = true;
                }
            }
        }

        /// Release missing keys and suppress taps for keys still held.
        void ReleaseMissingKeys(std::span<const KeyCode> physical, KeyResult& result)
        {
            for (auto press = presses.begin(); press != presses.end();)
            {
                if (std::ranges::find(physical, press->source) != physical.end())
                {
                    // A missed chord must not turn into a standalone tap.
                    press->hotkey_used = true;
                    ++press;
                    continue;
                }

                if (press->owns_pass_through)
                    ReleasePassThrough(*press, result);
                else if (press->HasMapping())
                    ReleaseMapping(*press, result);
                press = ErasePress(press);
            }
        }
    };
}
