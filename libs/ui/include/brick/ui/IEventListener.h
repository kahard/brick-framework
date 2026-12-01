#pragma once

#include "brick/ui/Event.h"

namespace brick::ui
{

class Widget;

/// The application's side of the widgets: one listener per Ui, told which
/// widget did what (Widget::id() tells them apart). It may change the
/// widgets, show or hide them; it is called from Ui::touch().
class IEventListener
{
public:
    virtual ~IEventListener() = default;

    virtual void on_event(Widget& widget, Event event) = 0;
};

}  // namespace brick::ui
