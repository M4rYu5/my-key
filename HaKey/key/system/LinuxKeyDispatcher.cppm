module;

#if LINUX

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <functional>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#endif

export module System:Linux;

#if LINUX

import Core;
import KeyCode;
import :System;
import :LinuxInputDevice;
import :LinuxSettings;

namespace HaKey::System
{
	bool IsMissingDevice(int error)
	{
		return error == ENOENT || error == ENODEV || error == ENXIO || error == EIO;
	}

	class LinuxKeyBitmap
	{
		static constexpr unsigned word_bits = sizeof(unsigned long) * 8;
		unsigned long bits[(KEY_CNT + word_bits - 1) / word_bits]{};

	public:
		bool Read(unsigned long request, auto query)
		{
			while (query(request, bits) < 0)
				if (errno != EINTR)
					return false;
			return true;
		}

		bool ReadPressed(int fd)
		{
			return Read(EVIOCGKEY(sizeof(bits)), [fd](auto request, auto* mask) {
				return ioctl(fd, request, mask);
			});
		}

		bool ReadSupported(auto query)
		{
			return Read(EVIOCGBIT(EV_KEY, sizeof(bits)), query);
		}

		bool Contains(unsigned code) const
		{
			return (bits[code / word_bits] & (1UL << (code % word_bits))) != 0;
		}

		void Set(unsigned code)
		{
			bits[code / word_bits] |= 1UL << (code % word_bits);
		}
	};

	export bool EnableLinuxKeyCodes(auto query, std::span<const KeyCode> generated, auto enable)
	{
		LinuxKeyBitmap supported;
		if (!supported.ReadSupported(query))
			return false;
		for (auto code : generated)
		{
			if (code >= KEY_CNT)
				throw std::invalid_argument("Generated key code is outside the Linux input range: "
					+ std::to_string(code));
			supported.Set(code);
		}
		for (unsigned code = 0; code < KEY_CNT; ++code)
			if (code < 256 || supported.Contains(code))
				enable(code);
		return true;
	}

	export bool SetupLinuxInputDevice(auto prepare, auto acquire, auto save)
	{
		if (!prepare() || !acquire())
			return false;
		save();
		return true;
	}

	// Only replace predicted toggle states for LEDs the device actually reports.
	export template<class Query>
	bool ReadLinuxLockLeds(Core::KeyToggleState& toggles, Query query)
	{
		auto read_mask = [&](unsigned long request, unsigned long& mask)
		{
			while (query(request, &mask) < 0)
				if (errno != EINTR)
					return false;
			return true;
		};
		constexpr auto caps = 1UL << LED_CAPSL;
		constexpr auto num = 1UL << LED_NUML;
		unsigned long supported = 0;
		if (!read_mask(EVIOCGBIT(EV_LED, sizeof(supported)), supported))
			return false;
		if (!(supported & (caps | num)))
			return true;

		unsigned long state = 0;
		if (!read_mask(EVIOCGLED(sizeof(state)), state))
			return false;
		if (supported & caps) toggles.caps_lock = (state & caps) != 0;
		if (supported & num) toggles.num_lock = (state & num) != 0;
		return true;
	}

	export template<class Write>
	void WriteInputEvents(std::span<const input_event> events, Write write_events)
	{
		while (!events.empty())
		{
			const ssize_t bytes = write_events(events);
			if (bytes < 0)
			{
				if (errno == EINTR)
					continue;
				throw std::system_error(errno, std::generic_category(), "Cannot write to /dev/uinput");
			}
			const auto written = static_cast<std::size_t>(bytes);
			if (!written || written > events.size_bytes() || written % sizeof(input_event))
				throw std::runtime_error("Invalid write length from /dev/uinput");
			events = events.subspan(written / sizeof(input_event));
		}
	}

	// Count transitions across Send calls. Wait only when the next key would
	// exceed the burst limit, and credit time already spent between calls.
	export class LinuxKeyOutput
	{
		static constexpr std::size_t batch_size = 24;
		static constexpr auto delay = std::chrono::microseconds{150};

		using Clock = std::chrono::steady_clock;
		Clock::time_point resume_at{};
		std::size_t sent = 0;

