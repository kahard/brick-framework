#pragma once

#include <type_traits>

// Feature flags added after a board was introduced. They default to off, so
// a project's own Features struct written before them keeps compiling and
// keeps its behaviour; a project enables one by declaring the flag.
namespace brick::boards::common
{

template <typename Features, typename = void>
inline constexpr bool wifi_enabled = false;

template <typename Features>
inline constexpr bool wifi_enabled<Features, std::void_t<decltype(Features::wifi)>> = Features::wifi;

template <typename Features, typename = void>
inline constexpr bool ethernet_enabled = false;

template <typename Features>
inline constexpr bool ethernet_enabled<Features, std::void_t<decltype(Features::ethernet)>> = Features::ethernet;

template <typename Features, typename = void>
inline constexpr bool audio_enabled = false;

template <typename Features>
inline constexpr bool audio_enabled<Features, std::void_t<decltype(Features::audio)>> = Features::audio;

template <typename Features, typename = void>
inline constexpr bool backlight_enabled = false;

template <typename Features>
inline constexpr bool backlight_enabled<Features, std::void_t<decltype(Features::backlight)>> = Features::backlight;

}  // namespace brick::boards::common
