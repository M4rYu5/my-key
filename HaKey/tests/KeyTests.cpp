#include <initializer_list>
#include <iostream>
#include <memory>
#include <source_location>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#if LINUX
#include <linux/input.h>
#endif

import KeyCode;
import KeyState;
import KeyUtils;
import Core;
import KeyDispatcher;
import KeyDispatcherFactory;
import Layers;
import System;

using namespace HaKey;

struct Keyboard
{
    static void Check(const std::vector<Core::Key>& events, std::initializer_list<Core::Key> expected,
                      std::source_location location = std::source_location::current())
    {
        size_t i = 0;
        for (auto key : expected)
        {
            if (i >= events.size() || events[i].code != key.code || events[i].state != key.state)
                break;
            ++i;
        }
        if (i != expected.size() || i != events.size())
        {
            auto describe = [](const Core::Key& key)
            {
                return "code " + std::to_string(key.code) + " state " + std::to_string(key.state);
            };
            std::cerr << "Unexpected output at line " << location.line() << ", event " << i
                      << ". Expected " << (i < expected.size() ? describe(expected.begin()[i]) : "no event")
                      << ", got " << (i < events.size() ? describe(events[i]) : "no event") << '\n';
            throw std::runtime_error("Key sequence mismatch");
        }
    }
};

void HeldKeyOutput()
{
    Core::KeyboardState keyboard;
    Core::KeyResult result;
    Core::KeyOutput output{keyboard, result};
    keyboard.BeginEvent({J, Down});
    keyboard.AddMappedKey(J, LEFT, result);
    result.Clear();

    output.Send(LEFT, Up);
    if (output.Tap(LEFT))
        throw std::runtime_error("Tapped an output held by a mapping");
    output.Type(LEFT);
    Keyboard::Check(result.keys, {{LEFT, Repeat}});
}

void BareDispatcher()
{
    KeyDispatcher dispatcher;
    Keyboard::Check(dispatcher.Process({CAPSLOCK, Down}), {{CAPSLOCK, Down}});
    Keyboard::Check(dispatcher.Process({CAPSLOCK, Up}), {{CAPSLOCK, Up}});
}
