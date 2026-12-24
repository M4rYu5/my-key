export module Layers:_60KeyRemap;

import :BaseHotKeyLayer;
import Core;
import KeyCode;

namespace HaKey::Layers
{
    export class _60KeyRemap : public BaseHotKeyLayer
    {
    public:
        _60KeyRemap()
        {
            RegisterHotKey(KeyCode::CAPSLOCK, CapsKeySwap);
            RegisterHotKey(KeyCode::RIGHTSHIFT, RShiftKeySwap);
        }

    private:
        static void CapsKeySwap(Core::KeyContext& context, KeyCode hot_key)
        {
            const auto& key = context.key;

            // ; for 60% keyboard

            // ; Delete / Shift + Delete
            // CapsLock & g::Delete
            if (key.Is(KeyCode::G))
                Send(KeyCode::DELETE, context, hot_key);

            // ; stop build (VS) Ctrl + Break
            // CapsLock & q::^CtrlBreak
            if (key.Is(KeyCode::Q))
                SendTap(KeyCode::PAUSE, KeyCode::LEFTCTRL, context, hot_key, false);

            // ; most programs use F2 for renaming
            // CapsLock & 2::F2
            if (key.Is(KeyCode::N_2))
                Send(KeyCode::F2, context, hot_key);

            // ; most programs use F3 to step over find results
            // CapsLock & 3::F3
            if (key.Is(KeyCode::N_3))
                Send(KeyCode::F3, context, hot_key);

            // ; F7 and shift F7 is used to switch
            // ; between front-end and back-end files
            // CapsLock & 7::F7
            if (key.Is(KeyCode::N_7))
                Send(KeyCode::F7, context, hot_key);
            // ; Alt + F4 => by pressing CapsLock
            // CapsLock & 4::F4
            if (key.Is(KeyCode::N_4))
                Send(KeyCode::F4, context, hot_key);

            // ; debugging F5, F9, F10, F11, F12
            // CapsLock & 5::F5
            if (key.Is(KeyCode::N_5))
                Send(KeyCode::F5, context, hot_key);
            // CapsLock & w::F9
            if (key.Is(KeyCode::W))
                Send(KeyCode::F9, context, hot_key);
            // CapsLock & e::F10
            if (key.Is(KeyCode::E))
                Send(KeyCode::F10, context, hot_key);
            // CapsLock & r::F11
            if (key.Is(KeyCode::R))
                Send(KeyCode::F11, context, hot_key);
            // CapsLock & t::F12
            if (key.Is(KeyCode::T))
                Send(KeyCode::F12, context, hot_key);

            // ; no reason for not having F1 and F6-F12 on CapsLock
            // CapsLock & 1::F1
            if (key.Is(KeyCode::N_1))
                Send(KeyCode::F1, context, hot_key);
            // CapsLock & 6::F6
            if (key.Is(KeyCode::N_6))
                Send(KeyCode::F6, context, hot_key);
            // CapsLock & 8::F8
            if (key.Is(KeyCode::N_8))
                Send(KeyCode::F8, context, hot_key);
            // CapsLock & 9::F9
            if (key.Is(KeyCode::N_9))
                Send(KeyCode::F9, context, hot_key);
            // CapsLock & 0::F10
            if (key.Is(KeyCode::N_0))
                Send(KeyCode::F10, context, hot_key);
            // CapsLock & -::F11
            if (key.Is(KeyCode::MINUS))
                Send(KeyCode::F11, context, hot_key);
            // CapsLock & =::F12
            if (key.Is(KeyCode::EQUAL))
                Send(KeyCode::F12, context, hot_key);

            // CapsLock & \::`
            if (key.Is(KeyCode::BACKSLASH))
                Send(KeyCode::GRAVE, context, hot_key);
        }

        static void RShiftKeySwap(Core::KeyContext& context, KeyCode hot_key)
        {
            const auto& key = context.key;

            // ; arrows for right hand, using right shift + pl;'
            // >+p::Send {Up down}
            // >+p Up::Send {Up up}
            if (key.Is(KeyCode::P))
                Send(KeyCode::UP, context, hot_key);
            // >+l::Send {Left down}
            // >+l Up::Send {Left up}
            if (key.Is(KeyCode::L))
                Send(KeyCode::LEFT, context, hot_key);
            // >+`;::Send {Down down}
            // >+`; Up::Send {Down up}
            if (key.Is(KeyCode::SEMICOLON))
                Send(KeyCode::DOWN, context, hot_key);
            // >+'::Send {Right down}
            // >+' Up::Send {Right up}
            if (key.Is(KeyCode::APOSTROPHE))
                Send(KeyCode::RIGHT, context, hot_key);

            // ; sound control, using right shift + ,./
            // >+,::Send {Volume_Down down}
            // >+, Up::Send {Volume_Down up}
            if (key.Is(KeyCode::COMMA))
                Send(KeyCode::VOLUMEDOWN, context, hot_key);
            // >+.::Send {Volume_Up down}
            // >+. Up::Send {Volume_Up up}
            if (key.Is(KeyCode::DOT))
                Send(KeyCode::VOLUMEUP, context, hot_key);
            // >+/::Send {Volume_Mute down}
            // >+/ Up::Send {Volume_Mute up}
            if (key.Is(KeyCode::SLASH))
                Send(KeyCode::MUTE, context, hot_key);
        }
    };
} // namespace HaKey::Layers
