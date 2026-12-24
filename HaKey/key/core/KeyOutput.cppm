export module Core:KeyOutput;

import :KeyboardState;
import :KeyResult;
import KeyCode;
import KeyState;

namespace HaKey::Core
{
    /// Generate temporary events without releasing keys held by other presses.
    export class KeyOutput
    {
        const KeyboardState& keyboard;
        KeyResult& result;

    public:
        KeyOutput(const KeyboardState& keyboard, KeyResult& result)
            : keyboard(keyboard), result(result) {}

        /// Append one event unless the output key is already held.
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
    };
}
