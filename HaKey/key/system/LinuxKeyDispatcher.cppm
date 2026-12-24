module;

#if LINUX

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
		std::vector<input_event> output_events;
		std::function<void()> reset_state;
		std::function<void(std::span<const KeyCode>)> reconcile;
		Core::KeyToggleState& toggles;
		std::span<const KeyCode> generated_keys;

		// Each selection owns both devices, including partially completed setup.
		struct DeviceSession
		{
			LinuxKeyDispatcher& dispatcher;
			~DeviceSession() { dispatcher.close_devices(); }
		};

	public:
		LinuxKeyDispatcher(std::function<void(Core::Key)> on_key, std::function<void()> reset_state,
			std::function<void(std::span<const KeyCode>)> reconcile, Core::KeyToggleState& toggles,
			std::span<const KeyCode> generated_keys)
			: ISystemKeyDispatcher(std::move(on_key)), reset_state(std::move(reset_state)),
			  reconcile(std::move(reconcile)), toggles(toggles), generated_keys(generated_keys)
		{
			output_events.reserve(100);
		}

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
					if (!open_input_device(*device, mode))
						continue;
					std::cout << "Listening to " << device->name << " (" << device->path << ")\n"
					          << "q + Enter: change device\n" << std::flush;

					result = listen_to_device(*device);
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
			output_events.clear();
			for (const auto& key : events)
				output_events.push_back({.type = EV_KEY, .code = key.code, .value = key.state});
			output_events.push_back({.type = EV_SYN, .code = SYN_REPORT});
			write_events(output_events);
		}

	private:
		static bool device_missing(int error)
		{
			return error == ENOENT || error == ENODEV || error == ENXIO || error == EIO;
		}

		static bool input_setup_failed(const std::string& action, const InputDevice& device, int error)
		{
			if (!device_missing(error))
				ThrowDeviceError(action, device.path, error);
			std::cout << "The selected device disappeared. Please select again.\n";
			return false;
		}

		bool open_input_device(const InputDevice& device, DeviceSelectionMode& mode)
		{
			input_fd = open(device.persistent_path.c_str(), O_RDONLY | O_CLOEXEC);
			if (input_fd < 0)
				return input_setup_failed("Cannot open input device", device, errno);

			// An event number may have been reused while the menu was open.
			std::vector<char> name(device.name.size() + 2, '\0');
			if (ioctl(input_fd, EVIOCGNAME(name.size() - 1), name.data()) < 0)
				return input_setup_failed("Cannot read input device name", device, errno);
			if (device.name != name.data())
			{
				std::cout << "The selected device changed. Please select again.\n";
				return false;
			}
			return SetupLinuxInputDevice([&] {
				return setup_uinput_device(device, mode);
			}, [&] { return grab_input_device(device, mode); },
			[&] { SaveInputDevice(device.persistent_path); });
		}

		bool grab_input_device(const InputDevice& device, DeviceSelectionMode& mode)
		{
			// Let the terminal receive the release of the selection key before grabbing input.
			LinuxKeyBitmap keys;
			while (keys.ReadPressed(input_fd) && keys.Contains(KEY_ENTER))
				std::this_thread::sleep_for(std::chrono::milliseconds(10));

			if (ioctl(input_fd, EVIOCGRAB, 1) < 0)
			{
				const int error = errno;
				if (device_missing(error))
					mode = DeviceSelectionMode::Refresh;
				return input_setup_failed("Cannot grab input device", device, error);
			}
			read_lock_leds();
			return true;
		}

		bool setup_uinput_device(const InputDevice& device, DeviceSelectionMode& mode)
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
				if (device_missing(error))
					mode = DeviceSelectionMode::Refresh;
				return input_setup_failed("Cannot read supported input keys", device, error);
			}

			struct uinput_setup usetup = {};
			usetup.id.bustype = BUS_USB;
			strcpy(usetup.name, VirtualKeyboardName);
			if (ioctl(uinput_fd, UI_DEV_SETUP, &usetup) < 0 || ioctl(uinput_fd, UI_DEV_CREATE) < 0)
				ThrowDeviceError("Cannot create virtual keyboard on", "/dev/uinput", errno);
			return true;
		}

		void close_devices() noexcept
		{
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

		void read_lock_leds()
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

		ListenResult listen_to_device(const InputDevice& device)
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
				if ((keyboard_events & POLLIN) && !read_input_event(device, sync))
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

		// False means the device disappeared during the read or recovery.
		bool read_input_event(const InputDevice& device, LinuxInputSync& sync)
		{
			input_event event;
			const ssize_t bytes = read(input_fd, &event, sizeof(event));
			if (bytes < 0 && errno == EINTR)
				return true;
			if (bytes == 0 || (bytes < 0 && device_missing(errno)))
				return false;
			if (bytes != sizeof(event))
				ThrowDeviceError("Cannot read input device", device.path, bytes < 0 ? errno : EIO);

			const auto action = sync.Observe(event.type, event.code);
			if (action == LinuxInputSync::Action::Reconcile)
				return restore_input_state(device);
			if (action == LinuxInputSync::Action::Forward)
				forward_event(event);
			return true;
		}

		void forward_event(const input_event& ev)
		{
			if (ev.type == EV_LED)
			{
				if (ev.code == LED_CAPSL) toggles.caps_lock = ev.value != 0;
				if (ev.code == LED_NUML) toggles.num_lock = ev.value != 0;
			}
			else if (ev.type != EV_KEY)
				write_events({&ev, 1});
			else if (on_key)
				on_key(Core::Key(ev.code, ev.value));
		}

		bool restore_input_state(const InputDevice& device)
		{
			LinuxKeyBitmap keys;
			if (!keys.ReadPressed(input_fd))
			{
				if (device_missing(errno))
					return false;
				ThrowDeviceError("Cannot recover pressed keys from", device.path, errno);
			}

			std::vector<KeyCode> physical;
			for (unsigned code = 1; code < KEY_CNT; ++code)
				if (keys.Contains(code))
					physical.push_back(static_cast<KeyCode>(code));
			read_lock_leds();
			reconcile(physical);
			return true;
		}

		void write_events(std::span<const input_event> events)
		{
			WriteInputEvents(events, [this](auto batch) {
				return write(uinput_fd, batch.data(), batch.size_bytes());
			});
		}
	};
}

#endif
