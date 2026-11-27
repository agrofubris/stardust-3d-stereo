#pragma once

// Stereoscopic 3D output modes and HDMI 1.4 720p frame-packing geometry
// (CELL_VIDEO_OUT_RESOLUTION_720_3D_FRAME_PACKING).

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace sshd {

// PS3 720p 3D frame packing: 720-line left eye, 30-line active-space gap, 720-line right eye.
inline constexpr std::uint32_t kPs3StereoFrameWidth = 1280;
inline constexpr std::uint32_t kPs3StereoEyeHeight = 720;
inline constexpr std::uint32_t kPs3StereoGapHeight = 30;
inline constexpr std::uint32_t kPs3StereoFrameHeight = kPs3StereoEyeHeight * 2 + kPs3StereoGapHeight;  // 1470

// How a frame-packed 3D display buffer is arranged onto the swapchain image.
enum class StereoMode : std::uint8_t {
    Off,
    SbsHalf,
    SbsFull,
    XviewHalf,
    XviewFull,
    TabHalf,
    TabFull,
    Interlaced,
    InterlacedReversed,
};

inline constexpr std::array<StereoMode, 9> kStereoModes = {
        StereoMode::Off,       StereoMode::SbsHalf,    StereoMode::SbsFull,
        StereoMode::XviewHalf, StereoMode::XviewFull,  StereoMode::TabHalf,
        StereoMode::TabFull,   StereoMode::Interlaced, StereoMode::InterlacedReversed,
};

constexpr std::string_view stereoModeName(StereoMode mode) {
    switch (mode) {
        case StereoMode::Off: return "off";
        case StereoMode::SbsHalf: return "sbs-half";
        case StereoMode::SbsFull: return "sbs-full";
        case StereoMode::XviewHalf: return "xview-half";
        case StereoMode::XviewFull: return "xview-full";
        case StereoMode::TabHalf: return "tab-half";
        case StereoMode::TabFull: return "tab-full";
        case StereoMode::Interlaced: return "interlaced";
        case StereoMode::InterlacedReversed: return "interlaced-reversed";
    }
    return "off";
}

constexpr const char* stereoModeLabel(StereoMode mode) {
    switch (mode) {
        case StereoMode::Off: return "Off (2D)";
        case StereoMode::SbsHalf: return "Side-by-Side (Half)";
        case StereoMode::SbsFull: return "Side-by-Side (Full)";
        case StereoMode::XviewHalf: return "Cross-View (Half)";
        case StereoMode::XviewFull: return "Cross-View (Full)";
        case StereoMode::TabHalf: return "Top-and-Bottom (Half)";
        case StereoMode::TabFull: return "Top-and-Bottom (Full)";
        case StereoMode::Interlaced: return "Interlaced";
        case StereoMode::InterlacedReversed: return "Interlaced (Reversed)";
    }
    return "?";
}

constexpr std::optional<StereoMode> parseStereoMode(std::string_view text) {
    if (text == "off") return StereoMode::Off;
    if (text == "sbs-half" || text == "sbs") return StereoMode::SbsHalf;
    if (text == "sbs-full") return StereoMode::SbsFull;
    if (text == "xview-half" || text == "xview") return StereoMode::XviewHalf;
    if (text == "xview-full") return StereoMode::XviewFull;
    if (text == "tab-half" || text == "tab") return StereoMode::TabHalf;
    if (text == "tab-full") return StereoMode::TabFull;
    if (text == "interlaced") return StereoMode::Interlaced;
    if (text == "interlaced-reversed") return StereoMode::InterlacedReversed;
    return std::nullopt;
}

// True when a display surface has the guest dimensions of a PS3 720p 3D frame-packed buffer.
constexpr bool isStereoFramePacked(std::uint32_t layout_width, std::uint32_t layout_height) {
    return layout_width > 0 && layout_height == kPs3StereoFrameHeight;
}

// True for modes that pack left and right views into separate halves of the frame (SBS, Cross-View, TAB).
// Interlaced modes share full-frame screen coordinates between both eyes, so overlays align without repacking.
constexpr bool isStereoPackedMode(StereoMode mode) {
    switch (mode) {
        case StereoMode::SbsHalf:
        case StereoMode::SbsFull:
        case StereoMode::XviewHalf:
        case StereoMode::XviewFull:
        case StereoMode::TabHalf:
        case StereoMode::TabFull: return true;
        case StereoMode::Off:
        case StereoMode::Interlaced:
        case StereoMode::InterlacedReversed: return false;
    }
    return false;
}

// Target display aspect ratio for the letterboxed present rectangle in stereo output.
// Full-SBS and Full-XView preserve 16:9 per eye (32:9 total); Full-TAB preserves 16:9 per eye (16:18 = 8:9 total).
constexpr void stereoOutputAspect(StereoMode mode, std::uint32_t& aspect_width, std::uint32_t& aspect_height) {
    switch (mode) {
        case StereoMode::SbsFull:
        case StereoMode::XviewFull:
            aspect_width = 32;
            aspect_height = 9;
            return;
        case StereoMode::TabFull:
            aspect_width = 8;
            aspect_height = 9;
            return;
        case StereoMode::Off:
        case StereoMode::SbsHalf:
        case StereoMode::XviewHalf:
        case StereoMode::TabHalf:
        case StereoMode::Interlaced:
        case StereoMode::InterlacedReversed:
            aspect_width = 16;
            aspect_height = 9;
            return;
    }
}

// Fragment shader mode selector passed via push constants.
// Half and Full variants share the same sampling math; only the destination viewport aspect differs.
constexpr std::int32_t stereoShaderMode(StereoMode mode) {
    switch (mode) {
        case StereoMode::Off: return 0;  // left eye only
        case StereoMode::SbsHalf:
        case StereoMode::SbsFull: return 1;
        case StereoMode::XviewHalf:
        case StereoMode::XviewFull: return 2;
        case StereoMode::TabHalf:
        case StereoMode::TabFull: return 3;
        case StereoMode::Interlaced: return 4;
        case StereoMode::InterlacedReversed: return 5;
    }
    return 0;
}

}  // namespace sshd
