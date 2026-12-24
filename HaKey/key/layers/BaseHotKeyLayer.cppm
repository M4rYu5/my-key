module;

#include <algorithm>
#include <utility>
#include <vector>

export module Layers:BaseHotKeyLayer;

import Core;
import KeyCode;

namespace HaKey::Layers
{
    namespace Core = HaKey::Core;

    export class BaseHotKeyLayer : public Core::KeyChainHandler
    {
        using HotKeyHandler = void (*)(Core::KeyContext& context, KeyCode hot_key);

    protected:
        BaseHotKeyLayer() = default;

        void RegisterHotKey(KeyCode hot_key, HotKeyHandler map)
        {
            bindings.push_back({hot_key, map});
        }

        /// Repeat and release the output with the source key.
        static void Send(KeyCode code, Core::KeyContext& context, KeyCode hot_key)
        {
            context.keyboard.AddMappedKey(context.key.code, code, context.result);
            context.keyboard.MarkHotKeyUsed(context.key.code, hot_key);
            context.SuppressKey();
        }

        /// Run the action on the initial press and, by default, each repeat.
        static void SendAction(Core::KeyboardState::RepeatAction action, Core::KeyContext& context,
                               KeyCode hot_key, bool repeat = true)
        {
            context.keyboard.SetMappedAction(context.key.code, std::move(action), context.result, repeat);
            context.keyboard.MarkHotKeyUsed(context.key.code, hot_key);
            context.SuppressKey();
        }

        static void SendTap(KeyCode code, KeyCode modifier, Core::KeyContext& context,
                            KeyCode hot_key, bool repeat = true)
        {
            SendAction([code, modifier](const Core::KeyboardState& keyboard, Core::KeyResult& result)
            {
                Core::KeyOutput{keyboard, result}.Tap(code, modifier);
            }, context, hot_key, repeat);
        }

    public:
        void OnKey(Core::KeyContext& context) final
        {
            const auto& key = context.key;
            if (IsHotKey(key.code) && (!key.IsUp() || context.WasKeyDown()))
            {
                context.SuppressKey();
                // Layers sharing a hotkey also share its single unused tap.
                if (key.IsUp() && context.keyboard.TakeUnusedHotKey(key.code))
                    context.output.Tap(key.code);
            }

            if (context.IsFirstDown())
                for (const auto& [hot_key, map] : bindings)
                    if (!key.Is(hot_key) && context.keyboard.IsKeyDown(hot_key))
                        map(context, hot_key);

            next(context);
        }

    private:
        struct Binding
        {
            KeyCode hot_key;
            HotKeyHandler map;
        };

        std::vector<Binding> bindings;

        bool IsHotKey(KeyCode code) const final
        {
            return std::ranges::find(bindings, code, &Binding::hot_key) != bindings.end();
        }
    };
}
