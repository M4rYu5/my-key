export module Layers:HomeRowNavigation;

import :BaseHotKeyLayer;
import Core;
import KeyCode;

namespace HaKey::Layers
{
    export class HomeRowNavigation : public BaseHotKeyLayer
    {
    public:
        HomeRowNavigation()
        {
            RegisterHotKey(KeyCode::CAPSLOCK, KeySwap);
        }

    private:
        static void KeySwap(Core::KeyContext& context, KeyCode hot_key)
        {
            const auto& key = context.key;

            // CAPSLOCK & s::LShift
            if (key.Is(KeyCode::S))
                Send(KeyCode::LEFTSHIFT, context, hot_key);

            // CAPSLOCK & d::LControl
            if (key.Is(KeyCode::D))
                Send(KeyCode::LEFTCTRL, context, hot_key);

            // CAPSLOCK & f::LAlt
            if (key.Is(KeyCode::F))
                Send(KeyCode::LEFTALT, context, hot_key);

            // CAPSLOCK & j::Left
            if (key.Is(KeyCode::J))
                Send(KeyCode::LEFT, context, hot_key);

            // CAPSLOCK & k::Down
            if (key.Is(KeyCode::K))
                Send(KeyCode::DOWN, context, hot_key);

            // CAPSLOCK & l::Right
            if (key.Is(KeyCode::L))
                Send(KeyCode::RIGHT, context, hot_key);

            // CAPSLOCK & i::Up
            if (key.Is(KeyCode::I))
                Send(KeyCode::UP, context, hot_key);

            // CAPSLOCK & ;::End
            if (key.Is(KeyCode::SEMICOLON))
                Send(KeyCode::END, context, hot_key);

            // CAPSLOCK & h::Home
            if (key.Is(KeyCode::H))
                Send(KeyCode::HOME, context, hot_key);

            // CAPSLOCK & o::Delete
            if (key.Is(KeyCode::O))
                Send(KeyCode::DELETE, context, hot_key);

            // often I press CapsLock and Space, after End hotkey (caps + ;),
            // which will keep the CapsLock ON after relese,
            // this will prevent this behaviour
            // CAPSLOCK & SPACE::SPACE
            if (key.Is(KeyCode::SPACE))
                Send(KeyCode::SPACE, context, hot_key);
        }

    };
} // namespace HaKey::Layers
