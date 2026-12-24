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
    Core::KeyContext context;
    context.Reset({J, Down});
    context.keyboard.AddMappedKey(J, LEFT, context.result);
    context.result.Clear();

    context.output.Send(LEFT, Up);
    if (context.output.Tap(LEFT))
        throw std::runtime_error("Tapped an output held by a mapping");
    context.output.Type(LEFT);
    Keyboard::Check(context.result.keys, {{LEFT, Repeat}});
}

void OutputAfterReset()
{
    Core::KeyContext context;
    context.Reset({D, Down});
    context.keyboard.AddMappedKey(D, LEFTCTRL, context.result);
    context.Reset();

    context.output.Tap(Q, LEFTCTRL);
    Keyboard::Check(context.result.keys, {{LEFTCTRL, Down}, {Q, Down}, {Q, Up}, {LEFTCTRL, Up}});
}

void BareDispatcher()
{
    KeyDispatcher dispatcher;
    Keyboard::Check(dispatcher.Process({CAPSLOCK, Down}), {{CAPSLOCK, Down}});
    Keyboard::Check(dispatcher.Process({CAPSLOCK, Up}), {{CAPSLOCK, Up}});
}

void NavigationHotKeys()
{
    KeyDispatcher dispatcher(std::make_unique<Layers::HomeRowNavigation>());
    Keyboard::Check(dispatcher.Process({RIGHTSHIFT, Down}), {{RIGHTSHIFT, Down}});
    Keyboard::Check(dispatcher.Process({RIGHTSHIFT, Up}), {{RIGHTSHIFT, Up}});
    Keyboard::Check(dispatcher.Process({CAPSLOCK, Down}), {});
    Keyboard::Check(dispatcher.Process({J, Down}), {{LEFT, Down}});
    Keyboard::Check(dispatcher.Process({J, Up}), {{LEFT, Up}});
    Keyboard::Check(dispatcher.Process({CAPSLOCK, Up}), {});
}

void UnmatchedReleases()
{
    Keyboard k;
    k.Expect(LEFTCTRL, Up, {{LEFTCTRL, Up}});
    k.Expect(RIGHTSHIFT, Up, {{RIGHTSHIFT, Up}});
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(D, Down, {{LEFTCTRL, Down}});
    k.Expect(LEFTCTRL, Up, {});
    k.Expect(D, Up, {{LEFTCTRL, Up}});
}

void SharedOutputs()
{
    Keyboard k;
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(W, Down, {{F9, Down}});
    k.Expect(N_9, Down, {{F9, Repeat}});
    k.Expect(N_9, Up, {});
    k.Expect(F9, Down, {{F9, Repeat}});
    k.Expect(W, Up, {});
    k.Expect(F9, Up, {{F9, Up}});

    k.Expect(D, Down, {{LEFTCTRL, Down}});
    k.Expect(LEFTCTRL, Down, {});
    k.Expect(D, Up, {});
    k.Expect(LEFTCTRL, Up, {{LEFTCTRL, Up}});
    k.Expect(CAPSLOCK, Up, {});
}

void MultipleOutputs()
{
    Keyboard k;
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(RIGHTSHIFT, Down, {});
    k.Expect(L, Down, {{RIGHT, Down}, {LEFT, Down}});
    k.Expect(L, Repeat, {{RIGHT, Repeat}, {LEFT, Repeat}});
    k.Expect(L, Up, {{RIGHT, Up}, {LEFT, Up}});
    k.Expect(RIGHTSHIFT, Up, {});
    k.Expect(CAPSLOCK, Up, {});
}

#if LINUX
void UnmatchedRepeats()
{
    Keyboard k;
    k.Expect(J, Repeat, {{J, Repeat}});
    k.Expect(J, Up, {{J, Up}});
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(J, Down, {{LEFT, Down}});
    k.Expect(LEFT, Repeat, {});
    k.Expect(J, Up, {{LEFT, Up}});
}
#endif

void EarlyCapsRelease()
{
    Keyboard k;
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(J, Down, {{LEFT, Down}});
    k.Expect(CAPSLOCK, Up, {});
    k.Expect(J, Repeat, {{LEFT, Repeat}});
    k.Expect(J, Up, {{LEFT, Up}});
}

