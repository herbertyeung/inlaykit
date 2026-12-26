#include "Mesh.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace mesh;
namespace
{
void check(bool pass, const char *msg)
{
    if (!pass)
        throw std::runtime_error(msg);
}
void verify(SDL_GPUDevice *d)
{
    constexpr unsigned side = 64;
    std::vector<Vertex> vertices{{-.5f, -.5f, 0, .25f, .25f, .5f},
                                 {.5f, -.5f, 0, .75f, .25f, .5f},
                                 {.5f, .5f, 0, .75f, .75f, .5f},
                                 {-.5f, .5f, 0, .25f, .75f, .5f}};
    Uint32 indices[]{0, 1, 2, 0, 2, 3};
    Uint8 tex[]{255, 255, 255, 255, 64, 64, 64, 255, 255, 255, 255, 255, 64, 64, 64, 255};
    Renderer renderer(d, side, vertices, indices, 2, tex);
    auto freeTarget = [d](SDL_GPUTexture *p) { SDL_ReleaseGPUTexture(d, p); };
    std::unique_ptr<SDL_GPUTexture, decltype(freeTarget)> target(colorTarget(d, side), freeTarget);
    SDL_GPUTransferBufferCreateInfo info{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, side * side * 4, 0};
    auto freeBuffer = [d](SDL_GPUTransferBuffer *b) { SDL_ReleaseGPUTransferBuffer(d, b); };
    std::unique_ptr<SDL_GPUTransferBuffer, decltype(freeBuffer)> buffer(SDL_CreateGPUTransferBuffer(d, &info),
                                                                        freeBuffer);
    require(buffer != nullptr);
    Batch front{{}, 0, 6, false}, back = front, film = front;
    front.pose.tint = {1, 0, 0, 1};
    back.pose.tint = {0, 1, 0, 1};
    back.pose.offset[2] = .2f;
    film.pose.tint = {0, 0, 1, .5f};
    film.transparent = true;
    film.pose.offset[2] = -.2f;
    std::array batches{front, back, film};
    for (int step = 0; step < 2; ++step)
    {
        for (auto &b : batches)
            b.pose.bones[3][3] = step * .75f;
        auto cmd = SDL_AcquireGPUCommandBuffer(d);
        require(cmd != nullptr);
        renderer.draw(cmd, target.get(), batches);
        auto copy = SDL_BeginGPUCopyPass(cmd);
        require(copy != nullptr);
        SDL_GPUTextureRegion src{};
        src.texture = target.get();
        src.w = src.h = side;
        src.d = 1;
        SDL_GPUTextureTransferInfo dst{};
        dst.transfer_buffer = buffer.get();
        SDL_DownloadFromGPUTexture(copy, &src, &dst);
        SDL_EndGPUCopyPass(copy);
        auto fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
        require(fence != nullptr);
        bool waited = SDL_WaitForGPUFences(d, true, &fence, 1);
        SDL_ReleaseGPUFence(d, fence);
        require(waited);
        auto bytes = static_cast<Uint8 *>(SDL_MapGPUTransferBuffer(d, buffer.get(), false));
        require(bytes != nullptr);
        std::vector<Uint8> pixels(bytes, bytes + info.size);
        SDL_UnmapGPUTransferBuffer(d, buffer.get());
        auto p = [&](int x) { return &pixels[4 * (side * 32 + x)]; };
        int left = 0, right = 0;
        while (left < 64 && p(left)[3] == 0)
            ++left;
        while (right < 64 && p(63 - right)[3] == 0)
            ++right;
        check(left == 16 + 12 * step && right == 16 - 12 * step, "Weighted vertex displacement");
        auto a = p(left), b = p(left + 31);
        std::cout << "left=" << left << " rgba=" << +a[0] << ',' << +a[1] << ',' << +a[2] << ',' << +a[3]
                  << " endRed=" << +b[0] << '\n';
        check(a[0] > 115 && a[0] < 135 && a[1] < 2 && a[2] > 115 && a[2] < 135 && a[3] == 255,
              "Depth / source-over");
        check(b[0] >= 30 && b[0] < 42, "Texture contrast");
    }
}
} // namespace
int main(int argc, char **argv)
try
{
    require(SDL_Init(SDL_INIT_VIDEO));
    struct Quit
    {
        ~Quit()
        {
            SDL_Quit();
        }
    } quit;
    std::unique_ptr<SDL_GPUDevice, decltype(&SDL_DestroyGPUDevice)> device(
        SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_SPIRV, false,
                            argc > 1 ? argv[1] : nullptr),
        SDL_DestroyGPUDevice);
    require(device != nullptr);
    verify(device.get());
    std::cout << "PASS " << SDL_GetGPUDeviceDriver(device.get())
              << ": indexed mesh, texture, depth, alpha, two joints\n";
    return 0;
}
catch (const std::exception &e)
{
    std::cerr << e.what() << '\n';
    return 1;
}
