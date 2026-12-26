#include "Sculpture.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
using V = std::array<float, 3>;
V path(float t)
{
    return {.226f * (std::sin(t) + 2 * std::sin(2 * t)), .226f * (std::cos(t) - 2 * std::cos(2 * t)),
            -.245f * std::sin(3 * t)};
}
V cross(V a, V b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
V normalized(V a)
{
    float length = std::hypot(a[0], a[1], a[2]);
    for (auto &v : a)
        v /= length;
    return a;
}
constexpr mesh::Vec4 finishes[] = {{.26f, .93f, .85f, 1}, {1, .61f, .22f, 1}, {.81f, .52f, 1, 1}};
} // namespace
Sculpture::Sculpture(kit::Host &host) : target(host.stream(768, true))
{
    constexpr unsigned rings = 192, sides = 24;
    constexpr float turn = 2 * std::numbers::pi_v<float>;
    std::vector<mesh::Vertex> vertices;
    std::vector<Uint32> indices;
    for (unsigned i = 0; i <= rings; ++i)
    {
        float t = turn * i / rings;
        auto p = path(t), a = path(t + .001f), b = path(t - .001f);
        auto tangent = normalized({a[0] - b[0], a[1] - b[1], a[2] - b[2]});
        auto x = normalized(cross(tangent, {0, 0, 1})), y = cross(tangent, x);
        for (unsigned j = 0; j <= sides; ++j)
        {
            float angle = turn * j / sides;
            V pos = p, n{};
            for (int k = 0; k < 3; ++k)
            {
                n[k] = x[k] * std::cos(angle) + y[k] * std::sin(angle);
                pos[k] += .135f * n[k];
            }
            float light = .23f + .72f * std::max(0.f, -.4f * n[0] + .67f * n[1] - .59f * n[2]);
            float highlight = .45f * std::pow(std::max(0.f, -.2f * n[0] + .36f * n[1] - .91f * n[2]), 18.f);
            float c = light + highlight;
            vertices.push_back({pos[0],
                                pos[1],
                                pos[2],
                                float(i) / 8,
                                float(j) / sides,
                                std::clamp(p[1] * 1.5f + .55f, 0.f, 1.f),
                                {c, c, c, 1}});
            if (i < rings && j < sides)
            {
                unsigned k = i * (sides + 1) + j, l = k + sides + 1;
                indices.insert(indices.end(), {k, k + 1, l, l, k + 1, l + 1});
            }
        }
    }
    std::vector<Uint8> pixels(64 * 64 * 4, 255);
    for (int i = 0; i < 4096; ++i)
        for (int k = 0; k < 3; ++k)
            pixels[4 * i + k] = (i % 64 < 3) ? 130 : (i / 64 % 16 == 0 ? 215 : 255);
    gpu = std::make_unique<mesh::Renderer>(host.device(), target.side, vertices, indices, 64, pixels);
    count = unsigned(indices.size());
    for (int i = 0; i < 3; ++i)
    {
        for (int p = 0; p < 4096; ++p)
            for (int k = 0; k < 3; ++k)
                pixels[p * 4 + k] = Uint8(finishes[i][k] * (155 + 100 * std::sin((p % 64 + p / 64) * .025f)));
        swatches[i] = host.rgba(64, pixels);
    }
}
void Sculpture::draw(kit::Host &h, mesh::Pose pose, int material, bool ghost)
{
    pose.tint = finishes[material];
    mesh::Batch base{pose, 0, count, false};
    pose.tint = {.57f, .74f, 1, 1};
    pose.camera[0] *= 1.13f;
    pose.offset[3] = .17f;
    pose.offset[2] -= .06f;
    mesh::Batch batches[]{base, {pose, 0, count, true}};
    gpu->draw(h.commands(), reinterpret_cast<SDL_GPUTexture *>(target.native), {batches, ghost ? 2u : 1u});
}