	public:
		void Write(std::span<const Core::Key> keys, auto write_batch, auto now, auto sleep_until)
		{
			input_event buffer[2 * batch_size];
			Write(keys, write_batch, now, sleep_until, buffer, delay);
		}

		// The benchmark supplies its own buffer and delay to exercise the same writer.
		void Write(std::span<const Core::Key> keys, auto write_batch, auto now, auto sleep_until,
			std::span<input_event> buffer, std::chrono::microseconds batch_delay)
		{
			const auto capacity = buffer.size() / 2;
			if (!capacity)
				throw std::invalid_argument("Output buffer needs room for a key and synchronization event");
			while (!keys.empty())
			{
				if (sent && now() >= resume_at)
					sent = 0;
				if (sent >= capacity)
				{
					sleep_until(resume_at);
					sent = 0;
				}

				const auto count = std::min(keys.size(), capacity - sent);
				std::size_t size = 0;
				for (const auto& key : keys.first(count))
				{
					buffer[size++] = {.type = EV_KEY, .code = key.code, .value = key.state};
					buffer[size++] = {.type = EV_SYN, .code = SYN_REPORT};
				}
				write_batch(std::span<const input_event>{buffer.first(size)});
				sent += count;
				resume_at = now() + batch_delay;
				keys = keys.subspan(count);
			}
		}
	};

	// After queue overflow evdev data is unreliable through the next SYN_REPORT.
	export class LinuxInputSync
	{
		bool dropped = false;

	public:
		enum class Action { Forward, Ignore, Reconcile };

		Action Observe(unsigned type, unsigned code)
		{
			if (type == EV_SYN && code == SYN_DROPPED)
				dropped = true;
			if (!dropped)
				return Action::Forward;
			if (type != EV_SYN || code != SYN_REPORT)
				return Action::Ignore;
			dropped = false;
			return Action::Reconcile;
		}
	};

	// Read once per poll so continuous keyboard input does not starve the terminal.
	// False means the device disappeared during the read or recovery.
	export bool ReadLinuxInputBatch(LinuxInputSync& sync, const std::string& path,
		auto read_events, auto forward, auto reconcile)
	{
		input_event buffer[16];
		const std::span<input_event> events{buffer};
		const ssize_t bytes = read_events(events);
		if (bytes < 0)
		{
			const int error = errno;
			if (error == EINTR)
				return true;
			if (IsMissingDevice(error))
				return false;
			ThrowDeviceError("Cannot read input device", path, error);
		}
		if (bytes == 0)
			return false;
		const auto size = static_cast<std::size_t>(bytes);
		if (size > events.size_bytes() || size % sizeof(input_event))
			ThrowDeviceError("Cannot read input device", path, EIO);

		for (const auto& event : events.first(size / sizeof(input_event)))
		{
			const auto action = sync.Observe(event.type, event.code);
			// The snapshot includes changes from events already copied into this batch.
			// Discard the remainder so those events cannot be replayed after recovery.
			if (action == LinuxInputSync::Action::Reconcile)
				return reconcile();
			if (action == LinuxInputSync::Action::Forward)
				forward(event);
		}
		return true;
	}

	export class LinuxKeyDispatcher : public ISystemKeyDispatcher
	{
	private:
		enum class ListenResult
		{
			ChangeDevice,
			Disconnected
		};

		int input_fd = -1;
		int uinput_fd = -1;
		std::function<void()> reset_state;
		std::function<void(std::span<const KeyCode>)> reconcile;
		Core::KeyToggleState& toggles;
		std::span<const KeyCode> generated_keys;
		LinuxKeyOutput output;

		// Each selection owns both devices, including partially completed setup.
		struct DeviceSession
		{
			LinuxKeyDispatcher& dispatcher;
			~DeviceSession() { dispatcher.CloseDevices(); }
		};

	public:
		LinuxKeyDispatcher(std::function<void(Core::Key)> on_key, std::function<void()> reset_state,
			std::function<void(std::span<const KeyCode>)> reconcile, Core::KeyToggleState& toggles,
			std::span<const KeyCode> generated_keys)
			: ISystemKeyDispatcher(std::move(on_key)), reset_state(std::move(reset_state)),
			  reconcile(std::move(reconcile)), toggles(toggles), generated_keys(generated_keys)
		{}

