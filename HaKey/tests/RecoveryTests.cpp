#include "Keyboard.h"

#include <memory>
#include <span>

import Layers;

using namespace HaKey;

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

void RecoverMappedHotKeyOutput()
{
    struct Layer : Layers::BaseHotKeyLayer
    {
        Layer()
        {
            RegisterHotKey(F1).Map(J, RIGHTSHIFT);
            RegisterHotKey(RIGHTSHIFT);
        }
    };

    for (bool mapping_still_held : {false, true})
    {
        KeyDispatcher dispatcher(std::make_unique<Layer>());
        Keyboard::Check(dispatcher.Process({F1, Down}), {});
        Keyboard::Check(dispatcher.Process({J, Down}), {{RIGHTSHIFT, Down}});
        const KeyCode only_shift[] = {RIGHTSHIFT};
        const KeyCode both_owners[] = {J, RIGHTSHIFT};
        Keyboard::Check(dispatcher.Reconcile(mapping_still_held
            ? std::span<const KeyCode>(both_owners) : std::span<const KeyCode>(only_shift)), {});

        if (mapping_still_held)
        {
            Keyboard::Check(dispatcher.Process({RIGHTSHIFT, Up}), {});
            Keyboard::Check(dispatcher.Process({J, Up}), {{RIGHTSHIFT, Up}});
        }
        else
            Keyboard::Check(dispatcher.Process({RIGHTSHIFT, Up}), {{RIGHTSHIFT, Up}});

        Keyboard::Check(dispatcher.Reconcile({}), {});
    }
}
