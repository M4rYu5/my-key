module;
#if WINDOWS

#include <exception>
#include <functional>
#include <iostream>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include <windows.h>
#endif

export module System:Windows;

#if WINDOWS
import :System;
import :InjectedKeys;
import KeyCode;
import KeyState;
import Core;

namespace HaKey::System
{
	class KeyboardHook
	{
		// Windows invokes a low-level keyboard hook on the thread that installed it.
		inline static thread_local KeyboardHook* active = nullptr;
		const std::function<void(Core::Key)>& on_key;
		InjectedKeys& injected_keys;
		HHOOK handle;
		std::exception_ptr failure;

		void StopOnFailure() noexcept
		{
			// Return through the native callback before reporting the failure.
			failure = std::current_exception();
			PostQuitMessage(1);
		}

		static LRESULT CALLBACK KeyboardProc(int code, WPARAM message, LPARAM data)
		{
			const auto next_hook = [=] { return CallNextHookEx(nullptr, code, message, data); };
			if (code != HC_ACTION || !active)
				return next_hook();

			const auto& event = *reinterpret_cast<const KBDLLHOOKSTRUCT*>(data);
			const bool down = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
			const bool up = message == WM_KEYUP || message == WM_SYSKEYUP;
			// Pass injected events through so SendInput cannot trigger another mapping.
			if ((event.flags & LLKHF_INJECTED) || (!down && !up))
				return next_hook();

			const Core::Key physical(static_cast<KeyCode>(event.vkCode), down ? KeyState::Down : KeyState::Up);
			if (active->failure)
				return active->injected_keys.ForwardPhysical(physical, next_hook);

			try
			{
				active->on_key(physical);
			}
			catch (const InjectionError& error)
			{
				active->StopOnFailure();
				if (error.ShouldPassThrough())
					return active->injected_keys.ForwardPhysical(physical, next_hook);
			}
			catch (...)
			{
				active->StopOnFailure();
			}
			return 1;
		}

	public:
		KeyboardHook(const std::function<void(Core::Key)>& callback, InjectedKeys& keys)
			: on_key(callback), injected_keys(keys)
		{
			if (active)
				throw std::logic_error("A keyboard hook is already active on this thread");
			handle = SetWindowsHookEx(WH_KEYBOARD_LL, KeyboardProc, nullptr, 0);
			if (!handle)
				throw std::runtime_error("Cannot install keyboard hook");
			active = this;
		}

		KeyboardHook(const KeyboardHook&) = delete;
		KeyboardHook& operator=(const KeyboardHook&) = delete;

		~KeyboardHook()
		{
			active = nullptr;
			UnhookWindowsHookEx(handle);
		}

		void Run()
		{
			MSG message;
			int status;
			while ((status = GetMessage(&message, nullptr, 0, 0)) > 0)
			{
				TranslateMessage(&message);
				DispatchMessage(&message);
			}
			if (failure)
				std::rethrow_exception(failure);
			if (status < 0)
				throw std::runtime_error("Cannot read keyboard messages");
		}
	};

	export class WindowsKeyDispatcher : public ISystemKeyDispatcher
	{
		std::vector<INPUT> output_events;
		InjectedKeys injected_keys;

	public:
		WindowsKeyDispatcher(std::function<void(Core::Key)> on_key) : ISystemKeyDispatcher(std::move(on_key))
		{
			output_events.reserve(100);
		}

		static Core::KeyToggleState ReadToggles()
		{
			return { (GetKeyState(VK_CAPITAL) & 1) != 0, (GetKeyState(VK_NUMLOCK) & 1) != 0 };
		}

		void Listen() override
		{
			constexpr auto release_error = "SendInput could not release all injected keys";
			try
			{
				KeyboardHook hook(on_key, injected_keys);
				hook.Run();
			}
			catch (...)
			{
				// Preserve the original failure if cleanup also fails.
				if (!release_injected_keys())
					std::cerr << release_error << '\n';
				throw;
			}
			if (!release_injected_keys())
				throw std::runtime_error(release_error);
		}

		void Send(std::span<const Core::Key> events) override
		{
			injected_keys.Send(events, [this](auto keys) { return submit(keys); });
		}

	private:
		bool release_injected_keys()
		{
			const auto send = [this](auto keys) { return submit(keys); };
			// ReleaseAll retains rejected releases for one retry.
			return injected_keys.ReleaseAll(send) || injected_keys.ReleaseAll(send);
		}

		UINT submit(std::span<const Core::Key> events)
		{
			output_events.clear();
			for (const auto& key : events)
			{
				INPUT input{};
				input.type = INPUT_KEYBOARD;
				input.ki.wVk = static_cast<WORD>(key.code);
				input.ki.dwFlags = key.IsUp() ? KEYEVENTF_KEYUP : 0;
				output_events.push_back(input);
			}
			return SendInput(static_cast<UINT>(output_events.size()), output_events.data(), sizeof(INPUT));
		}
	};
}

#endif
