#pragma once
#include <cstdint>

// Shared globals in the supported Steam executable (build 12219262).
namespace gameaddr {
inline constexpr std::uintptr_t keys = 0xc34024;
inline constexpr std::uintptr_t canvasWidth = 0x7c7510;
inline constexpr std::uintptr_t canvasHeight = 0x7c7514;
inline constexpr std::uintptr_t outputWidth = 0x7cbbc8;
inline constexpr std::uintptr_t outputHeight = 0x7cbbcc;
inline constexpr std::uintptr_t flightActive = 0xc340e8;
inline constexpr std::uintptr_t paused = 0xc2024c;
inline constexpr std::uintptr_t playerCount = 0x7c7de0;
inline constexpr std::uintptr_t playback = 0xbf7b40;
inline constexpr std::uintptr_t mouseEnabled = 0xc340fc;
inline constexpr std::uintptr_t mouseX = 0xc3405c;
inline constexpr std::uintptr_t mouseY = 0xc34060;
inline constexpr std::uintptr_t mouseButtons = 0xc34064;
inline constexpr std::uintptr_t deathClock = 0xc34098;
inline constexpr std::uintptr_t deltaX = 0xf63eec;
inline constexpr std::uintptr_t deltaY = 0xf63ef0;
inline constexpr std::uintptr_t wheel = 0xf63ef4;
inline constexpr std::uintptr_t tunnel = 0xc34080;
}
