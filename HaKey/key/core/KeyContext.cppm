export module Core:KeyContext;

import :Key;
import :KeyboardState;
import :KeyResult;
import :KeyOutput;

namespace HaKey::Core
{
    export struct KeyToggleState
    {
        bool caps_lock = false;
        bool num_lock = false;
    };

    export class KeyContext
    {
        bool suppress_key = false;
        bool was_key_down = false;

    public:
        Key key;
        KeyboardState keyboard;
        KeyResult result;
        KeyToggleState toggles;
        // An expansion invalidates the text buffered by every string layer.
        unsigned hotstring_generation = 0;
        KeyOutput output{keyboard, result};

        // Output must always refer to this context's keyboard and result.
        KeyContext() = default;
        KeyContext(const KeyContext&) = delete;
        KeyContext& operator=(const KeyContext&) = delete;
        KeyContext(KeyContext&&) = delete;
        KeyContext& operator=(KeyContext&&) = delete;

        void SuppressKey()
        {
            suppress_key = true;
        }

        bool IsKeySuppressed() const
        {
            return suppress_key;
        }

        bool WasKeyDown() const
        {
            return was_key_down;
        }

        bool IsFirstDown() const
        {
            return key.IsDown() && !was_key_down;
        }

        void Reset(const Key& new_key)
        {
            key = new_key;
            was_key_down = keyboard.BeginEvent(key);
            suppress_key = false;
            result.Clear();
        }

        /// Clear key state and output while preserving lock toggles.
        void Reset()
        {
            keyboard.Reset();
            key = {};
            was_key_down = false;
            suppress_key = false;
            result.Clear();
        }
    };
}
