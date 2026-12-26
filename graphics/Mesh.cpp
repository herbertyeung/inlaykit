#include "Mesh.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>

namespace mesh
{
static_assert(sizeof(Pose) == 144);
void require(bool ok)
{
    if (!ok)
        throw std::runtime_error(SDL_GetError());
}
namespace
{
constexpr auto colorFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr auto depthFormat = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
SDL_GPUTexture *texture(SDL_GPUDevice *d, unsigned side, SDL_GPUTextureFormat format,
                        SDL_GPUTextureUsageFlags flags)
{
    SDL_GPUTextureCreateInfo info{};
    info.format = format;
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.usage = flags;
    info.width = info.height = side;
    info.num_levels = info.layer_count_or_depth = 1;
    auto t = SDL_CreateGPUTexture(d, &info);
    require(t != nullptr);
    return t;
}
SDL_GPUShader *shader(SDL_GPUDevice *device, bool vertex, bool skin)
{
    bool vk = SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_SPIRV;
    std::string path = std::string(SDL_GetBasePath()) + (skin ? "skin." : "mesh.") + (vertex ? "vs" : "ps") +
                       (vk ? ".spv" : ".dxil");
    SDL_GPUShaderCreateInfo info{};
    std::unique_ptr<void, decltype(&SDL_free)> data(SDL_LoadFile(path.c_str(), &info.code_size), SDL_free);
    require(data != nullptr);
    info.code = static_cast<Uint8 *>(data.get());
    info.format = vk ? SDL_GPU_SHADERFORMAT_SPIRV : SDL_GPU_SHADERFORMAT_DXIL;
    info.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.entrypoint = vertex ? "vs" : "ps";
    info.num_uniform_buffers = vertex ? 1 : 0;
    info.num_samplers = vertex ? 0 : 1;
    auto s = SDL_CreateGPUShader(device, &info);
    require(s != nullptr);
    return s;
}
} // namespace
SDL_GPUTexture *colorTarget(SDL_GPUDevice *d, unsigned side, bool srgb)
{
    return texture(d, side, srgb ? SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB : colorFormat,
                   SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
}
struct Renderer::Impl
{
    SDL_GPUDevice *d = nullptr;
    SDL_GPUTexture *depth = nullptr, *atlas = nullptr;
    SDL_GPUBuffer *vertices = nullptr, *indices = nullptr;
    SDL_GPUSampler *sampler = nullptr;
    SDL_GPUGraphicsPipeline *pipeline[2]{};
    Uint32 indexCount = 0;
    size_t bytes = 0;
    bool skin = false;
    ~Impl()
    {
        for (auto p : pipeline)
            if (p)
                SDL_ReleaseGPUGraphicsPipeline(d, p);
        if (sampler)
            SDL_ReleaseGPUSampler(d, sampler);
        if (vertices)
            SDL_ReleaseGPUBuffer(d, vertices);
        if (indices)
            SDL_ReleaseGPUBuffer(d, indices);
        if (depth)
            SDL_ReleaseGPUTexture(d, depth);
        if (atlas)
            SDL_ReleaseGPUTexture(d, atlas);
    }
    void pipelines()
    {
        auto freeShader = [this](SDL_GPUShader *s) { SDL_ReleaseGPUShader(d, s); };
        std::unique_ptr<SDL_GPUShader, decltype(freeShader)> vs(shader(d, true, skin), freeShader),
            ps(shader(d, false, skin), freeShader);
        SDL_GPUVertexBufferDescription layout{};
        layout.pitch = skin ? sizeof(SkinVertex) : sizeof(Vertex);
        SDL_GPUVertexAttribute attributes[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0},
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, u)},
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, offsetof(Vertex, weight)},
            {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Vertex, color)},
            {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(SkinVertex, tint)}};
        if (skin)
        {
            attributes[2] = {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(SkinVertex, joints)};
            attributes[3] = {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(SkinVertex, weights)};
        }
        SDL_GPUColorTargetDescription target{};
        target.format = skin ? SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB : colorFormat;
        auto &b = target.blend_state;
        b.src_alpha_blendfactor = b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        b.dst_alpha_blendfactor = b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        b.alpha_blend_op = b.color_blend_op = SDL_GPU_BLENDOP_ADD;
        SDL_GPUGraphicsPipelineCreateInfo p{};
        p.vertex_shader = vs.get();
        p.fragment_shader = ps.get();
        p.vertex_input_state = {&layout, 1, attributes, skin ? 5u : 4u};
        p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        p.target_info.color_target_descriptions = &target;
        p.target_info.num_color_targets = 1;
        p.target_info.has_depth_stencil_target = true;
        p.target_info.depth_stencil_format = depthFormat;
        p.depth_stencil_state.enable_depth_test = true;
        p.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
        p.rasterizer_state.enable_depth_clip = true;
        for (int i = 0; i < 2; ++i)
        {
            b.enable_blend = i == 1;
            p.rasterizer_state.cull_mode = skin && !i ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
            p.depth_stencil_state.enable_depth_write = i == 0;
            pipeline[i] = SDL_CreateGPUGraphicsPipeline(d, &p);
            require(pipeline[i] != nullptr);
        }
    }
};
Renderer::~Renderer() = default;
size_t Renderer::staticBytes() const
{
    return impl->bytes;
}
Renderer::Renderer(SDL_GPUDevice *device, unsigned side, std::span<const Vertex> v, std::span<const Uint32> i,
                   unsigned size, std::span<const Uint8> pixels)
    : Renderer(device, side, std::as_bytes(v), i, size, pixels, false)
{
}
Renderer::Renderer(SDL_GPUDevice *device, unsigned side, std::span<const SkinVertex> v,
                   std::span<const Uint32> i, unsigned size, std::span<const Uint8> pixels)
    : Renderer(device, side, std::as_bytes(v), i, size, pixels, true)
{
}
Renderer::Renderer(SDL_GPUDevice *device, unsigned side, std::span<const std::byte> v,
                   std::span<const Uint32> i, unsigned size, std::span<const Uint8> pixels, bool skin)
    : impl(std::make_unique<Impl>())
{
    if (!device || !side || side > 8192 || !size || size > 8192 || pixels.size() != size_t(size) * size * 4 ||
        v.empty() || i.empty() || i.size() % 3 || v.size_bytes() > 1u << 29 || i.size_bytes() > 1u << 29 ||
        *std::max_element(i.begin(), i.end()) >= v.size() / (skin ? sizeof(SkinVertex) : sizeof(Vertex)))
        throw std::invalid_argument("Invalid mesh data");
    auto &s = *impl;
    s.skin = skin;
    if (skin)
        for (size_t offset = 0; offset < v.size(); offset += sizeof(SkinVertex))
        {
            SkinVertex vertex;
            std::memcpy(&vertex, v.data() + offset, sizeof(vertex));
            float total = 0;
            for (size_t k = 0; k < 4; ++k)
            {
                if (!(vertex.weights[k] >= 0 && vertex.weights[k] <= 1))
                    throw std::invalid_argument("Skin influence out of range");
                total += vertex.weights[k];
            }
            if (std::abs(total - 1) > .0001f)
                throw std::invalid_argument("Skin weights must be normalized");
        }
    s.d = device;
    s.indexCount = Uint32(i.size());
    s.depth = texture(device, side, depthFormat, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
    s.atlas = texture(device, size, skin ? SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB : colorFormat,
                      SDL_GPU_TEXTUREUSAGE_SAMPLER);
    SDL_GPUSamplerCreateInfo sampler{};
    sampler.min_filter = sampler.mag_filter = SDL_GPU_FILTER_LINEAR;
    s.sampler = SDL_CreateGPUSampler(device, &sampler);
    require(s.sampler != nullptr);
    s.pipelines();
    Uint32 vb = Uint32(v.size_bytes()), ib = Uint32(i.size_bytes());
    SDL_GPUBufferCreateInfo vertexInfo{SDL_GPU_BUFFERUSAGE_VERTEX, vb, 0},
        indexInfo{SDL_GPU_BUFFERUSAGE_INDEX, ib, 0};
    s.vertices = SDL_CreateGPUBuffer(device, &vertexInfo);
    require(s.vertices != nullptr);
    s.indices = SDL_CreateGPUBuffer(device, &indexInfo);
    require(s.indices != nullptr);
    s.bytes = vb + ib + pixels.size();
    SDL_GPUTransferBufferCreateInfo info{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, Uint32(s.bytes), 0};
    auto freeStaging = [device](SDL_GPUTransferBuffer *b) { SDL_ReleaseGPUTransferBuffer(device, b); };
    std::unique_ptr<SDL_GPUTransferBuffer, decltype(freeStaging)> staging(
        SDL_CreateGPUTransferBuffer(device, &info), freeStaging);
    require(staging != nullptr);
    auto data = static_cast<Uint8 *>(SDL_MapGPUTransferBuffer(device, staging.get(), false));
    require(data != nullptr);
    std::memcpy(data, pixels.data(), pixels.size());
    std::memcpy(data + pixels.size(), v.data(), vb);
    std::memcpy(data + pixels.size() + vb, i.data(), ib);
    SDL_UnmapGPUTransferBuffer(device, staging.get());
    auto cmd = SDL_AcquireGPUCommandBuffer(device);
    require(cmd != nullptr);
    auto pass = SDL_BeginGPUCopyPass(cmd);
    if (!pass)
    {
        SDL_CancelGPUCommandBuffer(cmd);
        require(false);
    }
    SDL_GPUTextureTransferInfo src{};
    src.transfer_buffer = staging.get();
    SDL_GPUTextureRegion dst{};
    dst.texture = s.atlas;
    dst.w = dst.h = size;
    dst.d = 1;
    SDL_UploadToGPUTexture(pass, &src, &dst, false);
    SDL_GPUTransferBufferLocation from{staging.get(), Uint32(pixels.size())};
    SDL_GPUBufferRegion to{s.vertices, 0, vb};
    SDL_UploadToGPUBuffer(pass, &from, &to, false);
    from.offset += vb;
    to = {s.indices, 0, ib};
    SDL_UploadToGPUBuffer(pass, &from, &to, false);
    SDL_EndGPUCopyPass(pass);
    require(SDL_SubmitGPUCommandBuffer(cmd));
}
void Renderer::draw(SDL_GPUCommandBuffer *cmd, SDL_GPUTexture *target, std::span<const Batch> batches,
                    const SkinPalette *palette)
{
    auto &s = *impl;
    if (s.skin != (palette != nullptr))
        throw std::invalid_argument("Skin palette mismatch");
    bool transparent = false;
    for (auto &batch : batches)
    {
        float n = batch.pose.camera[3];
        if (!(n >= 1 && n <= 64 && std::floor(n) == n) || batch.count % 3 || batch.first > s.indexCount ||
            batch.count > s.indexCount - batch.first || (transparent && !batch.transparent))
            throw std::invalid_argument("Invalid draw order, range or grid");
        transparent = batch.transparent;
    }
    SDL_GPUColorTargetInfo color{};
    color.texture = target;
    if (palette)
        color.clear_color = palette->clear;
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = SDL_GPU_STOREOP_STORE;
    color.cycle = true;
    SDL_GPUDepthStencilTargetInfo z{};
    z.texture = s.depth;
    z.clear_depth = 1;
    z.load_op = SDL_GPU_LOADOP_CLEAR;
    z.store_op = SDL_GPU_STOREOP_DONT_CARE;
    z.cycle = true;
    auto pass = SDL_BeginGPURenderPass(cmd, &color, 1, &z);
    require(pass != nullptr);
    SDL_GPUBufferBinding vb{s.vertices, 0}, ib{s.indices, 0};
    SDL_GPUTextureSamplerBinding sampler{s.atlas, s.sampler};
    for (auto &batch : batches)
    {
        SDL_BindGPUGraphicsPipeline(pass, s.pipeline[batch.transparent]);
        SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
        SDL_BindGPUIndexBuffer(pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        SDL_BindGPUFragmentSamplers(pass, 0, &sampler, 1);
        if (palette)
            SDL_PushGPUVertexUniformData(cmd, 0, palette->rows.data(), sizeof(palette->rows));
        else
            SDL_PushGPUVertexUniformData(cmd, 0, &batch.pose, sizeof(Pose));
        auto n = palette ? 1u : Uint32(batch.pose.camera[3]);
        SDL_DrawGPUIndexedPrimitives(pass, batch.count, n * n, batch.first, 0, 0);
    }
    SDL_EndGPURenderPass(pass);
}
} // namespace mesh
