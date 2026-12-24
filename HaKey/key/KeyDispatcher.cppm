module;

#include <memory>
#include <utility>
#include <vector>

export module KeyDispatcher;

import Core;
import KeyCode;
import System;
import Layers;

namespace HaKey
{
	export class KeyDispatcher : public Core::KeyChainHandler
	{
		Core::KeyContext context;

	public:
		template<class... Layer>
		explicit KeyDispatcher(std::unique_ptr<Layer>... layers)
		{
			(Add(std::move(layers)), ...);
			Add(std::make_unique<Layers::PropagateKey>());
		}

		/// The returned events remain valid until the next Process or Reset.
		const std::vector<Core::Key>& Process(Core::Key key)
		{
			context.Reset(key);
			OnKey(context);
			return context.result.keys;
		}

		/// Run the blocking keyboard event loop and send processed keys to the system.
		void Listen()
		{
			struct ResetOnExit
			{
				KeyDispatcher& owner;
				~ResetOnExit() { owner.Reset(); }
			} session{*this};

#if LINUX
			System::LinuxKeyDispatcher dispatcher(
				[this, &dispatcher](Core::Key key) { dispatcher.Send(Process(key)); },
				[this] { Reset(); });
#elif WINDOWS
			System::WindowsKeyDispatcher dispatcher([this, &dispatcher](Core::Key key) {
				dispatcher.Send(Process(key));
			});
#endif
#if LINUX || WINDOWS
			dispatcher.Listen();
#endif
		}

		/// Forget held keys and layer state.
		void Reset() override
		{
			context.Reset();
			Core::KeyChainHandler::Reset();
		}

	private:
		using Core::KeyChainHandler::Add;

		void OnKey(Core::KeyContext& context) override
		{
			if (context.WasKeyDown() && context.keyboard.ReplayMapping(context.key, context.result))
				context.SuppressKey();

			next(context);
			context.keyboard.EndEvent(context.key);
		}
	};
}
