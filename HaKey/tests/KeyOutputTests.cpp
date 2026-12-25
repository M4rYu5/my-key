#include "Keyboard.h"

using namespace HaKey;

void HeldKeyOutput()
{
    Core::KeyContext context;
    context.Reset({J, Down});
    context.output.SendMappedKey(J, LEFT);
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
    context.output.SendMappedKey(D, LEFTCTRL);
    context.Reset();

    context.output.Tap(Q, LEFTCTRL);
    Keyboard::Check(context.result.keys, {{LEFTCTRL, Down}, {Q, Down}, {Q, Up}, {LEFTCTRL, Up}});
}

void MappedOutputOwnership()
{
    Core::KeyContext context;
    context.Reset({J, Down});
    context.output.SendMappedKey(J, LEFT);
    context.output.SendMappedKey(J, LEFT);
    Keyboard::Check(context.result.keys, {{LEFT, Down}});

    context.Reset({LEFT, Down});
    context.output.SendPassThrough(context.key, context.IsFirstDown());
    Keyboard::Check(context.result.keys, {{LEFT, Repeat}});

    context.Reset({J, Up});
    context.output.ReplayMapping(context.key);
    Keyboard::Check(context.result.keys, {});
    context.output.EndEvent(context.key);

    context.Reset({LEFT, Up});
    context.output.SendPassThrough(context.key, context.IsFirstDown());
    Keyboard::Check(context.result.keys, {{LEFT, Up}});
}

void MappedActionUsesCurrentOwnership()
{
    Core::KeyContext context;
    context.Reset({D, Down});
    context.output.SendMappedKey(D, LEFTCTRL);
    context.Reset({Q, Down});
    context.output.SendMappedAction(Q, [](const Core::KeyOutput& output)
    {
        output.Tap(PAUSE, LEFTCTRL);
    });
    Keyboard::Check(context.result.keys, {{PAUSE, Down}, {PAUSE, Up}});

    context.Reset({D, Up});
    context.output.ReplayMapping(context.key);
    Keyboard::Check(context.result.keys, {{LEFTCTRL, Up}});
    context.output.EndEvent(context.key);

    context.Reset({Q, Repeat});
    context.output.ReplayMapping(context.key);
    Keyboard::Check(context.result.keys, {{LEFTCTRL, Down}, {PAUSE, Down}, {PAUSE, Up}, {LEFTCTRL, Up}});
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

void BalancedTemporaryOutput()
{
    Core::KeyContext context;
    context.Reset({J, Down});
    context.output.SendMappedAction(J, [](const Core::KeyOutput& output)
    {
        output.Send(LEFTCTRL, Down);
        output.Tap(A);
        output.Send(LEFTCTRL, Up);
    });
    Keyboard::Check(context.result.keys, {{LEFTCTRL, Down}, {A, Down}, {A, Up}, {LEFTCTRL, Up}});
    context.Reset({J, Up});
    context.output.ReplayMapping(context.key);
    Keyboard::Check(context.result.keys, {});
}
