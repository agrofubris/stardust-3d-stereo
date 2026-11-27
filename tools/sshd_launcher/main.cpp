#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "app/game_options.h"
#include "launcher_resource.h"
#include "launcher_theme.h"
#include "render/render_scale.h"

namespace {

namespace fs = std::filesystem;

constexpr wchar_t kTitle[] = L"Project Stardust";

struct Launcher {
    fs::path folder;
    fs::path executable;
    fs::path config;
    sshd::GameOptions options;
};

struct LauncherWindow {
    const Launcher& launcher;
    LauncherTheme theme;
};

std::wstring asWide(std::string_view text) {
    if (text.empty()) return {};
    const int bytes = static_cast<int>(text.size());
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), bytes, nullptr, 0);
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    if (size != 0) MultiByteToWideChar(CP_UTF8, 0, text.data(), bytes, result.data(), size);
    return result;
}

std::expected<Launcher, std::wstring> prepareLauncher() {
    std::wstring module(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, module.data(), static_cast<DWORD>(module.size()));
    if (length == 0 || length == module.size()) return std::unexpected(L"Could not locate the launcher folder.");
    module.resize(length);

    Launcher launcher;
    launcher.folder = fs::path(module).parent_path();
    launcher.config = launcher.folder / L"config.json";
    launcher.executable = launcher.folder / L"SUPER STARDUST HD.exe";
    std::error_code error;
    if (!fs::is_regular_file(launcher.executable, error)) launcher.executable = launcher.folder / L"ssHD.exe";
    if (!fs::is_regular_file(launcher.executable, error) || !fs::is_regular_file(launcher.config, error)) {
        return std::unexpected(L"The game or config.json is missing. Run the Project Stardust builder first.");
    }
    auto options = sshd::parseGameOptions({}, {.working_dir = launcher.folder, .executable_dir = launcher.folder});
    if (!options) return std::unexpected(asWide(options.error().message));
    if (!options->window) return std::unexpected(L"The launcher needs windowed rendering enabled in config.json.");
    launcher.options = std::move(*options);
    return launcher;
}