		void Listen() override
		{
			ClearTerminal();
			auto mode = DeviceSelectionMode::Automatic;
			while (const auto device = SelectInputDevice(mode))
			{
				ClearTerminal();
				ListenResult result;
				{
					DeviceSession session{*this};
					if (!OpenInputDevice(*device, mode))
						continue;
					std::cout << "Listening to " << device->name << " (" << device->path << ")\n"
					          << "q + Enter: change device\n" << std::flush;

					result = ListenToDevice(*device);
				}
				reset_state();
				ClearTerminal();
				if (result == ListenResult::Disconnected)
					std::cout << "Device \"" << device->name << "\" was disconnected.\n";
				mode = result == ListenResult::ChangeDevice ? DeviceSelectionMode::Manual : DeviceSelectionMode::Refresh;
			}
		}

		void Send(std::span<const Core::Key> events) override
		{
			output.Write(events, [this](auto batch) { WriteEvents(batch); },
				std::chrono::steady_clock::now, [](auto deadline) { std::this_thread::sleep_until(deadline); });
		}

	private:
		static bool InputSetupFailed(const std::string& action, const InputDevice& device, int error)
		{
			if (!IsMissingDevice(error))
				ThrowDeviceError(action, device.path, error);
			std::cout << "The selected device disappeared. Please select again.\n";
			return false;
		}

		bool OpenInputDevice(const InputDevice& device, DeviceSelectionMode& mode)
		{
			input_fd = open(device.persistent_path.c_str(), O_RDONLY | O_CLOEXEC);
			if (input_fd < 0)
				return InputSetupFailed("Cannot open input device", device, errno);

			// An event number may have been reused while the menu was open.
			std::vector<char> name(device.name.size() + 2, '\0');
			if (ioctl(input_fd, EVIOCGNAME(name.size() - 1), name.data()) < 0)
				return InputSetupFailed("Cannot read input device name", device, errno);
			if (device.name != name.data())
			{
				std::cout << "The selected device changed. Please select again.\n";
				return false;
			}
			return SetupLinuxInputDevice([&] {
				return SetupUinputDevice(device, mode);
			}, [&] { return GrabInputDevice(device, mode); },
			[&] { SaveInputDevice(device.persistent_path); });
		}

		bool GrabInputDevice(const InputDevice& device, DeviceSelectionMode& mode)
		{
			// Let the terminal receive the release of the selection key before grabbing input.
			LinuxKeyBitmap keys;
			while (keys.ReadPressed(input_fd) && keys.Contains(KEY_ENTER))
				std::this_thread::sleep_for(std::chrono::milliseconds(10));

			if (ioctl(input_fd, EVIOCGRAB, 1) < 0)
			{
				const int error = errno;
				if (IsMissingDevice(error))
					mode = DeviceSelectionMode::Refresh;
				return InputSetupFailed("Cannot grab input device", device, error);
			}
			ReadLockLeds();
			return true;
		}

		bool SetupUinputDevice(const InputDevice& device, DeviceSelectionMode& mode)
		{
			uinput_fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
			if (uinput_fd < 0)
				ThrowDeviceError("Cannot open virtual keyboard device", "/dev/uinput", errno);

			if (ioctl(uinput_fd, UI_SET_EVBIT, EV_KEY) < 0)
				ThrowDeviceError("Cannot enable keyboard events on", "/dev/uinput", errno);
			const bool enabled = EnableLinuxKeyCodes([this](unsigned long request, auto* mask) {
				return ioctl(input_fd, request, mask);
			}, generated_keys, [this](unsigned code) {
				if (ioctl(uinput_fd, UI_SET_KEYBIT, code) < 0)
					ThrowDeviceError("Cannot enable key on", "/dev/uinput", errno);
			});
			if (!enabled)
			{
				const int error = errno;
				if (IsMissingDevice(error))
					mode = DeviceSelectionMode::Refresh;
				return InputSetupFailed("Cannot read supported input keys", device, error);
			}

			struct uinput_setup usetup = {};
			usetup.id.bustype = BUS_USB;
			strcpy(usetup.name, VirtualKeyboardName);
			if (ioctl(uinput_fd, UI_DEV_SETUP, &usetup) < 0 || ioctl(uinput_fd, UI_DEV_CREATE) < 0)
				ThrowDeviceError("Cannot create virtual keyboard on", "/dev/uinput", errno);
			return true;
		}

