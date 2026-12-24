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

    void Recover(std::initializer_list<KeyCode> physical, std::initializer_list<Core::Key> expected,
                 std::source_location location = std::source_location::current())
    {
        Check(dispatcher.Reconcile(physical), expected, location);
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

void RemapHotKeys()
{
    KeyDispatcher dispatcher(std::make_unique<Layers::_60KeyRemap>());
    Keyboard::Check(dispatcher.Process({CAPSLOCK, Down}), {});
    Keyboard::Check(dispatcher.Process({G, Down}), {{DELETE, Down}});
    Keyboard::Check(dispatcher.Process({G, Up}), {{DELETE, Up}});
    Keyboard::Check(dispatcher.Process({CAPSLOCK, Up}), {});

    const KeyCode held[] = {RIGHTSHIFT};
    Keyboard::Check(dispatcher.Reconcile(held), {});
    Keyboard::Check(dispatcher.Process({P, Down}), {{UP, Down}});
    Keyboard::Check(dispatcher.Process({P, Up}), {{UP, Up}});
    Keyboard::Check(dispatcher.Process({RIGHTSHIFT, Up}), {});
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

void SuppressedHotstring()
{
    Keyboard k;
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(N_4, Down, {{F4, Down}});
    k.Expect(N_4, Up, {{F4, Up}});
    k.Expect(V, Down, {{V, Down}});
    k.Expect(V, Up, {{V, Up}});
    k.Expect(I, Down, {{UP, Down}});
    k.Expect(I, Up, {{UP, Up}});
    k.Expect(D, Down, {{LEFTCTRL, Down}});
    k.Expect(D, Up, {{LEFTCTRL, Up}});
    k.Expect(CAPSLOCK, Up, {});
}

void OrdinaryHotstring()
{
    Keyboard k;
    // A partial match fills the buffer before the valid trigger completes.
    for (auto code : {J, N_4, V, I, N_4, V, I, D})
    {
        k.Expect(code, Down, {{code, Down}});
        if (code != D)
            k.Expect(code, Up, {{code, Up}});
    }
    const auto& events = k.Send(D, Up);
    if (events.size() < 10 || events.front().code != D || events.front().state != Up)
        throw std::runtime_error("Expected trigger release before replacement");
    for (size_t i = 1; i <= 8; ++i)
        if (events[i].code != BACKSPACE || events[i].state != (i % 2 ? Down : Up))
            throw std::runtime_error("Expected four backspace taps");

    // Decode the emitted US keyboard taps, including Shift and its release.
    std::string text;
    size_t i = 9;
    while (i < events.size())
    {
        const bool shifted = events[i].code == LEFTSHIFT;
        auto consume = [&](KeyCode code, KeyState state)
        {
            if (i == events.size() || events[i].code != code || events[i].state != state)
                throw std::runtime_error("Unbalanced replacement keystroke");
            ++i;
        };
        if (shifted)
            consume(LEFTSHIFT, Down);
        const auto code = events.at(i).code;
        consume(code, Down);
        consume(code, Up);
        char c = Utils::KeyCodeToChar(code);
        if (shifted)
        {
            consume(LEFTSHIFT, Up);
            if (c >= 'a' && c <= 'z') c = c - 'a' + 'A';
            else if (c == '9') c = '(';
            else if (c == '0') c = ')';
            else throw std::runtime_error("Unexpected shifted key");
        }
        text += c;
    }
    if (text != "document.getElementsByTagName('video')[0].playbackRate = 3")
        throw std::runtime_error("Unexpected 4vid replacement: " + text);
}

void InterruptedHotstring()
{
    {
        Keyboard k;
        // An unrelated character must break the trigger, not be skipped.
        for (auto code : {N_4, V, X, I, D})
        {
            k.Expect(code, Down, {{code, Down}});
            k.Expect(code, Up, {{code, Up}});
        }
    }

    for (auto interrupt : {X, BACKSPACE})
    {
        Keyboard k;
        for (auto code : {N_4, V, I})
        {
            k.Send(code, Down);
            k.Send(code, Up);
        }
        k.Send(D, Down);
        k.Expect(interrupt, Down, {{interrupt, Down}});
        k.Expect(D, Up, {{D, Up}});
        k.Expect(interrupt, Up, {{interrupt, Up}});
    }
}

#if LINUX
void DroppedInput()
{
    System::LinuxInputSync sync;
    using Action = System::LinuxInputSync::Action;
    if (sync.Observe(EV_KEY, KEY_A) != Action::Forward ||
        sync.Observe(EV_SYN, SYN_DROPPED) != Action::Ignore ||
        sync.Observe(EV_KEY, KEY_A) != Action::Ignore ||
        sync.Observe(EV_SYN, SYN_DROPPED) != Action::Ignore ||
        sync.Observe(EV_LED, LED_CAPSL) != Action::Ignore ||
        sync.Observe(EV_SYN, SYN_REPORT) != Action::Reconcile ||
        sync.Observe(EV_KEY, KEY_B) != Action::Forward ||
        sync.Observe(EV_SYN, SYN_REPORT) != Action::Forward)
        throw std::runtime_error("Incorrect input recovery boundary");
}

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

void ModifiedHotstring()
{
    for (auto modifier : {LEFTCTRL, LEFTSHIFT, RIGHTSHIFT, RIGHTALT, LEFTMETA})
    {
        Keyboard k;
        k.Send(modifier, Down);
        k.Send(N_4, Down);
        k.Send(N_4, Up);
        k.Send(modifier, Up);
        for (auto c : {V, I, D})
        {
            k.Expect(c, Down, {{c, Down}});
            k.Expect(c, Up, {{c, Up}});
        }
    }

    // Caps+D keeps its generated Ctrl active after Caps is released.
    Keyboard k;
    k.Send(CAPSLOCK, Down);
    k.Expect(D, Down, {{LEFTCTRL, Down}});
    k.Send(CAPSLOCK, Up);
    k.Send(N_4, Down);
    k.Send(N_4, Up);
    k.Expect(D, Up, {{LEFTCTRL, Up}});
    for (auto c : {V, I, D})
    {
        k.Expect(c, Down, {{c, Down}});
        k.Expect(c, Up, {{c, Up}});
    }
}

void RepeatedHotstring()
{
    Keyboard k;
    k.Send(N_4, Down);
    k.Send(N_4, Up);
    k.Send(V, Down);
    k.Expect(V, Repeat, {{V, Repeat}});
    k.Send(V, Up);
    k.Send(I, Down);
    k.Send(I, Up);
    k.Send(D, Down);
    k.Expect(D, Up, {{D, Up}});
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

void CapsLockHotstring()
{
    Keyboard k;
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(CAPSLOCK, Up, {{CAPSLOCK, Down}, {CAPSLOCK, Up}});
    k.Reset();
    for (auto c : {N_4, V, I, D})
    {
        k.Expect(c, Down, {{c, Down}});
        k.Expect(c, Up, {{c, Up}});
    }
    k.Send(CAPSLOCK, Down);
    k.Send(CAPSLOCK, Up);
    // Using CapsLock as a mapping prefix must not toggle it back on.
    k.Expect(CAPSLOCK, Down, {});
    k.Expect(J, Down, {{LEFT, Down}});
    k.Expect(J, Up, {{LEFT, Up}});
    k.Expect(CAPSLOCK, Up, {});
    for (auto c : {N_4, V, I, D})
    {
        k.Send(c, Down);
        if (c != D) k.Send(c, Up);
    }
    if (k.Send(D, Up).size() <= 9)
        throw std::runtime_error("Expected expansion after disabling CapsLock");
}

void NumLockHotstring()
{
    Keyboard k;
    k.Send(KP_4, Down);
    k.Send(KP_4, Up);
    for (auto c : {V, I, D})
    {
        k.Expect(c, Down, {{c, Down}});
        k.Expect(c, Up, {{c, Up}});
    }
    k.Send(NUMLOCK, Down);
    k.Send(NUMLOCK, Repeat);
    k.Send(NUMLOCK, Up);
    k.Reset();
    for (auto c : {KP_4, V, I, D})
    {
        k.Send(c, Down);
        if (c != D) k.Send(c, Up);
    }
    if (k.Send(D, Up).size() <= 9)
        throw std::runtime_error("Expected numeric keypad trigger with NumLock enabled");
}

void PassThroughCapsLock()
{
    KeyDispatcher dispatcher(std::make_unique<Layers::StringReplaceLayer>());
    Keyboard::Check(dispatcher.Process({CAPSLOCK, Down}), {{CAPSLOCK, Down}});
    Keyboard::Check(dispatcher.Process({CAPSLOCK, Up}), {{CAPSLOCK, Up}});
    // The text is 4VID even without any Caps Lock mappings.
    for (auto code : {N_4, V, I, D})
    {
        Keyboard::Check(dispatcher.Process({code, Down}), {{code, Down}});
        Keyboard::Check(dispatcher.Process({code, Up}), {{code, Up}});
    }
}

void RemappedNumLock()
{
    struct LockLayer : Core::KeyChainHandler
    {
        void OnKey(Core::KeyContext& context) override
        {
            if (context.key.Is(NUMLOCK))
                context.SuppressKey();
            if (context.key.Is(F1) && context.IsFirstDown())
            {
                context.keyboard.AddMappedKey(F1, NUMLOCK, context.result);
                context.SuppressKey();
            }
            next(context);
        }
    };

    KeyDispatcher dispatcher(std::make_unique<LockLayer>(), std::make_unique<Layers::StringReplaceLayer>());
    auto expands = [&] {
        for (auto code : {KP_4, V, I})
        {
            dispatcher.Process({code, Down});
            dispatcher.Process({code, Up});
        }
        dispatcher.Process({D, Down});
        return dispatcher.Process({D, Up}).size() > 9;
    };

    Keyboard::Check(dispatcher.Process({NUMLOCK, Down}), {});
    Keyboard::Check(dispatcher.Process({NUMLOCK, Up}), {});
    if (expands())
        throw std::runtime_error("Suppressed Num Lock enabled keypad matching");

    Keyboard::Check(dispatcher.Process({F1, Down}), {{NUMLOCK, Down}});
    Keyboard::Check(dispatcher.Process({F1, Repeat}), {{NUMLOCK, Repeat}});
    Keyboard::Check(dispatcher.Reconcile({}), {{NUMLOCK, Up}});
    if (!expands())
        throw std::runtime_error("Mapped Num Lock did not enable keypad matching");

    dispatcher.Process({F1, Down});
    dispatcher.Process({F1, Up});
    if (expands())
        throw std::runtime_error("Num Lock did not toggle after a recovered release");
}

void RecoverMappings()
{
    Keyboard k;
    k.Send(CAPSLOCK, Down);
    k.Send(D, Down);
    k.Send(J, Down);
    k.Recover({J}, {{LEFTCTRL, Up}});
    k.Expect(J, Repeat, {{LEFT, Repeat}});
    k.Expect(J, Up, {{LEFT, Up}});
    k.Expect(D, Down, {{D, Down}});
    k.Recover({}, {{D, Up}});

    k.Send(CAPSLOCK, Down);
    k.Send(W, Down);
    k.Send(N_9, Down);
    k.Recover({W}, {});
    k.Recover({}, {{F9, Up}});

    k.Send(CAPSLOCK, Down);
    k.Send(RIGHTSHIFT, Down);
    k.Send(L, Down);
    k.Recover({}, {{RIGHT, Up}, {LEFT, Up}});
}

void RecoverSnapshot()
{
    Keyboard k;
    k.Send(CAPSLOCK, Down);
    k.Send(D, Down);
    k.Recover({LEFTCTRL, Q}, {});
    k.Expect(Q, Up, {});
    k.Expect(LEFTCTRL, Up, {{LEFTCTRL, Up}});
    k.Recover({RIGHTALT}, {{RIGHTALT, Down}});
    k.Recover({}, {{RIGHTALT, Up}});
    k.Recover({CAPSLOCK, RIGHTSHIFT}, {});
    k.Expect(CAPSLOCK, Up, {});
    k.Expect(RIGHTSHIFT, Up, {});
}

void RecoverRightShift()
{
    const KeyCode held[] = {RIGHTSHIFT};
    KeyDispatcher bare;
    Keyboard::Check(bare.Reconcile(held), {{RIGHTSHIFT, Down}});
    Keyboard::Check(bare.Process({RIGHTSHIFT, Up}), {{RIGHTSHIFT, Up}});

    Keyboard k;
    k.Recover({RIGHTSHIFT}, {});
    k.Expect(A, Down, {{RIGHTSHIFT, Down}, {A, Down}, {RIGHTSHIFT, Up}});
    k.Expect(A, Up, {{A, Up}});
    k.Expect(RIGHTSHIFT, Up, {});
}

void RecoverHotstring()
{
    Keyboard k;
    for (auto c : {N_4, V, I})
    {
        k.Send(c, Down);
        k.Send(c, Up);
    }
    k.Send(D, Down);
    k.Recover({D}, {});
    k.Expect(D, Up, {{D, Up}});
}

void RepressedShift()
{
    for (bool missed_release : {false, true})
    {
        Keyboard k;
        k.Expect(RIGHTSHIFT, Down, {});
        k.Expect(P, Down, {{UP, Down}});
        if (missed_release)
            k.Recover({P}, {});
        else
            k.Expect(RIGHTSHIFT, Up, {});
        k.Expect(RIGHTSHIFT, Down, {});
        k.Expect(P, Repeat, {{RIGHTSHIFT, Down}, {UP, Repeat}, {RIGHTSHIFT, Up}});
        k.Expect(RIGHTSHIFT, Up, {});
        k.Expect(P, Up, {{UP, Up}});
    }
}

void RecoverOutputOwnership()
{
    Keyboard k;
    k.Send(CAPSLOCK, Down);
    k.Expect(J, Down, {{LEFT, Down}});
    k.Recover({LEFT}, {});
    k.Expect(LEFT, Repeat, {{LEFT, Repeat}});
    k.Expect(LEFT, Up, {{LEFT, Up}});

    k.Send(CAPSLOCK, Down);
    k.Expect(W, Down, {{F9, Down}});
    k.Recover({W, F9}, {});
    k.Expect(W, Up, {});
    k.Expect(F9, Up, {{F9, Up}});
}
