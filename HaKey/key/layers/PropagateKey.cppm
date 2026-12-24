module;

#include <vector>

export module Layers:PropagateKey;

import Core;

namespace HaKey::Layers
{
    namespace Core = HaKey::Core;

    /// @brief This Layer is used by default in KeyDispatcher, allowing keys to pass (with modifiers) even if a HotKey is currently held.
    export class PropagateKey : public Core::KeyChainHandler
    {
    public:
        void OnKey(Core::KeyContext& context) override
        {
            next(context);
            if (context.IsKeySuppressed())
            {
                if (context.IsFirstDown())
                    context.keyboard.SuppressModifier(context.key.code);
            }
            else
            {
                context.keyboard.SendPassThrough(context.key, context.IsFirstDown(), context.result);
            }
            if (context.key.IsDownOrRepeat() && !context.result.keys.empty())
                context.keyboard.ApplySuppressedModifiers(context.key.code, context.result);
        }
    };
} // namespace HaKey::Layers
