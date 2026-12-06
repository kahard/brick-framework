#pragma once

#include <cstdint>

#include "brick/ui/Motion.h"

namespace brick::ui
{

class Ui;
class Widget;

/// An edge of the screen.
enum class Edge : std::uint8_t
{
    top,
    bottom,
    left,
    right,
};

/// How far widget (at its frame, without offset) has to move to be just past
/// edge of the screen.
std::int32_t distance_to_edge(const Ui& ui, const Widget& widget, Edge edge);

/// Shows widget coming in from beyond edge (a list coming down from the top:
/// Edge::top) to its frame. One still sliding out turns back from where it is.
void slide_in(Ui& ui, Widget& widget, Edge from, Motion motion, std::uint16_t delay_ms = 0);

/// Moves widget out beyond edge, then hides it.
void slide_out(Ui& ui, Widget& widget, Edge to, Motion motion, std::uint16_t delay_ms = 0);

/// Shows widget, its opacity rising from where it is (0 when it was hidden).
void fade_in(Ui& ui, Widget& widget, Motion motion, std::uint16_t delay_ms = 0);

/// Fades widget out, then hides it.
void fade_out(Ui& ui, Widget& widget, Motion motion, std::uint16_t delay_ms = 0);

}  // namespace brick::ui
