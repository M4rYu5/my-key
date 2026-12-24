module;

#include <vector>

export module Core:KeyResult;

import :Key;
import KeyCode;
import KeyState;

namespace HaKey::Core
{

	/// Collect output key events in dispatch order.
	export class KeyResult
	{
	public:
		std::vector<Key> keys;

		KeyResult()
		{
			keys.reserve(100);
		}

		inline void AddKey(KeyCode code, KeyState state)
		{
			keys.emplace_back(code, state);
		}

		inline void AddPressed(KeyCode k)
		{
			AddKey(k, KeyState::Down);
		}

		inline void AddRepeated(KeyCode k)
		{
			AddKey(k, KeyState::Repeat);
		}

		inline void AddReleased(KeyCode k)
		{
			AddKey(k, KeyState::Up);
		}

		/// Append a press followed by a release of the same key.
		inline void AddFullKey(KeyCode k)
		{
			AddPressed(k);
			AddReleased(k);
		}

		inline void Clear()
		{
			keys.clear();
		}
	};
}