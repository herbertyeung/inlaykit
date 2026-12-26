#pragma once
#include <SDL3/SDL.h>
#include <array>
#include <memory>
#include <span>

namespace mesh
{
using Vec4 = std::array<float, 4>;
struct Vertex
{
    float x, y, z, u, v, weight;
    Vec4 color{1, 1, 1, 1};
};
struct Pose
{
    std::array<Vec4, 6> bones{
        {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
    Vec4 camera{1, 0, 1, 1}, offset{0, 0, 0, 1}, tint{1, 1, 1, 1};
};
struct SkinVertex
{
    float x, y, z, u, v;
    std::array<Uint8, 4> joints{};
    Vec4 weights{}, tint{1, 1, 1, 1};
};
struct SkinPalette
{
    // Three affine rows per joint, including the view/projection transform.
    static constexpr size_t capacity = 256;
    std::array<Vec4, 3 * capacity> rows{};
    SDL_FColor clear{};
};
struct Batch
{
    Pose pose;
    unsigned first, count;
    bool transparent;
};
void require(bool ok);
SDL_GPUTexture *colorTarget(SDL_GPUDevice *device, unsigned side, bool srgb = false);
class Renderer
{
  public:
    Renderer(SDL_GPUDevice *, unsigned side, std::span<const Vertex>, std::span<const Uint32>,
             unsigned textureSide, std::span<const Uint8> rgba);
    Renderer(SDL_GPUDevice *, unsigned side, std::span<const SkinVertex>, std::span<const Uint32>,
             unsigned textureSide, std::span<const Uint8> rgba);
    ~Renderer();
    // Caller owns the color target. Submit opaque batches first, then sorted translucent batches.
    void draw(SDL_GPUCommandBuffer *, SDL_GPUTexture *, std::span<const Batch>,
              const SkinPalette *palette = nullptr);
    size_t staticBytes() const;

  private:
    Renderer(SDL_GPUDevice *, unsigned, std::span<const std::byte>, std::span<const Uint32>, unsigned,
             std::span<const Uint8>, bool);
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace mesh
