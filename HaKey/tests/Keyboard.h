#pragma once

#include <initializer_list>
#include <iostream>
#include <source_location>
#include <stdexcept>
#include <string>
#include <vector>

import KeyCode;
import KeyState;
import Core;
import KeyDispatcher;
import KeyDispatcherFactory;

namespace HaKey
{
    class Keyboard
    {
        KeyDispatcher dispatcher = MakeDefaultDispatcher();

    public:
        void Reset() { dispatcher.Reset(); }

        const std::vector<Core::Key>& Send(KeyCode code, KeyState state)
        {
            return dispatcher.Process({code, state});
        }

        void Expect(KeyCode code, KeyState state, std::initializer_list<Core::Key> expected,
                    std::source_location location = std::source_location::current())
        {
            Check(Send(code, state), expected, location);
        }

        void Recover(std::initializer_list<KeyCode> physical, std::initializer_list<Core::Key> expected,
                     std::source_location location = std::source_location::current())
        {
            Check(dispatcher.Reconcile(physical), expected, location);
        }

        static void Check(const std::vector<Core::Key>& events, std::initializer_list<Core::Key> expected,
                          std::source_location location = std::source_location::current())
        {
            std::size_t i = 0;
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
                std::cerr << "Unexpected output at " << location.file_name() << ":" << location.line() << ", event " << i
                          << ". Expected " << (i < expected.size() ? describe(expected.begin()[i]) : "no event")
                          << ", got " << (i < events.size() ? describe(events[i]) : "no event") << '\n';
                throw std::runtime_error("Key sequence mismatch");
            }
        }
    };
}
