#include "input/windows_gamepad_backend.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <xinput.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <format>
#include <string_view>
#include <utility>

#include "core/log.h"
#include "input/gameinput_backend.h"

namespace sshd {
namespace {

using Microsoft::WRL::ComPtr;
using Clock = std::chrono::steady_clock;
constexpr auto kDevicePollInterval = std::chrono::milliseconds(500);
constexpr LONG kAxisMin = -32768;
constexpr LONG kAxisMax = 32767;

enum class Source { GameInput, XInput, DirectInput };

struct Device {
    GamepadDeviceInfo info;
    Source source;
    std::uint64_t source_id;
};

struct DirectInputPad {
    GamepadDeviceInfo info;
    GUID instance;
    ComPtr<IDirectInputDevice8W> device;
    bool has_x = false;
    bool has_y = false;
    bool has_z_rz = false;
    bool has_rx_ry = false;
    bool has_pov = false;
};

std::string utf8(std::wstring_view text) {
    if (text.empty()) return {};
    const int size =
            WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (!size) return {};
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
    return result;
}

std::string devicePath(std::string path) {
    std::ranges::transform(path, path.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (path.starts_with(R"(\\?\)")) path.erase(0, 4);
    if (const auto suffix = path.find("#{"); suffix != std::string::npos) path.resize(suffix);
    std::ranges::replace(path, '#', '\\');
    return path;
}

bool isXusbPath(std::string_view path) { return path.find("&ig_") != std::string_view::npos; }

bool sameDevice(const GamepadDeviceInfo& gameinput, const GamepadDeviceInfo& directinput) {
    const std::string gameinput_path = devicePath(gameinput.pnp_path);
    const std::string directinput_path = devicePath(directinput.pnp_path);
    if (gameinput_path.starts_with(R"(hid\)") && directinput_path.starts_with(R"(hid\)")) {
        return gameinput_path == directinput_path;
    }
    return gameinput.vendor_id != 0 && gameinput.vendor_id == directinput.vendor_id &&
           gameinput.product_id == directinput.product_id;
}

float normalizedAxis(LONG value) {
    const LONG axis = std::clamp(value, kAxisMin, kAxisMax);
    return static_cast<float>(axis) / static_cast<float>(axis < 0 ? -kAxisMin : kAxisMax);
}

GamepadReading mapXinput(const XINPUT_GAMEPAD& pad) {
    constexpr std::pair<WORD, GamepadButton> buttons[] = {
            {XINPUT_GAMEPAD_A, GamepadButton::A},
            {XINPUT_GAMEPAD_B, GamepadButton::B},
            {XINPUT_GAMEPAD_X, GamepadButton::X},
            {XINPUT_GAMEPAD_Y, GamepadButton::Y},
            {XINPUT_GAMEPAD_START, GamepadButton::Menu},
            {XINPUT_GAMEPAD_BACK, GamepadButton::View},
            {XINPUT_GAMEPAD_DPAD_UP, GamepadButton::DPadUp},
            {XINPUT_GAMEPAD_DPAD_DOWN, GamepadButton::DPadDown},
            {XINPUT_GAMEPAD_DPAD_LEFT, GamepadButton::DPadLeft},
            {XINPUT_GAMEPAD_DPAD_RIGHT, GamepadButton::DPadRight},
            {XINPUT_GAMEPAD_LEFT_SHOULDER, GamepadButton::LeftShoulder},
            {XINPUT_GAMEPAD_RIGHT_SHOULDER, GamepadButton::RightShoulder},
            {XINPUT_GAMEPAD_LEFT_THUMB, GamepadButton::LeftThumbstick},
            {XINPUT_GAMEPAD_RIGHT_THUMB, GamepadButton::RightThumbstick},
    };
    GamepadReading result;
    for (const auto& [flag, button] : buttons) {
        if (pad.wButtons & flag) result.buttons |= gamepadButtonBit(button);
    }
    result.left_trigger = static_cast<float>(pad.bLeftTrigger) / 255.0f;
    result.right_trigger = static_cast<float>(pad.bRightTrigger) / 255.0f;
    result.left_x = normalizedAxis(pad.sThumbLX);
    result.left_y = normalizedAxis(pad.sThumbLY);
    result.right_x = normalizedAxis(pad.sThumbRX);
    result.right_y = normalizedAxis(pad.sThumbRY);
    return result;
}

GamepadReading mapDirectInput(const DIJOYSTATE2& state, const DirectInputPad& pad) {
    // Standard numbered layout on the Logitech Dual Action and similar legacy gamepads.
    constexpr std::pair<unsigned, GamepadButton> buttons[] = {
            {0, GamepadButton::X},
            {1, GamepadButton::A},
            {2, GamepadButton::B},
            {3, GamepadButton::Y},
            {4, GamepadButton::LeftShoulder},
            {5, GamepadButton::RightShoulder},
            {8, GamepadButton::View},
            {9, GamepadButton::Menu},
            {10, GamepadButton::LeftThumbstick},
            {11, GamepadButton::RightThumbstick},
    };
    constexpr auto up = gamepadButtonBit(GamepadButton::DPadUp);
    constexpr auto down = gamepadButtonBit(GamepadButton::DPadDown);
    constexpr auto left = gamepadButtonBit(GamepadButton::DPadLeft);
    constexpr auto right = gamepadButtonBit(GamepadButton::DPadRight);
    constexpr GamepadButtons pov_directions[] = {up,   up | right,  right, down | right,
                                                 down, down | left, left,  up | left};

    GamepadReading result;
    for (const auto& [index, button] : buttons) {
        if (state.rgbButtons[index] & 0x80) result.buttons |= gamepadButtonBit(button);
    }
    if (pad.has_pov && state.rgdwPOV[0] < 36000) {
        result.buttons |= pov_directions[((state.rgdwPOV[0] + 2250) / 4500) % 8];
    }
    result.left_trigger = (state.rgbButtons[6] & 0x80) ? 1.0f : 0.0f;
    result.right_trigger = (state.rgbButtons[7] & 0x80) ? 1.0f : 0.0f;
    if (pad.has_x) result.left_x = normalizedAxis(state.lX);
    if (pad.has_y) result.left_y = -normalizedAxis(state.lY);
    if (pad.has_rx_ry) {
        result.right_x = normalizedAxis(state.lRx);
        result.right_y = -normalizedAxis(state.lRy);
    } else if (pad.has_z_rz) {
        result.right_x = normalizedAxis(state.lZ);
        result.right_y = -normalizedAxis(state.lRz);
    }
    return result;
}

bool configureAxis(IDirectInputDevice8W& device, DWORD offset) {
    DIDEVICEOBJECTINSTANCEW axis{};
    axis.dwSize = sizeof(axis);
    if (FAILED(device.GetObjectInfo(&axis, offset, DIPH_BYOFFSET))) return false;
    DIPROPRANGE range{};
    range.diph = {sizeof(range), sizeof(range.diph), offset, DIPH_BYOFFSET};
    range.lMin = kAxisMin;
    range.lMax = kAxisMax;
    return SUCCEEDED(device.SetProperty(DIPROP_RANGE, &range.diph));
}

WORD motorSpeed(float value) {
    if (!(value > 0.0f)) return 0;
    return static_cast<WORD>(std::lround(std::min(value, 1.0f) * 65535.0f));
}

class Backend final : public GamepadBackend {
public:
    explicit Backend(std::shared_ptr<GameInputBackend> gameinput) : gameinput_(std::move(gameinput)) {
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        const HRESULT hr = DirectInput8Create(instance, DIRECTINPUT_VERSION, IID_IDirectInput8W,
                                              reinterpret_cast<void**>(directinput_.GetAddressOf()), nullptr);
        if (FAILED(hr)) {
            logWarn("sshd: pad: DirectInput initialization failed ({:#010x})", static_cast<std::uint32_t>(hr));
            return;
        }
        // DirectInput requires a top-level window for shared access. This window is never shown or activated.
        window_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr,
                                  nullptr, instance, nullptr);
        if (!window_) {
            logWarn("sshd: pad: DirectInput window creation failed ({})", GetLastError());
            directinput_.Reset();
        }
    }

    ~Backend() override {
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot) stopRumble(slot);
        direct_pads_.clear();
        if (window_) DestroyWindow(window_);
    }

