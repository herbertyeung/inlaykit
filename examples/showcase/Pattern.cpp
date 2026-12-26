#include "Pattern.hpp"
#include <cmath>

Pattern::Pattern(kit::Host &host)
{
    constexpr unsigned char colors[][3] = {{44, 211, 189}, {255, 161, 69}, {189, 125, 244}};
    const int n = target.side;
    std::vector<unsigned char> pixels(n * n * 4);
    for (int i = 0; i < 4; ++i)
    {
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
            {
                auto *pixel = pixels.data() + 4 * (y * n + x);
                const float r = std::hypot(x - n * .5f, y - n * .5f);
                const float intensity = .75f + .25f * std::cos(.32f * r);
                const int tone = i == 3 ? int(r / 7) % 3 : i;
                pixel[3] = r < n * .49f ? 255 : 0;
                for (int k = 0; k < 3; ++k)
                    pixel[k] = pixel[3] ? static_cast<unsigned char>(colors[tone][k] * intensity) : 0;
            }
        (i == 3 ? target.texture : swatches[i]) = host.rgba(n, pixels);
    }
}
