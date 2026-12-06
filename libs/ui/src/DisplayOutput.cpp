#include "brick/ui/DisplayOutput.h"

#include "brick/ui/Canvas.h"
#include "brick/ui/Ui.h"

namespace brick::ui
{

using brick::interfaces::display::PixelBuffer;
using brick::interfaces::display::PixelFormat;

DisplayOutput::DisplayOutput(brick::interfaces::display::IDisplayDevice& display, std::uint16_t* band,
                             std::uint16_t* second_band, std::size_t band_pixels, bool dma_capable)
    : display_(display), bands_{ band, second_band }, band_pixels_(band_pixels), dma_capable_(dma_capable)
{
}

Status DisplayOutput::flush(Ui& ui, std::uint32_t timeout_ms)
{
    ui.layout();
    if (bands_[0] == nullptr || band_pixels_ < static_cast<std::size_t>(ui.frame().w))
        return Status::invalid_argument;
    current_      = 0;
    in_flight_    = false;
    Status status = Status::ok;
    for (const Rect& area : ui.dirty())
        if (status = send_(ui, area, timeout_ms); !is_ok(status))
            break;
    if (in_flight_)
    {
        const Status waited = display_.wait_for_transfer_complete(timeout_ms);
        status              = is_ok(status) ? waited : status;
        in_flight_          = false;
    }
    if (is_ok(status))
        ui.clear_dirty();
    return status;
}

Status DisplayOutput::send_(Ui& ui, Rect area, std::uint32_t timeout_ms)
{
    const std::int32_t rows = static_cast<std::int32_t>(band_pixels_ / static_cast<std::size_t>(area.w));
    for (std::int32_t top = area.top(); top < area.bottom(); top += rows)
    {
        const Rect band =
            Rect::from_edges(area.left(), top, area.right(), top + rows < area.bottom() ? top + rows : area.bottom());
        std::uint16_t* pixels = bands_[current_];
        Canvas         canvas(pixels, band.w, band);
        ui.paint(canvas);
        if (in_flight_)
        {
            if (const Status status = display_.wait_for_transfer_complete(timeout_ms); !is_ok(status))
                return status;
            in_flight_ = false;
        }
        const PixelBuffer buffer{ reinterpret_cast<const std::uint8_t*>(pixels),
                                  static_cast<std::uint32_t>(band.w),
                                  static_cast<std::uint32_t>(band.h),
                                  static_cast<std::size_t>(band.w) * sizeof(std::uint16_t),
                                  PixelFormat::rgb565,
                                  dma_capable_ };
        if (const Status status = display_.submit_buffer(band.display(), buffer); !is_ok(status))
            return status;
        in_flight_ = true;
        if (bands_[1] != nullptr)
            current_ ^= 1U;
        else
        {
            if (const Status status = display_.wait_for_transfer_complete(timeout_ms); !is_ok(status))
                return status;
            in_flight_ = false;
        }
    }
    return Status::ok;
}

}  // namespace brick::ui
