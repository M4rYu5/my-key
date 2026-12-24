module;

#include <algorithm>
#include <cstddef>
#include <memory>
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
    protected:
        class HotKeyBinding
        {
            friend class BaseHotKeyLayer;

            struct Mapping
            {
                KeyCode output = KeyCode::NONE;
                KeyCode tap_output = KeyCode::NONE;
                Core::KeyOutput::RepeatAction action;
                bool repeat = true;
                KeyCode tap_modifier = KeyCode::NONE;
            };

            const KeyCode hot_key;
            std::vector<Mapping> mappings;

            // Allocate slots only during registration. Input codes can exceed the table.
            Mapping& GetOrCreateMapping(KeyCode source)
            {
                const auto index = static_cast<std::size_t>(source);
                if (index >= mappings.size())
                    mappings.resize(index + 1);
                return mappings[index];
            }

            void HandleHotKey(Core::KeyContext& context) const
            {
                if (context.key.IsUp() && !context.WasKeyDown())
                    return;

                context.SuppressKey();
                // Layers sharing a hotkey also share its single unused tap.
                if (context.key.IsUp() && context.keyboard.TakeUnusedHotKey(hot_key))
                    context.output.Tap(hot_key);
            }

            void ApplyMapping(Core::KeyContext& context) const
            {
                const auto source = context.key.code;
                if (source >= mappings.size())
                    return;

                const auto& mapping = mappings[source];
                if (mapping.output != KeyCode::NONE)
                    context.output.SendMappedKey(source, mapping.output);
                else if (mapping.action)
                    context.output.SendMappedAction(source, mapping.action, mapping.repeat);
                else
                    return;

                context.keyboard.MarkHotKeyUsed(source, hot_key);
                context.SuppressKey();
            }

        public:
            explicit HotKeyBinding(KeyCode hot_key) : hot_key(hot_key) {}
            HotKeyBinding(const HotKeyBinding&) = delete;
            HotKeyBinding& operator=(const HotKeyBinding&) = delete;

            /// Repeat and release the output with the source key.
            void Map(KeyCode source, KeyCode output)
            {
                GetOrCreateMapping(source) = {output};
            }

            /// Run the action on the initial press and, by default, each repeat.
            void MapAction(KeyCode source, Core::KeyOutput::RepeatAction action, bool repeat = true)
            {
                GetOrCreateMapping(source) = {KeyCode::NONE, KeyCode::NONE, std::move(action), repeat};
            }

            /// Tap the key with an optional modifier on the initial press and, by default, each repeat.
            void MapTap(KeyCode source, KeyCode code, KeyCode modifier = KeyCode::NONE, bool repeat = true)
            {
                GetOrCreateMapping(source) = {KeyCode::NONE, code, [code, modifier](const Core::KeyOutput& output)
                {
                    output.Tap(code, modifier);
                }, repeat, modifier};
            }
        };

        BaseHotKeyLayer() = default;

        void AppendOutputKeys(std::vector<KeyCode>& codes) const override
        {
            for (const auto& binding : hot_keys)
                for (const auto& mapping : binding->mappings)
                {
                    if (mapping.output != KeyCode::NONE)
                        codes.push_back(mapping.output);
                    if (mapping.tap_output != KeyCode::NONE)
                        codes.push_back(mapping.tap_output);
                    if (mapping.tap_modifier != KeyCode::NONE)
                        codes.push_back(mapping.tap_modifier);
                }
        }

        /// Reuse this layer's binding. The last mapping for each source wins.
        HotKeyBinding& RegisterHotKey(KeyCode hot_key)
        {
            if (auto* existing = FindHotKey(hot_key))
                return *existing;

            return *hot_keys.emplace_back(std::make_unique<HotKeyBinding>(hot_key));
        }

    public:
        void OnKey(Core::KeyContext& context) final
        {
            for (const auto& binding : hot_keys)
            {
                if (context.key.Is(binding->hot_key))
                    binding->HandleHotKey(context);
                else if (context.IsFirstDown() && context.keyboard.IsKeyDown(binding->hot_key))
                    binding->ApplyMapping(context);
            }

            next(context);
        }

    private:
        // Keep references stable when another hotkey is registered.
        std::vector<std::unique_ptr<HotKeyBinding>> hot_keys;

        HotKeyBinding* FindHotKey(KeyCode code) const
        {
            const auto it = std::ranges::find(hot_keys, code, &HotKeyBinding::hot_key);
            return it == hot_keys.end() ? nullptr : it->get();
        }

        bool IsHotKey(KeyCode code) const final
        {
            return FindHotKey(code) != nullptr;
        }
    };
}
