#pragma once

#include <memory>

#include "input/gamepad_backend.h"

namespace sshd {

// GameInput mappings are preferred when available. XInput and DirectInput also work without its runtime.
std::shared_ptr<GamepadBackend> makeWindowsGamepadBackend(bool background_input = false);

}  // namespace sshd
