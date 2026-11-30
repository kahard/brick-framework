#pragma once

#include <cstdint>

namespace brick::ui
{

/// What a widget tells the application.
enum class Event : std::uint8_t
{
    none,
    clicked,   ///< tapped: the finger went up on it
    changed,   ///< its value moved (a slider while dragged, a switch, a choice)
    released,  ///< the finger left a slider it had moved
    finished,  ///< an animation of it ended (Ui::animate())
    held,      ///< a finger stayed on it (a Pressable that holds): no click follows
};

/// Which way a widget follows a finger once it moves.
enum class DragAxis : std::uint8_t
{
    none,
    horizontal,
    vertical,
    both,
};

}  // namespace brick::ui
