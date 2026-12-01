#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/interfaces/display/IDisplayDevice.h"
#include "brick/ui/Geometry.h"

namespace brick::ui
{

class Ui;

/// Sends the dirty parts of a Ui to a display that takes rectangles of
/// pixels (SPI, SSD1963): each part in bands of as many rows as fit into a
/// buffer in fast memory. With a second buffer and a display whose transfer
/// runs in the background (DisplayCapabilities::async_transfer), one band is
/// drawn while the other goes out.
class DisplayOutput final
{
public:
    /// band_pixels: the size of each buffer, at least as wide as the screen.
    DisplayOutput(brick::interfaces::display::IDisplayDevice& display, std::uint16_t* band, std::uint16_t* second_band,
                  std::size_t band_pixels, bool dma_capable);

    /// Draws and sends what changed; the dirty parts are cleared once all of
    /// them went out. Returns when the display no longer reads the buffers.
    Status flush(Ui& ui, std::uint32_t timeout_ms);

private:
    Status send_(Ui& ui, Rect area, std::uint32_t timeout_ms);

    brick::interfaces::display::IDisplayDevice& display_;
    std::array<std::uint16_t*, 2>               bands_;
    std::size_t                                 band_pixels_;
    bool                                        dma_capable_;
    std::size_t                                 current_   = 0;
    bool                                        in_flight_ = false;
};

}  // namespace brick::ui
