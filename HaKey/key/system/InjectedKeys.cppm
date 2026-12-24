module;

#include <algorithm>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <vector>

export module System:InjectedKeys;

import Core;
import KeyCode;
import KeyState;

namespace HaKey::System
{
    export class InjectionError : public std::runtime_error
    {
    public:
        const std::size_t accepted;

        explicit InjectionError(std::size_t count)
            : std::runtime_error("SendInput failed to deliver keyboard events"), accepted(count) {}

        // Forwarding the physical key after partial delivery could duplicate input.
        bool ShouldPassThrough() const noexcept { return accepted == 0; }
    };

    // Track accepted input separately from the dispatcher's intended output.
    // SendInput reports a count, so retry only the unaccepted suffix.
    export class InjectedKeys
    {
        std::vector<Core::Key> held;

        void Record(const Core::Key& event)
        {
            const auto it = std::ranges::find(held, event.code, &Core::Key::code);
            if (event.IsUp())
            {
                if (it != held.end())
                    held.erase(it);
            }
            else if (it == held.end())
                held.push_back(event);
        }

    public:
        auto ForwardPhysical(const Core::Key& key, auto next_hook)
        {
            const auto result = next_hook();
            // A forwarded press takes over the key, and a forwarded release ends it.
            // If a downstream hook blocks either event, cleanup still owes the release.
            if (result == 0)
                std::erase_if(held, [&](const Core::Key& event) { return event.code == key.code; });
            return result;
        }

        template<class Submit>
        void Send(std::span<const Core::Key> events, Submit submit)
        {
            const auto total = events.size();
            held.reserve(held.size() + total);
            while (!events.empty())
            {
                const std::size_t accepted = submit(events);
                if (!accepted)
                    throw InjectionError(total - events.size());
                if (accepted > events.size())
                    throw std::runtime_error("SendInput reported more events than submitted");
                for (const auto& event : events.first(accepted))
                    Record(event);
                events = events.subspan(accepted);
            }
        }

        // Try every held key even if an earlier release was rejected.
        template<class Submit>
        bool ReleaseAll(Submit submit)
        {
            for (auto i = held.size(); i > 0; --i)
            {
                auto release = held[i - 1];
                release.state = KeyState::Up;
                if (submit(std::span{&release, 1}) == 1)
                    held.erase(held.begin() + (i - 1));
            }
            return held.empty();
        }
    };
}
