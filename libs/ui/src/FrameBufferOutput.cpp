#include "brick/ui/FrameBufferOutput.h"

#include "brick/core/display/FrameBufferCopy.h"
#include "brick/ui/Canvas.h"
#include "brick/ui/Ui.h"

namespace brick::ui
{

using brick::interfaces::display::PixelBuffer;
using brick::interfaces::display::PixelFormat;

FrameBufferOutput::FrameBufferOutput(brick::interfaces::display::IFrameBufferDisplay& frames,
                                     brick::interfaces::display::IDisplayDevice& display, std::uint16_t* band,
                                     std::size_t band_pixels, bool dma_capable, std::uint16_t* second_band)
    : frames_(frames), display_(display), bands_{ band, band != nullptr ? second_band : nullptr },
      band_pixels_(band_pixels), dma_capable_(dma_capable)
{
}

Status FrameBufferOutput::flush(Ui& ui, std::uint32_t timeout_ms)
{
    ui.layout();
    const std::size_t count = frames_.frame_buffer_count() < kMaxBuffers ? frames_.frame_buffer_count() : kMaxBuffers;
    if (count == 0)
        return Status::not_ready;
    if (bands_[0] != nullptr && band_pixels_ < static_cast<std::size_t>(ui.frame().w))
        return Status::invalid_argument;
    // The buffer on the screen holds all there is; another one catches up
    // with the next change.
    if (started_ && ui.dirty().empty())
        return Status::ok;
    // A held buffer is not drawn into: what changed waits in the Ui.
    if (holding_ && (count == 1 ? 0U : (shown_ + 1U) % count) == held_)
        return Status::ok;
    if (!started_)
    {
        // What the buffers hold is unknown: all of each is drawn once.
        started_ = true;
        for (std::size_t index = 0; index < count; ++index)
            stale_[index].add(ui.frame());
    }
    const auto  back  = static_cast<std::uint8_t>(count == 1 ? 0U : (shown_ + 1U) % count);
    DirtyRegion parts = stale_[back];
    for (const Rect& area : ui.dirty())
        parts.add(area);
    if (const Status waited = wait_for_buffer(timeout_ms); !is_ok(waited))
        return waited;
    if (const Status status = frames_.get_frame_buffer(back, frame_); !is_ok(status))
        return status;
    const std::size_t alignment = bands_[0] != nullptr ? display_.capabilities().dma_alignment_bytes : 0;
    align_pixels_ =
        alignment > sizeof(std::uint16_t) ? static_cast<std::int32_t>(alignment / sizeof(std::uint16_t)) : 1;
    for (const Rect& area : parts)
        if (const Status status = draw_(ui, back, area, timeout_ms); !is_ok(status))
            return status;
    if (bands_[0] != nullptr)
        if (const Status status = display_.wait_for_transfer_complete(timeout_ms); !is_ok(status))
            return status;
    for (std::size_t index = 0; index < count; ++index)
        if (index != back)
            for (const Rect& area : ui.dirty())
                stale_[index].add(area);
    stale_[back].clear();
    ui.clear_dirty();
    if (count == 1 && shown_ == back && flipped_)
        return Status::ok;
    if (const Status status = frames_.present_frame_buffer(back); !is_ok(status))
        return status;
    before_  = shown_;
    shown_   = back;
    flipped_ = true;
    return Status::ok;
}

void FrameBufferOutput::restart(std::uint8_t shown)
{
    const std::size_t count = frames_.frame_buffer_count() < kMaxBuffers ? frames_.frame_buffer_count() : kMaxBuffers;
    started_                = false;
    shown_                  = count > 0 ? static_cast<std::uint8_t>(shown % count) : 0;
    // The flip to `shown` may still be on its way: the buffer drawn next is
    // treated as the one left by it, so the flush waits for the display.
    before_  = count > 1 ? static_cast<std::uint8_t>((shown_ + 1U) % count) : shown_;
    flipped_ = count > 1;
}

Status FrameBufferOutput::wait_for_buffer(std::uint32_t timeout_ms)
{
    const std::size_t count = frames_.frame_buffer_count() < kMaxBuffers ? frames_.frame_buffer_count() : kMaxBuffers;
    if (count < 2 || !flipped_ || (shown_ + 1U) % count != before_)
        return Status::ok;
    if (holding_ && (shown_ + 1U) % count == held_)
        return Status::ok;  // nothing is drawn into it meanwhile
    const Status waited = display_.wait_for_vsync(timeout_ms);
    if (!is_ok(waited) && waited != Status::not_supported)
        return waited;
    flipped_ = false;
    return Status::ok;
}

Status FrameBufferOutput::draw_(Ui& ui, std::uint8_t index, Rect area, std::uint32_t timeout_ms)
{
    if (bands_[0] != nullptr)
        return copy_band_(ui, index, widened_(area, ui.frame()), timeout_ms);
    Canvas canvas(frame_, area);
    ui.paint(canvas);
    return Status::ok;
}

Rect FrameBufferOutput::widened_(Rect area, Rect screen) const
{
    if (align_pixels_ <= 1)
        return area;
    const std::int32_t left  = area.left() - area.left() % align_pixels_;
    const std::int32_t whole = (area.right() + align_pixels_ - 1) / align_pixels_ * align_pixels_;
    const std::int32_t right = whole < screen.right() ? whole : screen.right();
    return Rect::from_edges(left, area.top(), right, area.bottom());
}

Status FrameBufferOutput::copy_band_(Ui& ui, std::uint8_t index, Rect area, std::uint32_t timeout_ms)
{
    const std::int32_t rows = static_cast<std::int32_t>(band_pixels_ / static_cast<std::size_t>(area.w));
    for (std::int32_t top = area.top(); top < area.bottom(); top += rows)
    {
        const Rect band =
            Rect::from_edges(area.left(), top, area.right(), top + rows < area.bottom() ? top + rows : area.bottom());
        // One band: its copy before may still be reading it. Two: the
        // display ends a copy before it starts the next, so this band's
        // copy ended when the other band's started.
        std::uint16_t* const memory = bands_[next_band_];
        if (bands_[1] == nullptr)
            if (const Status status = display_.wait_for_transfer_complete(timeout_ms); !is_ok(status))
                return status;
        Canvas canvas(memory, band.w, band);
        ui.paint(canvas);
        const PixelBuffer pixels{ reinterpret_cast<const std::uint8_t*>(memory),
                                  static_cast<std::uint32_t>(band.w),
                                  static_cast<std::uint32_t>(band.h),
                                  static_cast<std::size_t>(band.w) * sizeof(std::uint16_t),
                                  PixelFormat::rgb565,
                                  dma_capable_ };
        Status            status = frames_.copy_to_frame_buffer(index, band.display(), pixels);
        if (status == Status::not_supported)
            status = brick::core::display::copy_into_frame(frame_, band.display(), pixels);
        if (!is_ok(status))
            return status;
        next_band_ = bands_[1] != nullptr ? static_cast<std::uint8_t>(next_band_ ^ 1U) : 0;
    }
    return Status::ok;
}

}  // namespace brick::ui