void RepeatingTap()
{
    struct TapLayer : Layers::BaseHotKeyLayer
    {
        TapLayer()
        {
            RegisterHotKey(F1, Tap);
        }

        static void Tap(Core::KeyContext& context, KeyCode hot_key)
        {
            if (context.key.Is(Q))
                SendTap(PAUSE, LEFTCTRL, context, hot_key);
        }
    };

    KeyDispatcher dispatcher(std::make_unique<TapLayer>());
    Keyboard::Check(dispatcher.Process({F1, Down}), {});
    Keyboard::Check(dispatcher.Process({Q, Down}), {{LEFTCTRL, Down}, {PAUSE, Down}, {PAUSE, Up}, {LEFTCTRL, Up}});
    Keyboard::Check(dispatcher.Process({Q, Repeat}), {{LEFTCTRL, Down}, {PAUSE, Down}, {PAUSE, Up}, {LEFTCTRL, Up}});
    Keyboard::Check(dispatcher.Process({Q, Up}), {});
    Keyboard::Check(dispatcher.Process({F1, Up}), {});
}

void HeldControl()
{
    Keyboard k;
    k.Expect(LEFTCTRL, Down, {{LEFTCTRL, Down}});
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(Q, Down, {{PAUSE, Down}, {PAUSE, Up}});
    k.Expect(CAPSLOCK, Up, {});
    k.Expect(Q, Repeat, {});
    k.Expect(Q, Up, {});
    k.Expect(LEFTCTRL, Up, {{LEFTCTRL, Up}});
}

void HeldPause()
{
    Keyboard k;
    k.Expect(PAUSE, Down, {{PAUSE, Down}});
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(Q, Down, {});
    k.Expect(Q, Repeat, {});
    k.Expect(PAUSE, Up, {{PAUSE, Up}});
    k.Expect(Q, Repeat, {});
    k.Expect(Q, Down, {});
    k.Expect(Q, Up, {});
    k.Expect(Q, Down, {{LEFTCTRL, Down}, {PAUSE, Down}, {PAUSE, Up}, {LEFTCTRL, Up}});
    k.Expect(Q, Up, {});
    k.Expect(CAPSLOCK, Up, {});
}

void ResetDuringMapping()
{
    Keyboard k;
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(J, Down, {{LEFT, Down}});
    k.Reset();
    k.Expect(J, Down, {{J, Down}});
    k.Expect(J, Up, {{J, Up}});
    k.Expect(LEFT, Down, {{LEFT, Down}});
    k.Expect(LEFT, Up, {{LEFT, Up}});
}

void RightShiftPassThrough()
{
    Keyboard k;
    k.Expect(RIGHTSHIFT, Down, {});
    k.Expect(A, Down, {{RIGHTSHIFT, Down}, {A, Down}, {RIGHTSHIFT, Up}});
    k.Expect(A, Repeat, {{RIGHTSHIFT, Down}, {A, Repeat}, {RIGHTSHIFT, Up}});
    k.Expect(A, Up, {{A, Up}});
    k.Expect(RIGHTSHIFT, Up, {});
    k.Expect(RIGHTSHIFT, Down, {});
    k.Expect(RIGHTSHIFT, Up, {{RIGHTSHIFT, Down}, {RIGHTSHIFT, Up}});
}

void ShiftedMappings()
{
    struct Mapping { KeyCode source, output; };
    for (auto [source, output] : {Mapping{G, DELETE}, Mapping{J, LEFT}, Mapping{N_7, F7}})
    {
        Keyboard k;
        k.Expect(RIGHTSHIFT, Down, {});
        k.Expect(CAPSLOCK, Down, {});
        k.Expect(source, Down, {{RIGHTSHIFT, Down}, {output, Down}, {RIGHTSHIFT, Up}});
        k.Expect(CAPSLOCK, Up, {});
        k.Expect(source, Repeat, {{RIGHTSHIFT, Down}, {output, Repeat}, {RIGHTSHIFT, Up}});
        k.Expect(RIGHTSHIFT, Up, {});
        k.Expect(source, Repeat, {{output, Repeat}});
        k.Expect(source, Up, {{output, Up}});
    }

    Keyboard k;
    k.Expect(RIGHTSHIFT, Down, {});
    k.Expect(P, Down, {{UP, Down}});
    k.Expect(P, Repeat, {{UP, Repeat}});
    k.Expect(P, Up, {{UP, Up}});
    k.Expect(RIGHTSHIFT, Up, {});
}
