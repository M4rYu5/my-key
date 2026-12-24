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
	static bool IsNavigationKey(DWORD code)
	{
		return (code >= VK_PRIOR && code <= VK_DOWN) || code == VK_INSERT || code == VK_DELETE;
	}

	static bool IsExtendedOutput(KeyCode code)
	{
		if (IsNavigationKey(code))
			return true;
		switch (code)
		{
		case KP_ENTER: case KP_SLASH: case RIGHTCTRL: case RIGHTALT:
		case LEFTMETA: case RIGHTMETA: case MENU: case SYSRQ: case NUMLOCK:
		case MUTE: case VOLUMEDOWN: case VOLUMEUP:
		case CALC: case SLEEP: case NEXTSONG: case PREVIOUSSONG: case PLAYPAUSE:
		case HOMEPAGE: case REFRESH:
			return true;
		default:
			return code == VK_CANCEL;
		}
	}

	export Core::Key DecodeWindowsKey(DWORD vk_code, DWORD scan_code, DWORD flags, KeyState state)
	{
		const bool extended = (flags & LLKHF_EXTENDED) != 0;
		// The keypad uses the same VKs as Enter and the dedicated navigation cluster.
		if ((vk_code == VK_RETURN && extended) || (IsNavigationKey(vk_code) && !extended))
			vk_code |= WindowsKeyVariant;
		Core::Key key(static_cast<KeyCode>(vk_code), state);
		key.scan_code = static_cast<WORD>(scan_code);
		key.extended = extended;
		key.physical = true;
		return key;
	}

	export KEYBDINPUT EncodeWindowsKey(const Core::Key& key)
	{
		KEYBDINPUT input{};
		input.wVk = static_cast<WORD>(key.code & ~WindowsKeyVariant);
		input.dwFlags = key.IsUp() ? KEYEVENTF_KEYUP : 0;
		if (key.physical ? key.extended : IsExtendedOutput(key.code))
			input.dwFlags |= KEYEVENTF_EXTENDEDKEY;
		if (key.physical)
		{
			input.wScan = key.scan_code;
			// Pause uses an E1 prefix, which SendInput cannot express with KEYEVENTF_EXTENDEDKEY.
			if (key.scan_code != 0 && key.scan_code <= 0xff && key.code != PAUSE)
				input.dwFlags |= KEYEVENTF_SCANCODE;
		}
		return input;
	}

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

			const auto physical = DecodeWindowsKey(event.vkCode, event.scanCode, event.flags,
				down ? KeyState::Down : KeyState::Up);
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
				input.ki = EncodeWindowsKey(key);
				output_events.push_back(input);
			}
			return SendInput(static_cast<UINT>(output_events.size()), output_events.data(), sizeof(INPUT));
		}
	};
}

#endif
