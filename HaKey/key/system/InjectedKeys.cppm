module;

#include <algorithm>
#include <span>
#include <stdexcept>
#include <vector>

export module System:InjectedKeys;

import Core;
import KeyCode;
import KeyState;

namespace HaKey::System
{
    // Track accepted input separately from the dispatcher's intended output.
    // SendInput reports a count, so retry only the unaccepted suffix.
    export class InjectedKeys
    {
        std::vector<KeyCode> held;

        void Record(const Core::Key& event)
        {
            const auto it = std::ranges::find(held, event.code);
            if (event.IsUp())
            {
                if (it != held.end())
                    held.erase(it);
            }
            else if (it == held.end())
                held.push_back(event.code);
        }

    public:
        template<class Submit>
        void Send(std::span<const Core::Key> events, Submit submit)
        {
            held.reserve(held.size() + events.size());
            while (!events.empty())
            {
                const std::size_t accepted = submit(events);
                if (!accepted || accepted > events.size())
                    throw std::runtime_error("SendInput failed to deliver keyboard events");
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
                const Core::Key release(held[i - 1], KeyState::Up);
                if (submit(std::span{&release, 1}) == 1)
                    held.erase(held.begin() + (i - 1));
            }
            return held.empty();
        }
    };
}
