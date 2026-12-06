#pragma once

#include <cstdint>

namespace brick::ui
{

/// How a value moves from its start to its end.
enum class Easing : std::uint8_t
{
    linear,
    ease_out,     ///< fast, then slowing down: something appearing (CSS ease-out)
    ease_in_out,  ///< slow at both ends
    emphasized,   ///< a quick start and a long, soft landing: bars and screens
    overshoot,    ///< past the end and back, like a spring: a switch's knob, a choice
    decelerate,   ///< a list coasting after a flick (ease-out cubic)
};

/// progress from 0 to kMotionOne: how far the value is (also 0 to
/// kMotionOne; overshoot goes a little past it). Tables of 33 points of the
/// cubic Bézier curves, computed when compiling.
inline constexpr std::int32_t kMotionOne = 1024;
std::int32_t                  ease(Easing easing, std::int32_t progress);

/// A movement of the theme: how long and along which curve.
struct Motion
{
    std::uint16_t duration_ms = 0;
    Easing        easing      = Easing::linear;
};

/// The movements of a theme, by what moves.
struct ThemeMotion
{
    Motion fade   = { 200, Easing::ease_out };    ///< scrims, pop-ups
    Motion bar    = { 260, Easing::emphasized };  ///< bars sliding in and out
    Motion page   = { 380, Easing::emphasized };  ///< whole screens
    Motion toggle = { 260, Easing::overshoot };   ///< a switch's knob
    Motion choice = { 380, Easing::overshoot };   ///< the mark of a chosen option
    Motion coast  = { 900, Easing::decelerate };  ///< a list after a flick, at the longest
};

}  // namespace brick::ui
