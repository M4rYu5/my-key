module;

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

export module Layers:BaseStringLayer;

import Core;
import KeyCode;
import KeyUtils;

namespace HaKey::Layers
{
    namespace Core = HaKey::Core;
    namespace Utils = HaKey::Utils;

    export class BaseStringLayer : public Core::KeyChainHandler
    {
    private:
        using Replacements = std::unordered_map<std::string, std::function<std::string()>>;

        struct PendingReplacement
        {
            KeyCode source;
            const Replacements::value_type* match;
        };

        std::optional<PendingReplacement> pending_replacement;
        std::string key_buffer;
        std::string trigger_starts;
        std::size_t max_buffer_size = 0;

        const Replacements replacements;

    protected:
        explicit BaseStringLayer(Replacements entries) : replacements(std::move(entries))
        {
            for (const auto& [trigger, replacement] : replacements)
            {
                if (!trigger.empty())
                    trigger_starts += trigger.front();
                max_buffer_size = std::max(max_buffer_size, trigger.size());
            }
        }

        void ProcessKey(Core::KeyContext& context)
        {
            if (context.key.IsDownOrRepeat())
                HandleKeyPress(context);
            else if (context.key.IsUp())
                HandleKeyRelease(context);
        }

    private:
        void HandleKeyPress(const Core::KeyContext& context)
        {
            // Backspaces are safe only while the trigger is still the last text typed.
            pending_replacement.reset();
            // Windows delivers repeats as another down for the held key.
            if (context.IsKeySuppressed() || !context.IsFirstDown() || context.keyboard.HasActiveModifier())
            {
                key_buffer.clear();
                return;
            }

            char c = Utils::KeyCodeToChar(context.key.code, context.toggles.num_lock);
            if (!c)
            {
                key_buffer.clear();
                return;
            }

            if (context.toggles.caps_lock && c >= 'a' && c <= 'z')
                c = c - 'a' + 'A';

            if (UpdateKeyBuffer(c))
                pending_replacement = FindReplacement(context.key.code);
        }

        void HandleKeyRelease(Core::KeyContext& context)
        {
            if (!pending_replacement || pending_replacement->source != context.key.code)
                return;

            const auto& [trigger, replacement] = *pending_replacement->match;
            PerformReplacement(context, trigger.size(), replacement());
            pending_replacement.reset();
        }

        /// Return true if the character was appended to a possible trigger.
        bool UpdateKeyBuffer(char c)
        {
            // Keep the suffix that could still start a trigger.
            if (key_buffer.size() == max_buffer_size)
                key_buffer.erase(0, key_buffer.find_first_of(trigger_starts, 1));
            if (key_buffer.empty() && trigger_starts.find(c) == std::string::npos)
                return false;

            key_buffer.push_back(c);
            return true;
        }

        std::optional<PendingReplacement> FindReplacement(KeyCode source) const
        {
            for (const auto& entry : replacements)
            {
                if (key_buffer.ends_with(entry.first))
                    return PendingReplacement{source, &entry};
            }
            return std::nullopt;
        }

        void PerformReplacement(Core::KeyContext& context, std::size_t trigger_length, const std::string& text)
        {
            for (std::size_t i = 0; i < trigger_length; ++i)
                context.output.Type(KeyCode::BACKSPACE);

            for (char c : text)
                Utils::SendChar(c, context);

            key_buffer.clear();
        }

    public:
        void Reset() override
        {
            pending_replacement.reset();
            key_buffer.clear();
            Core::KeyChainHandler::Reset();
        }
    };
} // namespace HaKey::Layers
