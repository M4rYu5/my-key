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
                context.output.SendPassThrough(context.key, context.IsFirstDown());
            }
            if (context.key.IsDownOrRepeat() && !context.result.keys.empty())
                context.output.ApplySuppressedModifiers(context.key.code);
        }
    };
} // namespace HaKey::Layers
