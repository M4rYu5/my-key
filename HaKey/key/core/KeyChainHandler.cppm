module;

#include <memory>
#include <string>
#include <vector>

export module Core:KeyChainHandler;

import KeyCode;
import :Key;
import :KeyResult;
import :KeyContext;

namespace HaKey::Core {

	export class KeyChainHandler {
	private:
		std::unique_ptr<KeyChainHandler> _next = nullptr;
	protected:
		/// Return whether this layer treats the key as a hotkey.
		virtual bool IsHotKey(KeyCode) const { return false; }

		/// Declare generated keys that the output device needs to advertise.
		virtual void AppendOutputKeys(std::vector<KeyCode>&) const {}

		virtual void CheckAndAppendTriggers(std::vector<const std::string*>&) const {}

		void ValidateHotstrings() const {
			std::vector<const std::string*> triggers;
			for (auto* layer = _next.get(); layer; layer = layer->_next.get())
				layer->CheckAndAppendTriggers(triggers);
		}

		/// Query the layers during recovery without replaying missed key presses.
		bool HasHotKey(KeyCode code) const {
			return IsHotKey(code) || (_next && _next->HasHotKey(code));
		}

		void next(KeyContext& context){
			if (_next){
				_next->OnKey(context);
			}
		}
	public:
		/// Handle the key event. You have to call next(context), for key propagation.
		virtual void OnKey(KeyContext& context) = 0;

		void CollectOutputKeys(std::vector<KeyCode>& codes) const {
			AppendOutputKeys(codes);
			if (_next)
				_next->CollectOutputKeys(codes);
		}

		/// Add a new handler
		void Add(std::unique_ptr<KeyChainHandler> k) {
			if (_next) {
				_next->Add(std::move(k));
			}
			else {
				_next = std::move(k);
			}
		}

		/// Reset downstream handlers. Overrides should call this after clearing local state.
		virtual void Reset()
		{
			if (_next)
				_next->Reset();
		}

		virtual ~KeyChainHandler() = default;
	};
}
