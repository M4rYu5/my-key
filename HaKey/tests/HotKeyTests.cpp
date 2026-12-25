#include "Keyboard.h"

#include <memory>
#include <type_traits>

import Layers;

using namespace HaKey;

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
            RegisterHotKey(F1).MapTap(Q, PAUSE, LEFTCTRL);
        }
    };

    KeyDispatcher dispatcher(std::make_unique<TapLayer>());
    Keyboard::Check(dispatcher.Process({F1, Down}), {});
    Keyboard::Check(dispatcher.Process({Q, Down}), {{LEFTCTRL, Down}, {PAUSE, Down}, {PAUSE, Up}, {LEFTCTRL, Up}});
    Keyboard::Check(dispatcher.Process({Q, Repeat}), {{LEFTCTRL, Down}, {PAUSE, Down}, {PAUSE, Up}, {LEFTCTRL, Up}});
    Keyboard::Check(dispatcher.Process({Q, Up}), {});
    Keyboard::Check(dispatcher.Process({F1, Up}), {});
}

void CheckOverlappingActions(bool repeat_first, bool repeat_second,
                             std::initializer_list<Core::Key> expected_repeat)
{
    struct TapLayer : Layers::BaseHotKeyLayer
    {
        TapLayer(KeyCode target, bool repeat)
        {
            RegisterHotKey(F1).MapTap(Q, target, NONE, repeat);
        }
    };

    KeyDispatcher dispatcher(std::make_unique<TapLayer>(A, repeat_first),
                             std::make_unique<TapLayer>(B, repeat_second));
    Keyboard::Check(dispatcher.Process({F1, Down}), {});
    Keyboard::Check(dispatcher.Process({Q, Down}), {{A, Down}, {A, Up}, {B, Down}, {B, Up}});
    Keyboard::Check(dispatcher.Process({F1, Up}), {});
    Keyboard::Check(dispatcher.Process({Q, Repeat}), expected_repeat);
    Keyboard::Check(dispatcher.Process({Q, Down}), expected_repeat);
    Keyboard::Check(dispatcher.Process({Q, Up}), {});
    Keyboard::Check(dispatcher.Process({Q, Down}), {{Q, Down}});
    Keyboard::Check(dispatcher.Process({Q, Up}), {{Q, Up}});
}

void OverlappingRepeatActions()
{
    CheckOverlappingActions(true, true, {{A, Down}, {A, Up}, {B, Down}, {B, Up}});
}

void MixedRepeatActions()
{
    CheckOverlappingActions(true, false, {{A, Down}, {A, Up}});
    CheckOverlappingActions(false, true, {{B, Down}, {B, Up}});
}

void OverlappingOneShotActions()
{
    CheckOverlappingActions(false, false, {});
}

void OverlappingModifierHotKeys()
{
    struct ModifierLayer : Layers::BaseHotKeyLayer
    {
        ModifierLayer()
        {
            RegisterHotKey(LEFTCTRL).MapTap(Q, A);
            RegisterHotKey(RIGHTSHIFT).MapTap(Q, B);
        }
    };

    KeyDispatcher dispatcher(std::make_unique<ModifierLayer>());
    Keyboard::Check(dispatcher.Process({LEFTCTRL, Down}), {});
    Keyboard::Check(dispatcher.Process({RIGHTSHIFT, Down}), {});
    Keyboard::Check(dispatcher.Process({Q, Down}), {{A, Down}, {A, Up}, {B, Down}, {B, Up}});
    Keyboard::Check(dispatcher.Process({Q, Repeat}), {{A, Down}, {A, Up}, {B, Down}, {B, Up}});

    // A new Ctrl press should modify the repeats while the original Shift stays consumed.
    Keyboard::Check(dispatcher.Process({LEFTCTRL, Up}), {});
    Keyboard::Check(dispatcher.Process({LEFTCTRL, Down}), {});
    Keyboard::Check(dispatcher.Process({Q, Down}),
                    {{LEFTCTRL, Down}, {A, Down}, {A, Up}, {B, Down}, {B, Up}, {LEFTCTRL, Up}});
    Keyboard::Check(dispatcher.Process({Q, Up}), {});
    Keyboard::Check(dispatcher.Process({RIGHTSHIFT, Up}), {});
    Keyboard::Check(dispatcher.Process({LEFTCTRL, Up}), {});
}

void MixedMappingOrder()
{
    struct MixedLayer : Layers::BaseHotKeyLayer
    {
        MixedLayer()
        {
            RegisterHotKey(F1).MapTap(Q, A);
            RegisterHotKey(F2).Map(Q, B);
            RegisterHotKey(F3).MapTap(Q, C, NONE, false);
            RegisterHotKey(F4).MapTap(Q, D);
            RegisterHotKey(F5).Map(Q, E);
        }
    };

    KeyDispatcher dispatcher(std::make_unique<MixedLayer>());
    for (auto key : {F1, F2, F3, F4, F5})
        Keyboard::Check(dispatcher.Process({key, Down}), {});
    Keyboard::Check(dispatcher.Process({Q, Down}),
                    {{A, Down}, {A, Up}, {B, Down}, {C, Down}, {C, Up}, {D, Down}, {D, Up}, {E, Down}});
    for (auto key : {F1, F2, F3, F4, F5})
        Keyboard::Check(dispatcher.Process({key, Up}), {});
    for (auto state : {Repeat, Down})
        Keyboard::Check(dispatcher.Process({Q, state}),
                        {{A, Down}, {A, Up}, {B, Repeat}, {D, Down}, {D, Up}, {E, Repeat}});
    Keyboard::Check(dispatcher.Process({Q, Up}), {{B, Up}, {E, Up}});
}

