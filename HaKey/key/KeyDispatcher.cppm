module;

#include <memory>
#include <span>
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
		bool caps_lock_down = false;
		bool num_lock_down = false;

	public:
		template<class... Layer>
		explicit KeyDispatcher(std::unique_ptr<Layer>... layers)
		{
			(Add(std::move(layers)), ...);
			ValidateHotstrings();
			// Queue the trigger's release before string replacement appends its taps.
			Add(std::make_unique<Layers::PropagateKey>());
		}

		/// The returned events remain valid until the next Process, Reconcile or Reset.
		const std::vector<Core::Key>& Process(Core::Key key)
		{
			context.Reset(key);
			OnKey(context);
			return finish_output();
		}

		/// Return corrective events after dropped input using a snapshot of all held keys.
		const std::vector<Core::Key>& Reconcile(std::span<const KeyCode> physical)
		{
			Core::KeyChainHandler::Reset();
			context.result.Clear();
			context.output.Reconcile(physical,
				[this](KeyCode code) { return HasHotKey(code); });
			return finish_output();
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
			std::vector<KeyCode> output_keys;
			CollectOutputKeys(output_keys);
			System::LinuxKeyDispatcher dispatcher(
				[this, &dispatcher](Core::Key key) { dispatcher.Send(Process(key)); },
				[this] { Reset(); },
				[this, &dispatcher](std::span<const KeyCode> keys) { dispatcher.Send(Reconcile(keys)); },
				context.toggles, output_keys);
#elif WINDOWS
			System::WindowsKeyDispatcher dispatcher([this, &dispatcher](Core::Key key) {
				context.toggles = System::WindowsKeyDispatcher::ReadToggles();
				dispatcher.Send(Process(key));
			});
#endif
#if LINUX || WINDOWS
			dispatcher.Listen();
#endif
		}

		/// Forget held keys and layer state. A new device may not report both lock LEDs.
		void Reset() override
		{
			context.Reset();
			caps_lock_down = false;
			num_lock_down = false;
			Core::KeyChainHandler::Reset();
		}

	private:
		using Core::KeyChainHandler::Add;

		void OnKey(Core::KeyContext& context) override
		{
			if (context.WasKeyDown() && context.output.ReplayMapping(context.key))
				context.SuppressKey();

			next(context);
			context.keyboard.EndEvent(context.key);
		}

		static void update_lock(const Core::Key& event, bool& held, bool& enabled)
		{
			// Windows reports repeats as additional downs.
			if (event.IsDown() && !held)
				enabled = !enabled;
			held = !event.IsUp();
		}

		const std::vector<Core::Key>& finish_output()
		{
			// Predict from emitted keys until the platform reports its updated state.
			for (const auto& event : context.result.keys)
			{
				if (event.Is(KeyCode::CAPSLOCK))
					update_lock(event, caps_lock_down, context.toggles.caps_lock);
				else if (event.Is(KeyCode::NUMLOCK))
					update_lock(event, num_lock_down, context.toggles.num_lock);
			}
			return context.result.keys;
		}
	};
}
