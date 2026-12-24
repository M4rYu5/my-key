module;

#include <span>
#include <utility>
#include <vector>

export module Core:KeyOutput;

import :Key;
import :KeyboardState;
import :KeyResult;
import KeyCode;
import KeyState;

namespace HaKey::Core
{
    export class KeyOutput
    {
        KeyboardState& keyboard;
        KeyResult& result;

    public:
        using RepeatAction = KeyPress::RepeatAction;

        KeyOutput(KeyboardState& keyboard, KeyResult& result)
            : keyboard(keyboard), result(result) {}

        /// Generate temporary events without releasing keys held by other presses.
        /// Send emits an untracked event, so callers must balance each press with a release.
        void Send(KeyCode code, KeyState state) const
        {
            if (!keyboard.IsOutputHeld(code))
                result.AddKey(code, state);
        }

        /// Tap the key, pressing the optional modifier only if needed.
        /// Return false without emitting events if the key is already held.
        bool Tap(KeyCode code, KeyCode modifier = KeyCode::NONE) const
        {
            if (keyboard.IsOutputHeld(code))
                return false;
            const bool add_modifier = modifier != KeyCode::NONE && !keyboard.IsOutputHeld(modifier);
            if (add_modifier)
                result.AddPressed(modifier);
            result.AddFullKey(code);
            if (add_modifier)
                result.AddReleased(modifier);
            return true;
        }

        /// Tap the key or emit a repeat if it is already held.
        void Type(KeyCode code) const
        {
            if (keyboard.IsOutputHeld(code))
                result.AddRepeated(code);
            else
                result.AddFullKey(code);
        }

        /// Add a distinct output that repeats and releases with the source.
        void SendMappedKey(KeyCode source, KeyCode output)
        {
            auto& press = keyboard.RequirePress(source);
            if (press.HasMappedOutput(output))
                return;

            PressOutput({output, KeyState::Down});
            press.AddMapping(output);
        }

        /// Run the action now and optionally repeat it with the source.
        void SendMappedAction(KeyCode source, RepeatAction action, bool repeat = true)
        {
            auto& press = keyboard.RequirePress(source);
            action(*this);
            press.AddMapping(KeyCode::NONE, repeat ? std::move(action) : RepeatAction{});
        }

        /// Repeat or release the mapping and return whether it handled the event.
        bool ReplayMapping(const Key& key)
        {
            auto& press = keyboard.RequirePress(key.code);
            if (!press.HasMapping())
                return false;

            if (key.IsUp())
                ReleaseMapping(press);
            else
                RepeatMapping(press);
            return true;
        }

        /// Release unshared output even if a layer suppressed the key-up event.
        void EndEvent(const Key& key)
        {
            if (key.IsUp())
                keyboard.ReleasePress(key.code, [this, &key](KeyCode) { ReleaseOutputIfUnused(key); });
        }

        /// Forward the original key event while respecting shared output ownership.
        void SendPassThrough(const Key& key, bool first_down)
        {
            auto* press = keyboard.GetPress(key.code);
            if (!press)
            {
                // Interception may have started while this key was held.
                if (!keyboard.IsOutputHeld(key.code))
                    AppendOutput(key, key.state);
                return;
            }

            if (!first_down && !press->owns_pass_through)
                return;

            if (key.IsUp())
            {
                press->ReleasePassThrough([this, &key](KeyCode) { ReleaseOutputIfUnused(key); });
                return;
            }

            if (first_down)
            {
                PressOutput(key);
                press->owns_pass_through = true;
            }
            else
                AppendOutput(key, KeyState::Repeat);
        }

        /// Wrap the output in suppressed modifiers the source did not consume.
        void ApplySuppressedModifiers(KeyCode source)
        {
            keyboard.ForEachSuppressedModifier(source, [this](KeyCode modifier)
            {
                if (!keyboard.IsOutputHeld(modifier))
                {
                    result.keys.emplace(result.keys.begin(), modifier, KeyState::Down);
                    result.AddReleased(modifier);
                }
            });
        }

        /// Emit corrective events as the keyboard adopts and releases held keys.
        void Reconcile(std::span<const KeyCode> physical, const auto& is_hot_key)
        {
            keyboard.Reconcile(physical, is_hot_key,
                [this](KeyCode code) { result.AddPressed(code); },
                [this](KeyCode code) { ReleaseOutputIfUnused({code, KeyState::Up}); });
        }

    private:
        /// Press a new output or repeat a held output unless it is a modifier.
        void PressOutput(Key key) const
        {
            if (!keyboard.IsOutputHeld(key.code))
                AppendOutput(key, KeyState::Down);
            else if (!IsModifier(key.code))
                AppendOutput(key, KeyState::Repeat);
        }

        void AppendOutput(Key key, KeyState state) const
        {
#if WINDOWS
            key.state = state;
            result.keys.push_back(key);
#else
            result.AddKey(key.code, state);
#endif
        }

        /// Emit a release only after the last owner lets go.
        void ReleaseOutputIfUnused(Key key) const
        {
            if (!keyboard.IsOutputHeld(key.code))
                AppendOutput(key, KeyState::Up);
        }

        /// Repeat held outputs and actions in their original binding order.
        void RepeatMapping(const KeyPress& press) const
        {
            press.ForEachMapping([this](KeyCode code, const RepeatAction& action)
            {
                if (code != KeyCode::NONE)
                    result.AddRepeated(code);
                else if (action)
                    action(*this);
            });
        }

        /// Release mapped outputs that no other press holds.
        void ReleaseMapping(KeyPress& press) const
        {
            press.ReleaseOutputs([this](KeyCode code) { ReleaseOutputIfUnused({code, KeyState::Up}); });
        }
    };
}
