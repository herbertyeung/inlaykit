#include "Backend.hpp"
#include "RmlUi_Renderer_SDL_GPU.h"
#include <cstring>
#include <utility>

namespace kit::detail
{
namespace
{
class SdlGpu final : public Backend
{
    SDL_Window *window;
    SDL_GPUDevice *device = nullptr;
    SDL_GPUCommandBuffer *commands = nullptr;
    SDL_GPUTexture *swapchain = nullptr, *capture = nullptr;
    std::string snapshot;
    Uint32 width = 0, height = 0;
    bool claimed = false, drawing = false;
    std::unique_ptr<RenderInterface_SDL_GPU> gpuRenderer;

  public:
    explicit SdlGpu(SDL_Window *w) : window(w) {}
    void finishPending() override
    {
        if (drawing)
        {
            drawing = false;
            gpuRenderer->EndFrame();
        }
        // Once acquired, a swapchain texture must be submitted even on an exceptional exit.
        if (commands)
            SDL_SubmitGPUCommandBuffer(std::exchange(commands, nullptr));
        if (capture)
            SDL_ReleaseGPUTexture(device, std::exchange(capture, nullptr));
        swapchain = nullptr;
        snapshot.clear();
    }
    ~SdlGpu() override
    {
        finishPending();
        if (gpuRenderer)
            gpuRenderer->Shutdown();
        gpuRenderer.reset();
        if (claimed)
            SDL_ReleaseWindowFromGPUDevice(device, window);
        if (device)
            SDL_DestroyGPUDevice(device);
    }
    void open(const std::string &backend, bool benchmark)
    {
        device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL |
                                           SDL_GPU_SHADERFORMAT_MSL,
                                       false, backend == "auto" ? nullptr : backend.c_str());
        check(device != nullptr);
        check(SDL_ClaimWindowForGPUDevice(device, window));
        claimed = true;
        if (benchmark)
            check(SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                                                SDL_GPU_PRESENTMODE_IMMEDIATE));
        gpuRenderer = std::make_unique<StreamRenderer<RenderInterface_SDL_GPU>>(*this, device, window);
    }
    Rml::RenderInterface *renderer() const override { return gpuRenderer.get(); }
    SDL_GPUDevice *gpu() const override { return device; }
    SDL_GPUCommandBuffer *frame() const override { return commands; }
    std::string driver() const override
    {
        return std::string(SDL_GetGPUDeviceDriver(device)) + " / " +
               SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device), SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown");
    }
    bool begin(Rml::Vector2i, const char *gpuSnapshot) override
    {
        if (commands || capture)
            throw std::logic_error("Unfinished GPU frame");
        commands = SDL_AcquireGPUCommandBuffer(device);
        if (!commands)
            throw FrameFailure(SDL_GetError());
        SDL_GPUTexture *back = nullptr;
        Uint32 w, h;
        if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, window, &back, &w, &h))
        {
            std::string error = SDL_GetError();
            SDL_CancelGPUCommandBuffer(commands);
            commands = nullptr;
            throw FrameFailure(error);
        }
        if (!back)
        {
            if (!SDL_SubmitGPUCommandBuffer(std::exchange(commands, nullptr)))
                throw FrameFailure(SDL_GetError());
            return false;
        }
        if (gpuSnapshot)
        {
            swapchain = back;
            snapshot = gpuSnapshot;
            width = w;
            height = h;
            SDL_GPUTextureCreateInfo ci{};
            ci.format = SDL_GetGPUSwapchainTextureFormat(device, window);
            ci.width = w;
            ci.height = h;
            ci.num_levels = ci.layer_count_or_depth = 1;
            ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
            capture = SDL_CreateGPUTexture(device, &ci);
            check(capture != nullptr);
            back = capture;
        }
        SDL_GPUColorTargetInfo info{};
        info.texture = back;
        info.load_op = SDL_GPU_LOADOP_CLEAR;
        info.store_op = SDL_GPU_STOREOP_STORE;
        info.clear_color = {.08f, .1f, .12f, 1};
        auto *pass = SDL_BeginGPURenderPass(commands, &info, 1, nullptr);
        check(pass != nullptr);
        SDL_EndGPURenderPass(pass);
        gpuRenderer->BeginFrame(commands, back, w, h);
        drawing = true;
        return true;
    }
    void end(Rml::Vector2i, const char *) override
    {
        if (!drawing)
            throw std::logic_error("No active GPU frame");
        drawing = false;
        gpuRenderer->EndFrame();
        if (capture)
        {
            SDL_GPUBlitInfo blit{};
            blit.source = {capture, 0, 0, 0, 0, width, height};
            blit.destination = {swapchain, 0, 0, 0, 0, width, height};
            blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
            SDL_BlitGPUTexture(commands, &blit);
            Uint32 pitch = (width * 4 + 255) & ~255u;
            SDL_GPUTransferBufferCreateInfo ci{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, pitch * height, 0};
            auto *buffer = SDL_CreateGPUTransferBuffer(device, &ci);
            check(buffer != nullptr);
            auto release = [this](SDL_GPUTransferBuffer *b) { SDL_ReleaseGPUTransferBuffer(device, b); };
            std::unique_ptr<SDL_GPUTransferBuffer, decltype(release)> staging(buffer, release);
            SDL_GPUTextureRegion src{capture, 0, 0, 0, 0, 0, width, height, 1};
            SDL_GPUTextureTransferInfo dst{buffer, 0, pitch / 4, height};
            auto *pass = SDL_BeginGPUCopyPass(commands);
            check(pass != nullptr);
            SDL_DownloadFromGPUTexture(pass, &src, &dst);
            SDL_EndGPUCopyPass(pass);
            auto *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(std::exchange(commands, nullptr));
            check(fence != nullptr);
            const bool ready = SDL_WaitForGPUFences(device, true, &fence, 1);
            SDL_ReleaseGPUFence(device, fence);
            check(ready);
            auto *data = SDL_MapGPUTransferBuffer(device, buffer, false);
            check(data != nullptr);
            auto format = SDL_GetGPUSwapchainTextureFormat(device, window);
            auto *image =
                SDL_CreateSurfaceFrom(width, height,
                                      format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM ? SDL_PIXELFORMAT_BGRA32
                                                                                     : SDL_PIXELFORMAT_RGBA32,
                                      data, pitch);
            bool saved = image && SDL_SavePNG(image, snapshot.c_str());
            SDL_DestroySurface(image);
            SDL_UnmapGPUTransferBuffer(device, buffer);
            SDL_ReleaseGPUTexture(device, capture);
            capture = nullptr;
            swapchain = nullptr;
            snapshot.clear();
            check(saved);
        }
        else if (!SDL_SubmitGPUCommandBuffer(std::exchange(commands, nullptr)))
            throw FrameFailure(SDL_GetError());
    }
    Rml::TextureHandle allocate(int side, bool renderTarget) override
    {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | (renderTarget ? SDL_GPU_TEXTUREUSAGE_COLOR_TARGET : 0);
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        info.width = info.height = side;
        info.layer_count_or_depth = info.num_levels = 1;
        auto *texture = SDL_CreateGPUTexture(device, &info);
        check(texture != nullptr);
        return reinterpret_cast<Rml::TextureHandle>(texture);
    }
    void upload(const Host::Stream &stream, std::span<const unsigned char> rgba) override
    {
        if (!commands)
            throw std::logic_error("No active frame");
        SDL_GPUTransferBufferCreateInfo info{};
        info.size = Uint32(rgba.size());
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        auto *buffer = SDL_CreateGPUTransferBuffer(device, &info);
        check(buffer != nullptr);
        auto release = [&](SDL_GPUTransferBuffer *b) { SDL_ReleaseGPUTransferBuffer(device, b); };
        std::unique_ptr<SDL_GPUTransferBuffer, decltype(release)> staging(buffer, release);
        auto *mapped = SDL_MapGPUTransferBuffer(device, buffer, false);
        check(mapped != nullptr);
        std::memcpy(mapped, rgba.data(), rgba.size());
        SDL_UnmapGPUTransferBuffer(device, buffer);
        auto *copy = SDL_BeginGPUCopyPass(commands);
        check(copy != nullptr);
        SDL_GPUTextureTransferInfo src{};
        src.transfer_buffer = buffer;
        SDL_GPUTextureRegion dst{};
        dst.texture = reinterpret_cast<SDL_GPUTexture *>(stream.native);
        dst.w = dst.h = stream.side;
        dst.d = 1;
        SDL_UploadToGPUTexture(copy, &src, &dst, true);
        SDL_EndGPUCopyPass(copy);
    }
};
}
std::unique_ptr<Backend> makeGpu(SDL_Window *window, const std::string &driver, bool benchmark)
{
    auto result = std::make_unique<SdlGpu>(window);
    result->open(driver, benchmark);
    return result;
}
}
