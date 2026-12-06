#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/interfaces/display/IDisplayDevice.h"
#include "brick/interfaces/display/IFrameBufferDisplay.h"
#include "brick/interfaces/display/WritablePixelBuffer.h"
#include "brick/ui/DirtyRegion.h"
#include "brick/ui/Geometry.h"

namespace brick::ui
{

class Ui;

/// Draws the dirty parts of a Ui into the frame buffers of a display (LTDC,
/// an RGB panel, MIPI-DSI). With one buffer it is drawn in place; with two
/// or three each flush draws into one off the screen and shows it, and that
/// buffer first catches up with what changed while it was shown.
///
/// Frame buffers in slow memory (SDRAM, PSRAM) are better written once: with
/// a band in fast memory each part is drawn there and copied over, by DMA
/// where the display can (IFrameBufferDisplay::copy_to_frame_buffer).
class FrameBufferOutput final
{
public:
    static constexpr std::size_t kMaxBuffers = 3;

    /// band: nullptr to draw straight into the frame buffers; otherwise
    /// band_pixels of RGB565, at least as wide as the screen, in memory the
    /// display's copy engine reaches when dma_capable (on an STM32H7 not
    /// the DTCM).
    FrameBufferOutput(brick::interfaces::display::IFrameBufferDisplay& frames,
                      brick::interfaces::display::IDisplayDevice& display, std::uint16_t* band = nullptr,
                      std::size_t band_pixels = 0, bool dma_capable = false);

    /// Draws what changed and shows it. Before drawing into the buffer shown
    /// until the last flush it waits for the display to leave it.
    Status flush(Ui& ui, std::uint32_t timeout_ms);

    /// Waits until the buffer the next flush draws into is off the screen
    /// (at once when it is). Called before Ui::tick(), the animations take
    /// their time right before the frame is drawn: every frame shows the
    /// moment it was drawn for, and movements go in even steps.
    Status wait_for_buffer(std::uint32_t timeout_ms);

    /// The buffer on the screen.
    std::uint8_t shown() const { return shown_; }

private:
    Status draw_(Ui& ui, std::uint8_t index, Rect area, std::uint32_t timeout_ms);
    Status copy_band_(Ui& ui, std::uint8_t index, Rect area, std::uint32_t timeout_ms);

    brick::interfaces::display::IFrameBufferDisplay& frames_;
    brick::interfaces::display::IDisplayDevice&      display_;
    std::uint16_t*                                   band_;
    std::size_t                                      band_pixels_;
    bool                                             dma_capable_;
    brick::interfaces::display::WritablePixelBuffer  frame_   = {};  ///< of the buffer drawn into
    std::array<DirtyRegion, kMaxBuffers>             stale_   = {};  ///< changed since the buffer was drawn
    std::uint8_t                                     shown_   = 0;
    std::uint8_t                                     before_  = 0;  ///< shown until the last flush
    bool                                             started_ = false;
    bool                                             flipped_ = false;
};

}  // namespace brick::ui