void MultipleHotKeyBindings()
{
    struct TestLayer : Layers::BaseHotKeyLayer
    {
        TestLayer()
        {
            auto& first = RegisterHotKey(F1);
            auto& second = RegisterHotKey(F2);
            static_assert(!std::is_copy_constructible_v<std::remove_reference_t<decltype(first)>>);
            first.MapTap(Q, ESC);
            second.MapAction(Q, [](const Core::KeyOutput& output)
            {
                output.Tap(A);
                output.Tap(B);
            });
        }
    };

    KeyDispatcher dispatcher(std::make_unique<TestLayer>());
    Keyboard::Check(dispatcher.Process({F1, Down}), {});
    Keyboard::Check(dispatcher.Process({Q, Down}), {{ESC, Down}, {ESC, Up}});
    Keyboard::Check(dispatcher.Process({Q, Up}), {});
    Keyboard::Check(dispatcher.Process({F1, Up}), {});
    Keyboard::Check(dispatcher.Process({F2, Down}), {});
    Keyboard::Check(dispatcher.Process({Q, Down}), {{A, Down}, {A, Up}, {B, Down}, {B, Up}});
    Keyboard::Check(dispatcher.Process({Q, Up}), {});
    Keyboard::Check(dispatcher.Process({F2, Up}), {});
}

void MappedHotKeySource()
{
    struct TestLayer : Layers::BaseHotKeyLayer
    {
        TestLayer()
        {
            RegisterHotKey(F1).Map(F2, A);
            RegisterHotKey(F2).Map(J, LEFT);
        }
    };

    KeyDispatcher dispatcher(std::make_unique<TestLayer>());
    Keyboard::Check(dispatcher.Process({F1, Down}), {});
    Keyboard::Check(dispatcher.Process({F2, Down}), {{A, Down}});
    Keyboard::Check(dispatcher.Process({F2, Up}), {{A, Up}});
    Keyboard::Check(dispatcher.Process({F1, Up}), {});

    // A fresh press still gets its standalone tap.
    Keyboard::Check(dispatcher.Process({F2, Down}), {});
    Keyboard::Check(dispatcher.Process({F2, Up}), {{F2, Down}, {F2, Up}});
}

void DuplicateHotKeyRegistration()
{
    struct TestLayer : Layers::BaseHotKeyLayer
    {
        TestLayer()
        {
            auto& first = RegisterHotKey(F1);
            first.Map(J, LEFT);
            first.MapTap(K, ESC);
            first.Map(L, RIGHT);

            auto& again = RegisterHotKey(F1);
            again.MapTap(J, HOME);
            again.Map(K, DOWN);
        }
    };

    KeyDispatcher dispatcher(std::make_unique<TestLayer>());
    Keyboard::Check(dispatcher.Process({F1, Down}), {});
    Keyboard::Check(dispatcher.Process({J, Down}), {{HOME, Down}, {HOME, Up}});
    Keyboard::Check(dispatcher.Process({J, Up}), {});
    Keyboard::Check(dispatcher.Process({K, Down}), {{DOWN, Down}});
    Keyboard::Check(dispatcher.Process({K, Repeat}), {{DOWN, Repeat}});
    Keyboard::Check(dispatcher.Process({K, Up}), {{DOWN, Up}});
    Keyboard::Check(dispatcher.Process({L, Down}), {{RIGHT, Down}});
    Keyboard::Check(dispatcher.Process({L, Up}), {{RIGHT, Up}});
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

void MappedModifierSource()
{
    struct Layer : Layers::BaseHotKeyLayer
    {
        explicit Layer(KeyCode output) { RegisterHotKey(F1).Map(LEFTCTRL, output); }
    };

    for (auto output : {A, RIGHTSHIFT})
    {
        KeyDispatcher dispatcher(std::make_unique<Layer>(output));
        Keyboard::Check(dispatcher.Process({F1, Down}), {});
        Keyboard::Check(dispatcher.Process({LEFTCTRL, Down}), {{output, Down}});
        Keyboard::Check(dispatcher.Process({LEFTCTRL, Down}), {{output, Repeat}});
        Keyboard::Check(dispatcher.Process({X, Down}), {{X, Down}});
        Keyboard::Check(dispatcher.Process({X, Up}), {{X, Up}});
        Keyboard::Check(dispatcher.Process({LEFTCTRL, Up}), {{output, Up}});
        Keyboard::Check(dispatcher.Process({F1, Up}), {});
    }
}

void MappedModifierHeld()
{
    struct Layer : Layers::BaseHotKeyLayer
    {
        Layer() { RegisterHotKey(F1).Map(LEFTCTRL, A); }
    };

    KeyDispatcher dispatcher(std::make_unique<Layer>());
    Keyboard::Check(dispatcher.Process({F1, Down}), {});
    Keyboard::Check(dispatcher.Process({LEFTCTRL, Down}), {{A, Down}});
    Keyboard::Check(dispatcher.Process({X, Down}), {{X, Down}});
    Keyboard::Check(dispatcher.Process({F1, Up}), {});
    Keyboard::Check(dispatcher.Process({X, Repeat}), {{X, Repeat}});
    Keyboard::Check(dispatcher.Process({X, Up}), {{X, Up}});
    Keyboard::Check(dispatcher.Process({Y, Down}), {{Y, Down}});
    Keyboard::Check(dispatcher.Process({Y, Up}), {{Y, Up}});
    Keyboard::Check(dispatcher.Process({LEFTCTRL, Up}), {{A, Up}});
}
