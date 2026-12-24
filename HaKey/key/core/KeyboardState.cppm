module;

#include <algorithm>
#include <cassert>
#include <span>
#include <vector>

export module Core:KeyboardState;

import :Key;
export import :KeyPress;
import KeyCode;

namespace HaKey::Core
{
    export class KeyboardState
    {
        friend class KeyOutput;

        std::vector<KeyPress> presses;

        /// Find the press for a physical key or return presses.end() if absent.
        auto FindPress(KeyCode code)
        {
            // The current key usually follows any held modifiers.
            for (auto it = presses.end(); it != presses.begin();)
                if ((--it)->source == code)
                    return it;
            return presses.end();
        }

        /// Clear references to this modifier press and return the next iterator after erasure.
        auto ErasePress(std::vector<KeyPress>::iterator press)
        {
            // A mapping consumes only the modifier press that selected it.
            if (press->modifier_suppressed)
            {
                const auto mask = ModifierMask(press->source);
                for (auto& other : presses)
                    other.consumed_modifiers &= ~mask;
            }
            if (press == presses.end() - 1)
            {
                presses.pop_back();
                return presses.end();
            }
            return presses.erase(press);
        }

        KeyPress* GetPress(KeyCode code)
        {
            const auto press = FindPress(code);
            return press == presses.end() ? nullptr : &*press;
        }

        /// Return the press for a key that must already be tracked.
        KeyPress& RequirePress(KeyCode code)
        {
            auto* press = GetPress(code);
            assert(press);
            return *press;
        }

        /// Remove a released key after all layers have handled it.
        void ReleasePress(KeyCode code, auto on_release)
        {
            const auto press = FindPress(code);
            if (press != presses.end())
            {
                // A suppressed release can still end ownership adopted during recovery.
                if (press->owns_pass_through)
                    press->ReleasePassThrough(on_release);
                ErasePress(press);
            }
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

        /// Prevent standalone taps for both keys and record any consumed modifier.
        void MarkHotKeyUsed(KeyCode source, KeyCode hotkey)
        {
            RequirePress(hotkey).hotkey_used = true;
            auto& press = RequirePress(source);
            press.hotkey_used = true;
            press.consumed_modifiers |= ModifierMask(hotkey);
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
            {
                auto& press = RequirePress(code);
                if (!press.HasMapping())
                    press.modifier_suppressed = true;
            }
        }

        /// Mark the suppressed modifiers used by this source and visit them in press order.
        void ForEachSuppressedModifier(KeyCode source, auto visit)
        {
            // Most events have no suppressed modifiers and need no source lookup.
            auto held = std::ranges::find(presses, true, &KeyPress::modifier_suppressed);
            if (held == presses.end())
                return;

            const auto* press = GetPress(source);
            const auto consumed = press ? press->consumed_modifiers : 0;
            for (; held != presses.end(); ++held)
            {
                if (!held->modifier_suppressed || (consumed & ModifierMask(held->source)))
                    continue;
                held->hotkey_used = true;
                visit(held->source);
            }
        }

        /// Sync tracked presses with held keys without replaying missed taps.
        void Reconcile(std::span<const KeyCode> physical, const auto& is_hot_key,
                       auto on_press, auto on_release)
        {
            // Claim shared outputs before releasing their previous owners.
            AdoptHeldKeys(physical, is_hot_key, on_press);
            ReleaseMissingKeys(physical, on_release);
        }

    private:
        /// Track newly discovered keys and restore modifiers without replaying taps.
        void AdoptHeldKeys(std::span<const KeyCode> physical, const auto& is_hot_key, auto on_press)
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
                    on_press(code);
                    press.owns_pass_through = true;
                }
            }
        }

        /// Release missing keys and suppress taps for keys still held.
        void ReleaseMissingKeys(std::span<const KeyCode> physical, auto on_release)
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
                    press->ReleasePassThrough(on_release);
                else if (press->HasMapping())
                    press->ReleaseOutputs(on_release);
                press = ErasePress(press);
            }
        }
    };
}
