export module Layers:_60KeyRemap;

import :BaseHotKeyLayer;
import KeyCode;

namespace HaKey::Layers
{
    export class _60KeyRemap : public BaseHotKeyLayer
    {
    public:
        _60KeyRemap()
        {
            auto& caps = RegisterHotKey(KeyCode::CAPSLOCK);

            // ; for 60% keyboard

            // ; Delete / Shift + Delete
            // CapsLock & g::Delete
            caps.Map(KeyCode::G, KeyCode::DELETE);

            // ; stop build (VS) Ctrl + Break
            // CapsLock & q::^CtrlBreak
            caps.MapTap(KeyCode::Q, KeyCode::PAUSE, KeyCode::LEFTCTRL, false);

            // ; most programs use F2 for renaming
            // CapsLock & 2::F2
            caps.Map(KeyCode::N_2, KeyCode::F2);

            // ; most programs use F3 to step over find results
            // CapsLock & 3::F3
            caps.Map(KeyCode::N_3, KeyCode::F3);

            // ; F7 and shift F7 is used to switch
            // ; between front-end and back-end files
            // CapsLock & 7::F7
            caps.Map(KeyCode::N_7, KeyCode::F7);
            // ; Alt + F4 => by pressing CapsLock
            // CapsLock & 4::F4
            caps.Map(KeyCode::N_4, KeyCode::F4);

            // ; debugging F5, F9, F10, F11, F12
            // CapsLock & 5::F5
            caps.Map(KeyCode::N_5, KeyCode::F5);
            // CapsLock & w::F9
            caps.Map(KeyCode::W, KeyCode::F9);
            // CapsLock & e::F10
            caps.Map(KeyCode::E, KeyCode::F10);
            // CapsLock & r::F11
            caps.Map(KeyCode::R, KeyCode::F11);
            // CapsLock & t::F12
            caps.Map(KeyCode::T, KeyCode::F12);

            // ; no reason for not having F1 and F6-F12 on CapsLock
            // CapsLock & 1::F1
            caps.Map(KeyCode::N_1, KeyCode::F1);
            // CapsLock & 6::F6
            caps.Map(KeyCode::N_6, KeyCode::F6);
            // CapsLock & 8::F8
            caps.Map(KeyCode::N_8, KeyCode::F8);
            // CapsLock & 9::F9
            caps.Map(KeyCode::N_9, KeyCode::F9);
            // CapsLock & 0::F10
            caps.Map(KeyCode::N_0, KeyCode::F10);
            // CapsLock & -::F11
            caps.Map(KeyCode::MINUS, KeyCode::F11);
            // CapsLock & =::F12
            caps.Map(KeyCode::EQUAL, KeyCode::F12);

            // CapsLock & \::`
            caps.Map(KeyCode::BACKSLASH, KeyCode::GRAVE);

            auto& shift = RegisterHotKey(KeyCode::RIGHTSHIFT);

            // ; arrows for right hand, using right shift + pl;'
            // >+p::Send {Up down}
            // >+p Up::Send {Up up}
            shift.Map(KeyCode::P, KeyCode::UP);
            // >+l::Send {Left down}
            // >+l Up::Send {Left up}
            shift.Map(KeyCode::L, KeyCode::LEFT);
            // >+`;::Send {Down down}
            // >+`; Up::Send {Down up}
            shift.Map(KeyCode::SEMICOLON, KeyCode::DOWN);
            // >+'::Send {Right down}
            // >+' Up::Send {Right up}
            shift.Map(KeyCode::APOSTROPHE, KeyCode::RIGHT);

            // ; sound control, using right shift + ,./
            // >+,::Send {Volume_Down down}
            // >+, Up::Send {Volume_Down up}
            shift.Map(KeyCode::COMMA, KeyCode::VOLUMEDOWN);
            // >+.::Send {Volume_Up down}
            // >+. Up::Send {Volume_Up up}
            shift.Map(KeyCode::DOT, KeyCode::VOLUMEUP);
            // >+/::Send {Volume_Mute down}
            // >+/ Up::Send {Volume_Mute up}
            shift.Map(KeyCode::SLASH, KeyCode::MUTE);
        }
    };
} // namespace HaKey::Layers