		void CloseDevices() noexcept
		{
			output = {};
			if (input_fd >= 0)
			{
				ioctl(input_fd, EVIOCGRAB, 0);
				close(input_fd);
				input_fd = -1;
			}
			if (uinput_fd >= 0)
			{
				ioctl(uinput_fd, UI_DEV_DESTROY);
				close(uinput_fd);
				uinput_fd = -1;
			}
		}

		void ReadLockLeds()
		{
			const bool ok = ReadLinuxLockLeds(toggles, [this](unsigned long request, unsigned long* mask) {
				return ioctl(input_fd, request, mask);
			});
			if (!ok)
			{
				const int error = errno;
				std::cerr << "Cannot read keyboard LEDs, keeping local toggle state: "
				          << std::strerror(error) << '\n';
			}
		}

		ListenResult ListenToDevice(const InputDevice& device)
		{
			TerminalInput terminal;
			LinuxInputSync sync;
			while (true)
			{
				pollfd descriptors[] = {{input_fd, POLLIN, 0}, {terminal.Descriptor(), POLLIN, 0}};
				if (poll(descriptors, 2, -1) < 0)
				{
					if (errno == EINTR)
						continue;
					ThrowDeviceError("Cannot wait for input from", device.path, errno);
				}
				const auto keyboard_events = descriptors[0].revents;
				if (keyboard_events & (POLLHUP | POLLERR))
					return ListenResult::Disconnected;
				if (keyboard_events & POLLNVAL)
					ThrowDeviceError("Invalid input descriptor for", device.path, EBADF);
				if ((keyboard_events & POLLIN) && !ReadInputBatch(device, sync))
					return ListenResult::Disconnected;

				const auto terminal_events = descriptors[1].revents;
				if (terminal_events & POLLNVAL)
					throw std::runtime_error("Cannot read terminal input: invalid stdin.");
				if (terminal_events & (POLLIN | POLLHUP | POLLERR))
				{
					const auto command = terminal.ReadLine();
					if (command && (*command == "q" || *command == "Q"))
						return ListenResult::ChangeDevice;
				}
			}
		}

		bool ReadInputBatch(const InputDevice& device, LinuxInputSync& sync)
		{
			return ReadLinuxInputBatch(sync, device.path, [this](auto events) {
				return read(input_fd, events.data(), events.size_bytes());
			}, [this](const input_event& event) {
				ForwardEvent(event);
			}, [this, &device] {
				return RestoreInputState(device);
			});
		}

		void ForwardEvent(const input_event& ev)
		{
			if (ev.type == EV_LED)
			{
				if (ev.code == LED_CAPSL) toggles.caps_lock = ev.value != 0;
				if (ev.code == LED_NUML) toggles.num_lock = ev.value != 0;
			}
			else if (ev.type != EV_KEY)
				WriteEvents({&ev, 1});
			else if (on_key)
				on_key(Core::Key(ev.code, ev.value));
		}

		bool RestoreInputState(const InputDevice& device)
		{
			LinuxKeyBitmap keys;
			if (!keys.ReadPressed(input_fd))
			{
				if (IsMissingDevice(errno))
					return false;
				ThrowDeviceError("Cannot recover pressed keys from", device.path, errno);
			}

			std::vector<KeyCode> physical;
			for (unsigned code = 1; code < KEY_CNT; ++code)
				if (keys.Contains(code))
					physical.push_back(static_cast<KeyCode>(code));
			ReadLockLeds();
			reconcile(physical);
			return true;
		}

		void WriteEvents(std::span<const input_event> events)
		{
			WriteInputEvents(events, [this](auto batch) {
				return write(uinput_fd, batch.data(), batch.size_bytes());
			});
		}
	};
}

#endif
