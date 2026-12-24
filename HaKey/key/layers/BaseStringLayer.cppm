module;

#include <algorithm>
#include <array>
#include <climits>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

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
        unsigned buffer_generation = 0;
        std::array<bool, UCHAR_MAX + 1> starts{};
        std::array<bool, UCHAR_MAX + 1> ends{};
        std::size_t max_buffer_size = 0;

        const Replacements replacements;

        static void CheckPair(const std::string& first, const std::string& second)
        {
            if (first.find(second) != std::string::npos || second.find(first) != std::string::npos)
                RejectCollision(first, second);
        }

        void CheckAndAppendTriggers(std::vector<const std::string*>& triggers) const final
        {
            // The constructor already checked pairs within this layer.
            for (const auto& [trigger, replacement] : replacements)
                for (const auto* other : triggers)
                    CheckPair(trigger, *other);
            for (const auto& [trigger, replacement] : replacements)
                triggers.push_back(&trigger);
        }

        [[noreturn]] static void RejectCollision(const std::string& first, const std::string& second)
        {
            throw std::invalid_argument("Conflicting hotstring triggers: '" + first + "' and '" + second + "'");
        }

        static Replacements MakeReplacements(std::initializer_list<Replacements::value_type> entries)
        {
            Replacements result;
            for (const auto& entry : entries)
                if (!result.insert(entry).second)
                    RejectCollision(entry.first, entry.first);
            return result;
        }

    protected:
        BaseStringLayer(std::initializer_list<Replacements::value_type> entries)
            : BaseStringLayer(MakeReplacements(entries)) {}

        explicit BaseStringLayer(Replacements entries) : replacements(std::move(entries))
        {
            for (const auto& [trigger, replacement] : replacements)
            {
                for (const auto& [other, action] : replacements)
                    if (trigger.size() < other.size())
                        CheckPair(trigger, other);
                if (!trigger.empty())
                {
                    starts[static_cast<unsigned char>(trigger.front())] = true;
                    ends[static_cast<unsigned char>(trigger.back())] = true;
                }
                max_buffer_size = std::max(max_buffer_size, trigger.size());
            }
        }

        void ProcessKey(Core::KeyContext& context)
        {
            // Another layer may have erased part of this layer's trigger.
            if (buffer_generation != context.hotstring_generation)
            {
                ClearMatch();
                buffer_generation = context.hotstring_generation;
            }

            if (context.key.IsDownOrRepeat())
                HandleKeyPress(context);
            else if (context.key.IsUp())
                HandleKeyRelease(context);
        }

    private:
        void ClearMatch()
        {
            pending_replacement.reset();
            key_buffer.clear();
        }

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

            if (UpdateKeyBuffer(c) && ends[static_cast<unsigned char>(c)])
                pending_replacement = FindReplacement(context.key.code);
        }

        void HandleKeyRelease(Core::KeyContext& context)
        {
            if (!pending_replacement || pending_replacement->source != context.key.code)
                return;

            const auto& [trigger, replacement] = *pending_replacement->match;
            PerformReplacement(context, trigger.size(), replacement());
            ClearMatch();
            buffer_generation = ++context.hotstring_generation;
        }

        /// Return true if the character was appended to a possible trigger.
        bool UpdateKeyBuffer(char c)
        {
            // Keep the suffix that could still start a trigger.
            if (!key_buffer.empty() && key_buffer.size() == max_buffer_size)
            {
                auto suffix = std::find_if(key_buffer.begin() + 1, key_buffer.end(),
                    [this](unsigned char ch) { return starts[ch]; });
                key_buffer.erase(key_buffer.begin(), suffix);
            }
            if (key_buffer.empty() && !starts[static_cast<unsigned char>(c)])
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
        }

    public:
        void Reset() override
        {
            ClearMatch();
            Core::KeyChainHandler::Reset();
        }
    };
} // namespace HaKey::Layers
