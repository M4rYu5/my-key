export module Layers:HomeRowNavigation;

import :BaseHotKeyLayer;
import KeyCode;

namespace HaKey::Layers
{
    export class HomeRowNavigation : public BaseHotKeyLayer
    {
    public:
        HomeRowNavigation()
        {
            auto& caps = RegisterHotKey(KeyCode::CAPSLOCK);

            // CAPSLOCK & s::LShift
            caps.Map(KeyCode::S, KeyCode::LEFTSHIFT);

            // CAPSLOCK & d::LControl
            caps.Map(KeyCode::D, KeyCode::LEFTCTRL);

            // CAPSLOCK & f::LAlt
            caps.Map(KeyCode::F, KeyCode::LEFTALT);

            // CAPSLOCK & j::Left
            caps.Map(KeyCode::J, KeyCode::LEFT);

            // CAPSLOCK & k::Down
            caps.Map(KeyCode::K, KeyCode::DOWN);

            // CAPSLOCK & l::Right
            caps.Map(KeyCode::L, KeyCode::RIGHT);

            // CAPSLOCK & i::Up
            caps.Map(KeyCode::I, KeyCode::UP);

            // CAPSLOCK & ;::End
            caps.Map(KeyCode::SEMICOLON, KeyCode::END);

            // CAPSLOCK & h::Home
            caps.Map(KeyCode::H, KeyCode::HOME);

            // CAPSLOCK & o::Delete
            caps.Map(KeyCode::O, KeyCode::DELETE);

            // often I press CapsLock and Space, after End hotkey (caps + ;),
            // which will keep the CapsLock ON after relese,
            // this will prevent this behaviour
            // CAPSLOCK & SPACE::SPACE
            caps.Map(KeyCode::SPACE, KeyCode::SPACE);
        }
    };
} // namespace HaKey::Layers
