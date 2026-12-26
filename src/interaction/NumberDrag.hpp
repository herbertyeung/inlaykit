#pragma once
#include <cmath>

namespace kit::detail
{
// A modifier change only affects the distance travelled since the previous event.
struct NumberDrag
{
    float last = 0, units = 0;
    float advance(float distanceDp, float sensitivity)
    {
        const float steps = std::round(distanceDp / 3.f);
        units += (steps - last) * sensitivity;
        last = steps;
        return units;
    }
};
}