    std::string description() const override {
        std::string text = gameinput_ ? "GameInput " + gameinput_->description() + ", XInput" : "XInput";
        if (directinput_) text += ", DirectInput";
        return text;
    }

    std::uint64_t deviceGeneration() const override { return generation_.load(std::memory_order_acquire); }

    void pollDevices() override {
        if (window_) {
            MSG message{};
            while (PeekMessageW(&message, window_, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
        }
        const auto now = Clock::now();
        const auto gameinput_generation = gameinput_ ? gameinput_->deviceGeneration() : 0;
        if (now < next_poll_ && gameinput_generation == gameinput_generation_) return;
        if (now >= next_poll_) {
            scanDirectInput();
            next_poll_ = now + kDevicePollInterval;
        }
        gameinput_generation_ = gameinput_generation;
        rebuildDevices();
    }

    std::vector<GamepadDeviceInfo> devices() override {
        std::vector<GamepadDeviceInfo> result;
        result.reserve(devices_.size());
        for (const Device& device : devices_) result.push_back(device.info);
        return result;
    }

    std::optional<GamepadReading> read(std::uint64_t id) override {
        const Device* device = findDevice(id);
        if (!device) return std::nullopt;
        switch (device->source) {
            case Source::GameInput: return gameinput_->read(device->source_id);
            case Source::XInput: {
                XINPUT_STATE state{};
                if (XInputGetState(static_cast<DWORD>(device->source_id), &state) == ERROR_SUCCESS) {
                    return mapXinput(state.Gamepad);
                }
                next_poll_ = Clock::time_point{};
                return std::nullopt;
            }
            case Source::DirectInput: return readDirectInput(device->source_id);
        }
        return std::nullopt;
    }

    void setRumble(std::uint64_t id, const GamepadRumble& rumble) override {
        const Device* device = findDevice(id);
        if (!device) return;
        if (device->source == Source::GameInput) {
            gameinput_->setRumble(device->source_id, rumble);
        } else if (device->source == Source::XInput) {
            const DWORD slot = static_cast<DWORD>(device->source_id);
            XINPUT_VIBRATION motors{motorSpeed(rumble.low_frequency), motorSpeed(rumble.high_frequency)};
            if (XInputSetState(slot, &motors) == ERROR_SUCCESS) {
                rumbling_slots_[slot] = motors.wLeftMotorSpeed != 0 || motors.wRightMotorSpeed != 0;
            }
        }
    }

private:
    static BOOL CALLBACK onDirectInputDevice(const DIDEVICEINSTANCEW* info, void* context) {
        static_cast<std::vector<DIDEVICEINSTANCEW>*>(context)->push_back(*info);
        return DIENUM_CONTINUE;
    }

    std::optional<DirectInputPad> openDirectInput(const DIDEVICEINSTANCEW& instance) {
        const DWORD type = GET_DIDEVICE_TYPE(instance.dwDevType);
        if (type != DI8DEVTYPE_GAMEPAD && type != DI8DEVTYPE_JOYSTICK) return std::nullopt;
        ComPtr<IDirectInputDevice8W> device;
        if (FAILED(directinput_->CreateDevice(instance.guidInstance, device.GetAddressOf(), nullptr)))
            return std::nullopt;
        DIPROPGUIDANDPATH path{};
        path.diph = {sizeof(path), sizeof(path.diph), 0, DIPH_DEVICE};
        const std::string pnp_path =
                SUCCEEDED(device->GetProperty(DIPROP_GUIDANDPATH, &path.diph)) ? utf8(path.wszPath) : "";
        if (isXusbPath(devicePath(pnp_path))) return std::nullopt;  // XUSB devices also enumerate through DirectInput.
        if (FAILED(device->SetDataFormat(&c_dfDIJoystick2)) ||
            FAILED(device->SetCooperativeLevel(window_, DISCL_NONEXCLUSIVE | DISCL_BACKGROUND)))
            return std::nullopt;

        GamepadDeviceInfo info;
        info.id = next_direct_id_++;
        info.vendor_id = LOWORD(instance.guidProduct.Data1);
        info.product_id = HIWORD(instance.guidProduct.Data1);
        info.kinds = kGamepadKindGamepad;
        info.display_name = utf8(instance.tszProductName);
        info.pnp_path = pnp_path;
        DirectInputPad pad{std::move(info), instance.guidInstance, std::move(device)};
        pad.has_x = configureAxis(*pad.device.Get(), DIJOFS_X);
        pad.has_y = configureAxis(*pad.device.Get(), DIJOFS_Y);
        pad.has_rx_ry = configureAxis(*pad.device.Get(), DIJOFS_RX) && configureAxis(*pad.device.Get(), DIJOFS_RY);
        pad.has_z_rz = configureAxis(*pad.device.Get(), DIJOFS_Z) && configureAxis(*pad.device.Get(), DIJOFS_RZ);
        DIDEVCAPS caps{};
        caps.dwSize = sizeof(caps);
        pad.has_pov = SUCCEEDED(pad.device->GetCapabilities(&caps)) && caps.dwPOVs != 0;
        pad.device->Acquire();
        return pad;
    }

    void scanDirectInput() {
        if (!directinput_) return;
        std::vector<DIDEVICEINSTANCEW> attached;
        if (FAILED(directinput_->EnumDevices(DI8DEVCLASS_GAMECTRL, onDirectInputDevice, &attached,
                                             DIEDFL_ATTACHEDONLY)))
            return;
        std::erase_if(direct_pads_, [&](const DirectInputPad& pad) {
            return std::ranges::none_of(
                    attached, [&](const DIDEVICEINSTANCEW& info) { return info.guidInstance == pad.instance; });
        });
        for (const DIDEVICEINSTANCEW& info : attached) {
            if (std::ranges::any_of(direct_pads_,
                                    [&](const DirectInputPad& pad) { return pad.instance == info.guidInstance; }))
                continue;
            if (auto pad = openDirectInput(info)) direct_pads_.push_back(std::move(*pad));
        }
    }

    std::optional<GamepadReading> readDirectInput(std::uint64_t id) {
        const auto pad =
                std::ranges::find_if(direct_pads_, [&](const DirectInputPad& item) { return item.info.id == id; });
        if (pad == direct_pads_.end()) return std::nullopt;
        pad->device->Poll();
        DIJOYSTATE2 state{};
        HRESULT status = pad->device->GetDeviceState(sizeof(state), &state);
        if ((status == DIERR_INPUTLOST || status == DIERR_NOTACQUIRED) && SUCCEEDED(pad->device->Acquire())) {
            pad->device->Poll();
            status = pad->device->GetDeviceState(sizeof(state), &state);
        }
        return SUCCEEDED(status) ? std::optional(mapDirectInput(state, *pad)) : std::nullopt;
    }

    void rebuildDevices() {
        std::vector<Device> next;
        const auto add = [&](GamepadDeviceInfo info, Source source) {
            const std::uint64_t source_id = info.id;
            const auto previous = std::ranges::find_if(devices_, [&](const Device& device) {
                return device.source == source && device.source_id == source_id;
            });
            info.id = previous == devices_.end() ? next_id_++ : previous->info.id;
            next.push_back({std::move(info), source, source_id});
        };

        const auto gameinput_pads = gameinput_ ? gameinput_->devices() : std::vector<GamepadDeviceInfo>{};
        const auto isMappedPad = [](const GamepadDeviceInfo& info) { return (info.kinds & kGamepadKindGamepad) != 0; };
        const bool xinput_covered = std::ranges::any_of(gameinput_pads, [&](const GamepadDeviceInfo& info) {
            return isMappedPad(info) && (info.xinput_compatible || isXusbPath(devicePath(info.pnp_path)));
        });
        for (const GamepadDeviceInfo& info : gameinput_pads) {
            if (isMappedPad(info)) add(info, Source::GameInput);
        }
        // XInput exposes slot numbers only, so use one API for the XUSB group to avoid double reads.
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot) {
            XINPUT_CAPABILITIES capabilities{};
            if (xinput_covered || XInputGetCapabilities(slot, XINPUT_FLAG_GAMEPAD, &capabilities) != ERROR_SUCCESS) {
                stopRumble(slot);
                continue;
            }
            GamepadDeviceInfo info;
            info.id = slot;
            info.kinds = kGamepadKindGamepad;
            info.rumble = capabilities.Vibration.wLeftMotorSpeed != 0 || capabilities.Vibration.wRightMotorSpeed != 0;
            info.display_name = std::format("XInput controller {}", slot + 1);
            add(std::move(info), Source::XInput);
        }
        for (const DirectInputPad& pad : direct_pads_) {
            if (std::ranges::none_of(gameinput_pads, [&](const GamepadDeviceInfo& info) {
                    return isMappedPad(info) && sameDevice(info, pad.info);
                }))
                add(pad.info, Source::DirectInput);
        }
        // Keep GameInput's raw-only devices visible to existing controller diagnostics.
        for (const GamepadDeviceInfo& info : gameinput_pads) {
            if (!isMappedPad(info) && std::ranges::none_of(direct_pads_, [&](const DirectInputPad& pad) {
                    return sameDevice(info, pad.info);
                }))
                add(info, Source::GameInput);
        }

        std::ranges::sort(next, {}, [](const Device& device) { return device.info.id; });
        const auto id = [](const Device& device) { return device.info.id; };
        if (!std::ranges::equal(devices_, next, {}, id, id)) {
            devices_ = std::move(next);
            generation_.fetch_add(1, std::memory_order_release);
        }
    }

    const Device* findDevice(std::uint64_t id) const {
        const auto found = std::ranges::find_if(devices_, [&](const Device& device) { return device.info.id == id; });
        return found == devices_.end() ? nullptr : &*found;
    }

    void stopRumble(DWORD slot) {
        if (!rumbling_slots_[slot]) return;
        XINPUT_VIBRATION stopped{};
        XInputSetState(slot, &stopped);
        rumbling_slots_[slot] = false;
    }

    std::shared_ptr<GameInputBackend> gameinput_;
    HWND window_ = nullptr;
    ComPtr<IDirectInput8W> directinput_;
    std::vector<DirectInputPad> direct_pads_;
    std::vector<Device> devices_;
    std::array<bool, XUSER_MAX_COUNT> rumbling_slots_{};
    std::atomic<std::uint64_t> generation_{0};
    std::uint64_t gameinput_generation_ = 0;
    std::uint64_t next_id_ = 1;
    std::uint64_t next_direct_id_ = 1;
    Clock::time_point next_poll_{};
};

}  // namespace

std::shared_ptr<GamepadBackend> makeWindowsGamepadBackend(bool background_input) {
    auto gameinput = makeGameInputBackend({.background_input = background_input});
    if (!gameinput) logInfo("sshd: pad: GameInput unavailable ({}); using native Windows input", gameinput.error());
    auto backend = std::make_shared<Backend>(gameinput ? std::move(*gameinput) : nullptr);
    backend->pollDevices();
    return backend;
}

}  // namespace sshd
