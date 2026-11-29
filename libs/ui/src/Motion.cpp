#include "brick/ui/Motion.h"

#include <array>

namespace brick::ui
{

namespace
{

    constexpr std::size_t kPoints = 33;
    using Table                   = std::array<std::int16_t, kPoints>;

    /// A CSS cubic-bezier(x1, y1, x2, y2) from (0, 0) to (1, 1).
    struct Curve
    {
        float x1;
        float y1;
        float x2;
        float y2;
    };

    constexpr float bezier(float p1, float p2, float t)
    {
        const float u = 1.0F - t;
        return 3.0F * u * u * t * p1 + 3.0F * u * t * t * p2 + t * t * t;
    }

    /// y at x: t found by halving (x grows with t on every curve here).
    constexpr std::int16_t sample(const Curve& curve, float x)
    {
        constexpr int kSteps = 24;
        float         low    = 0.0F;
        float         high   = 1.0F;
        for (int step = 0; step < kSteps; ++step)
        {
            const float middle = (low + high) * 0.5F;
            if (bezier(curve.x1, curve.x2, middle) < x)
                low = middle;
            else
                high = middle;
        }
        const float y      = bezier(curve.y1, curve.y2, (low + high) * 0.5F) * static_cast<float>(kMotionOne);
        const float offset = y >= 0.0F ? 0.5F : -0.5F;
        return static_cast<std::int16_t>(y + offset);
    }

    constexpr Table table(const Curve& curve)
    {
        Table points{};
        for (std::size_t index = 0; index < kPoints; ++index)
            points[index] = sample(curve, static_cast<float>(index) / static_cast<float>(kPoints - 1));
        points[0]           = 0;
        points[kPoints - 1] = kMotionOne;
        return points;
    }

    constexpr Table kEaseOut      = table({ 0.0F, 0.0F, 0.58F, 1.0F });
    constexpr Table kEaseInOut    = table({ 0.42F, 0.0F, 0.58F, 1.0F });
    constexpr Table kEmphasized   = table({ 0.2F, 0.8F, 0.2F, 1.0F });
    constexpr Table kOvershoot    = table({ 0.34F, 1.56F, 0.64F, 1.0F });
    constexpr Table kDecelerate   = table({ 0.33F, 1.0F, 0.68F, 1.0F });
    constexpr int   kFractionBits = 5;  // 1024 / 32 points

    const Table* table_of(Easing easing)
    {
        switch (easing)
        {
            case Easing::ease_out:
                return &kEaseOut;
            case Easing::ease_in_out:
                return &kEaseInOut;
            case Easing::emphasized:
                return &kEmphasized;
            case Easing::overshoot:
                return &kOvershoot;
            case Easing::decelerate:
                return &kDecelerate;
            case Easing::linear:
                break;
        }
        return nullptr;
    }

}  // namespace

std::int32_t ease(Easing easing, std::int32_t progress)
{
    if (progress <= 0)
        return 0;
    if (progress >= kMotionOne)
        return kMotionOne;
    const Table* const points = table_of(easing);
    if (points == nullptr)
        return progress;
    const auto         index    = static_cast<std::size_t>(progress >> kFractionBits);
    const std::int32_t fraction = progress & ((1 << kFractionBits) - 1);
    const std::int32_t from     = (*points)[index];
    const std::int32_t to       = (*points)[index + 1];
    return from + (to - from) * fraction / (1 << kFractionBits);
}

}  // namespace brick::ui
