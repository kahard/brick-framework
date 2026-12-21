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
/// where the display can (IFrameBufferDisplay::copy_to_frame_buffer). With a
/// second band the next piece is drawn while the DMA copies the last one;
/// the display ends one copy before it starts the next (the interface's
/// contract). Parts drawn through a band are widened to whole units of the
/// display's DisplayCapabilities::dma_alignment_bytes, so that their rows
/// suit the copy engine.
class FrameBufferOutput final
{
public:
    static constexpr std::size_t kMaxBuffers = 3;

    /// band: nullptr to draw straight into the frame buffers; otherwise
    /// band_pixels of RGB565, at least as wide as the screen, in memory the
    /// display's copy engine reaches when dma_capable (on an STM32H7 not
    /// the DTCM). second_band: optional, another band_pixels like it.
    FrameBufferOutput(brick::interfaces::display::IFrameBufferDisplay& frames,
                      brick::interfaces::display::IDisplayDevice& display, std::uint16_t* band = nullptr,
                      std::size_t band_pixels = 0, bool dma_capable = false, std::uint16_t* second_band = nullptr);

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

    /// Keeps buffer index as it is, e.g. the one on the screen while a
    /// screenshot of it is sent: a flush that would draw into it draws
    /// nothing and keeps what changed for later, until release(). With two
    /// buffers the screen still takes one more frame, with three two; with
    /// one it stops changing. The caller limits how long it holds.
    void hold(std::uint8_t index)
    {
        held_    = index;
        holding_ = true;
    }
    void         release() { holding_ = false; }
    bool         holding() const { return holding_; }
    std::uint8_t held() const { return held_; }

    /// Something else drew into the buffers (a video player) and left
    /// `shown` on the screen: the next flush draws all of the screen again,
    /// into another buffer once the display shows that one, and each other
    /// buffer catches up in full when its turn comes.
    void restart(std::uint8_t shown);

private:
    Status draw_(Ui& ui, std::uint8_t index, Rect area, std::uint32_t timeout_ms);
    Status copy_band_(Ui& ui, std::uint8_t index, Rect area, std::uint32_t timeout_ms);
    /// area with its left and right edges on whole units of align_pixels_
    /// (not past the screen).
    Rect widened_(Rect area, Rect screen) const;

    brick::interfaces::display::IFrameBufferDisplay& frames_;
    brick::interfaces::display::IDisplayDevice&      display_;
    std::array<std::uint16_t*, 2>                    bands_;  ///< the second one optional
    std::size_t                                      band_pixels_;
    bool                                             dma_capable_;
    std::int32_t                                     align_pixels_ = 1;  ///< of the display's copies
    std::uint8_t                                     next_band_    = 0;
    brick::interfaces::display::WritablePixelBuffer  frame_        = {};  ///< of the buffer drawn into
    std::array<DirtyRegion, kMaxBuffers>             stale_        = {};  ///< changed since the buffer was drawn
    std::uint8_t                                     shown_        = 0;
    std::uint8_t                                     before_       = 0;  ///< shown until the last flush
    bool                                             started_      = false;
    bool                                             flipped_      = false;
    bool                                             holding_      = false;
    std::uint8_t                                     held_         = 0;  ///< kept as it is while holding_
};

}  // namespace brick::ui