void addChoice(HWND dialog, int control, const std::wstring& label) {
    SendDlgItemMessageW(dialog, control, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
}

std::size_t choice(HWND dialog, int control) {
    return static_cast<std::size_t>(SendDlgItemMessageW(dialog, control, CB_GETCURSEL, 0, 0));
}

void refreshControls(HWND dialog) {
    const std::size_t stereo = choice(dialog, IDC_STEREO_OUTPUT);
    const bool fullscreen = IsDlgButtonChecked(dialog, IDC_FULLSCREEN) == BST_CHECKED;
    EnableWindow(GetDlgItem(dialog, IDC_WINDOW_SIZE), !fullscreen);
    SetDlgItemTextW(dialog, IDC_START_HINT,
                    stereo == 0 ? L"At the title screen, press Start (V) and choose Play."
                                : L"At the title screen, press Start (V). Choose Play in 3D with Circle (X).");
}

void setInitialControls(HWND dialog, const sshd::GameOptions& options) {
    for (std::size_t index = 0; index < sshd::kStereoModes.size(); ++index) {
        const sshd::StereoMode mode = sshd::kStereoModes[index];
        addChoice(dialog, IDC_STEREO_OUTPUT, asWide(sshd::stereoModeLabel(mode)));
        if (mode == options.stereo_mode) SendDlgItemMessageW(dialog, IDC_STEREO_OUTPUT, CB_SETCURSEL, index, 0);
    }
    for (std::size_t index = 0; index < sshd::kWindowSizePresets.size(); ++index) {
        const sshd::WindowSizePreset size = sshd::kWindowSizePresets[index];
        addChoice(dialog, IDC_WINDOW_SIZE, asWide(sshd::windowSizeName(size)));
        if (size == options.window_size) SendDlgItemMessageW(dialog, IDC_WINDOW_SIZE, CB_SETCURSEL, index, 0);
    }
    for (std::uint32_t scale = 1; scale <= sshd::kMaxResolutionScale; ++scale) {
        addChoice(dialog, IDC_RESOLUTION_SCALE, scale == 1 ? L"1x (original)" : std::to_wstring(scale) + L"x");
    }
    SendDlgItemMessageW(dialog, IDC_RESOLUTION_SCALE, CB_SETCURSEL, options.resolution_scale - 1, 0);
    CheckDlgButton(dialog, IDC_FULLSCREEN, options.fullscreen ? BST_CHECKED : BST_UNCHECKED);
    refreshControls(dialog);
}

std::expected<void, std::wstring> saveSelections(HWND dialog, const Launcher& launcher) {
    const std::size_t stereo_index = choice(dialog, IDC_STEREO_OUTPUT);
    const std::size_t size_index = choice(dialog, IDC_WINDOW_SIZE);
    const std::size_t scale_index = choice(dialog, IDC_RESOLUTION_SCALE);
    if (stereo_index >= sshd::kStereoModes.size() || size_index >= sshd::kWindowSizePresets.size() ||
        scale_index >= sshd::kMaxResolutionScale) {
        return std::unexpected(L"Choose valid display settings before playing.");
    }
    const sshd::StereoMode stereo = sshd::kStereoModes[stereo_index];
    const sshd::WindowSizePreset size = sshd::kWindowSizePresets[size_index];
    const std::uint32_t scale = static_cast<std::uint32_t>(scale_index) + 1;
    const bool fullscreen = IsDlgButtonChecked(dialog, IDC_FULLSCREEN) == BST_CHECKED;
    std::vector<sshd::ConfigChange> changes;
    if (stereo != launcher.options.stereo_mode)
        changes.push_back({"stereo_3d", std::string(sshd::stereoModeName(stereo))});
    if (size != launcher.options.window_size)
        changes.push_back({"window_size", std::string(sshd::windowSizeName(size))});
    if (scale != launcher.options.resolution_scale) changes.push_back({"resolution_scale", std::to_string(scale)});
    if (fullscreen != launcher.options.fullscreen) changes.push_back({"fullscreen", fullscreen ? "on" : "off"});
    if (changes.empty()) return {};

    std::ifstream file(launcher.config, std::ios::binary);
    if (!file) return std::unexpected(L"Could not read config.json.");
    const std::string original{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    const auto updated = sshd::updateConfigText(original, changes, sshd::gameOptionSpecs());
    if (!updated) return std::unexpected(asWide(updated.error()));
    file.close();
    const auto written = sshd::writeFileAtomic(launcher.config, *updated);
    if (!written) return std::unexpected(asWide(written.error()));
    return {};
}

std::expected<void, std::wstring> play(HWND dialog, const Launcher& launcher) {
    if (const auto saved = saveSelections(dialog, launcher); !saved) return saved;
    std::wstring command = L"\"" + launcher.executable.native() + L"\"";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(launcher.executable.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr,
                        launcher.folder.c_str(), &startup, &process)) {
        return std::unexpected(L"Could not start the game. Windows error " + std::to_wstring(GetLastError()) + L".");
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return {};
}

INT_PTR CALLBACK launcherDialog(HWND dialog, UINT message, WPARAM parameter, LPARAM data) {
    if (message == WM_INITDIALOG) {
        auto* window = reinterpret_cast<LauncherWindow*>(data);
        SetWindowLongPtrW(dialog, DWLP_USER, data);
        SetWindowTextW(dialog, kTitle);
        window->theme.initialize(dialog);
        setInitialControls(dialog, window->launcher.options);
        return TRUE;
    }
    auto* window = reinterpret_cast<LauncherWindow*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (!window) return FALSE;
    if (message == WM_SYSKEYDOWN && parameter == VK_F4 && (data & (1L << 29)) != 0) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    if (message != WM_COMMAND) return window->theme.handleMessage(dialog, message, parameter, data);
    const int control = LOWORD(parameter);
    if (control == IDOK) {
        if (const auto result = play(dialog, window->launcher); result) {
            EndDialog(dialog, IDOK);
        } else {
            MessageBoxW(dialog, result.error().c_str(), kTitle, MB_OK | MB_ICONERROR);
        }
        return TRUE;
    }
    if (control == IDCANCEL || control == IDC_LAUNCHER_CLOSE) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    if (control == IDC_FULLSCREEN || (control == IDC_STEREO_OUTPUT && HIWORD(parameter) == CBN_SELCHANGE)) {
        refreshControls(dialog);
        return TRUE;
    }
    return FALSE;
}

}  // namespace

// NOLINTNEXTLINE(readability-identifier-naming)
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const auto launcher = prepareLauncher();
    if (!launcher) {
        MessageBoxW(nullptr, launcher.error().c_str(), kTitle, MB_OK | MB_ICONERROR);
        return 1;
    }
    LauncherWindow window{*launcher, LauncherTheme(instance)};
    if (DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_LAUNCHER), nullptr, launcherDialog,
                        reinterpret_cast<LPARAM>(&window)) == -1) {
        MessageBoxW(nullptr, L"Could not open the launcher.", kTitle, MB_OK | MB_ICONERROR);
        return 1;
    }
    return 0;
}
