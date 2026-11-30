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
                                     std::size_t band_pixels, bool dma_capable)
    : frames_(frames), display_(display), band_(band), band_pixels_(band_pixels), dma_capable_(dma_capable)
{
}

Status FrameBufferOutput::flush(Ui& ui, std::uint32_t timeout_ms)
{
    ui.layout();
    const std::size_t count = frames_.frame_buffer_count() < kMaxBuffers ? frames_.frame_buffer_count() : kMaxBuffers;
    if (count == 0)
        return Status::not_ready;
    if (band_ != nullptr && band_pixels_ < static_cast<std::size_t>(ui.frame().w))
        return Status::invalid_argument;
    // The buffer on the screen holds all there is; another one catches up
    // with the next change.
    if (started_ && ui.dirty().empty())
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
    for (const Rect& area : parts)
        if (const Status status = draw_(ui, back, area, timeout_ms); !is_ok(status))
            return status;
    if (band_ != nullptr)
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

Status FrameBufferOutput::wait_for_buffer(std::uint32_t timeout_ms)
{
    const std::size_t count = frames_.frame_buffer_count() < kMaxBuffers ? frames_.frame_buffer_count() : kMaxBuffers;
    if (count < 2 || !flipped_ || (shown_ + 1U) % count != before_)
        return Status::ok;
    const Status waited = display_.wait_for_vsync(timeout_ms);
    if (!is_ok(waited) && waited != Status::not_supported)
        return waited;
    flipped_ = false;
    return Status::ok;
}

Status FrameBufferOutput::draw_(Ui& ui, std::uint8_t index, Rect area, std::uint32_t timeout_ms)
{
    if (band_ != nullptr)
        return copy_band_(ui, index, area, timeout_ms);
    Canvas canvas(frame_, area);
    ui.paint(canvas);
    return Status::ok;
}

Status FrameBufferOutput::copy_band_(Ui& ui, std::uint8_t index, Rect area, std::uint32_t timeout_ms)
{
    const std::int32_t rows = static_cast<std::int32_t>(band_pixels_ / static_cast<std::size_t>(area.w));
    for (std::int32_t top = area.top(); top < area.bottom(); top += rows)
    {
        const Rect band =
            Rect::from_edges(area.left(), top, area.right(), top + rows < area.bottom() ? top + rows : area.bottom());
        // The copy of the band before may still be reading it.
        if (const Status status = display_.wait_for_transfer_complete(timeout_ms); !is_ok(status))
            return status;
        Canvas canvas(band_, band.w, band);
        ui.paint(canvas);
        const PixelBuffer pixels{ reinterpret_cast<const std::uint8_t*>(band_),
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
    }
    return Status::ok;
}

}  // namespace brick::ui
