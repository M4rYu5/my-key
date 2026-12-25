#include "Keyboard.h"

#include <memory>
#include <utility>

import KeyUtils;
import Layers;

using namespace HaKey;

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
                context.output.SendMappedKey(F1, NUMLOCK);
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

void MappedModifierAllowsHotstring()
{
    struct Layer : Layers::BaseHotKeyLayer
    {
        Layer() { RegisterHotKey(F1).Map(LEFTCTRL, A); }
    };
    KeyDispatcher dispatcher(std::make_unique<Layer>(), std::make_unique<Layers::StringReplaceLayer>());
    dispatcher.Process({F1, Down});
    dispatcher.Process({LEFTCTRL, Down});
    for (auto code : {N_4, V, I})
    {
        dispatcher.Process({code, Down});
        dispatcher.Process({code, Up});
    }
    dispatcher.Process({D, Down});
    const auto& events = dispatcher.Process({D, Up});
    if (events.size() <= 1 || !events[1].Is(BACKSPACE) || !events[1].IsDown())
        throw std::runtime_error("A consumed Ctrl prevented hotstring expansion");
    Keyboard::Check(dispatcher.Process({LEFTCTRL, Up}), {{A, Up}});
    Keyboard::Check(dispatcher.Process({F1, Up}), {});
}

static void ExpectTriggerCollision(const std::string& first, const std::string& second, auto construct)
{
    try
    {
        construct();
    }
    catch (const std::invalid_argument& error)
    {
        const std::string message = error.what();
        const auto first_pos = message.find("'" + first + "'");
        if (first_pos == std::string::npos ||
            message.find("'" + second + "'", first == second ? first_pos + 1 : 0) == std::string::npos)
            throw std::runtime_error("The error did not name both conflicting triggers: " + message);
        return;
    }
    throw std::runtime_error("Accepted conflicting triggers: " + first + ", " + second);
}

void OverlappingHotstrings()
{
    struct Layer : Layers::BaseStringLayer
    {
        Layer(const char* first, const char* second)
            : BaseStringLayer({{first, [] { return "x"; }}, {second, [] { return "y"; }}}) {}

        void OnKey(Core::KeyContext&) override {}
    };

    for (auto pair : {std::pair{"ab", "abc"}, {"abc", "bc"}, {"abcde", "bcd"}, {"abc", "abc"}})
        ExpectTriggerCollision(pair.first, pair.second, [&] { Layer layer(pair.first, pair.second); });
    Layer layer("abc", "abd");
}

struct TestStringLayer : Layers::BaseStringLayer
{
    explicit TestStringLayer(const char* trigger) : BaseStringLayer({{trigger, [] { return "x"; }}}) {}

    void OnKey(Core::KeyContext& context) override
    {
        next(context);
        ProcessKey(context);
    }
};

void CrossLayerHotstringCollisions()
{
    auto construct = [](const char* first, const char* second) {
        KeyDispatcher dispatcher(std::make_unique<TestStringLayer>(first),
                                 std::make_unique<Layers::HomeRowNavigation>(),
                                 std::make_unique<TestStringLayer>(second));
    };
    for (auto pair : {std::pair{"abc", "bc"}, {"ab", "abc"}, {"abcde", "bcd"}, {"abc", "abc"}})
        ExpectTriggerCollision(pair.first, pair.second, [&] { construct(pair.first, pair.second); });
    construct("abc", "abd");
}

void CrossLayerHotstringAfterExpansion()
{
    for (bool reverse : {false, true})
    {
        auto first = std::make_unique<TestStringLayer>("ab");
        auto second = std::make_unique<TestStringLayer>("bc");
        if (reverse)
            std::swap(first, second);
        KeyDispatcher dispatcher(std::move(first), std::move(second));

        Keyboard::Check(dispatcher.Process({A, Down}), {{A, Down}});
        Keyboard::Check(dispatcher.Process({A, Up}), {{A, Up}});
        Keyboard::Check(dispatcher.Process({B, Down}), {{B, Down}});
        Keyboard::Check(dispatcher.Process({B, Up}), {
            {B, Up}, {BACKSPACE, Down}, {BACKSPACE, Up},
            {BACKSPACE, Down}, {BACKSPACE, Up}, {X, Down}, {X, Up}});
        // The b was erased by the first expansion, so bc cannot match.
        Keyboard::Check(dispatcher.Process({C, Down}), {{C, Down}});
        Keyboard::Check(dispatcher.Process({C, Up}), {{C, Up}});
    }
}
