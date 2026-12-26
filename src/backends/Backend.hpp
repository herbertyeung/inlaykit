#pragma once
#include <kit/Host.hpp>
#include <unordered_set>
#include <utility>

namespace kit::detail
{
inline void check(bool ok)
{
    if (!ok)
        throw std::runtime_error(SDL_GetError());
}

// Owned by Host. The Rml context and its callback textures die before the backend.
class Backend
{
    using Handles = std::unordered_set<Rml::TextureHandle>;
    Handles liveStreams;

  protected:
    // ReleaseTextures invalidates Rml's cache, not the backing stores still in use
    // by viewport producers. Only the lifetime of the callback owns these handles.
    template <typename Renderer>
    class StreamRenderer final : public Renderer
    {
        const Handles &streams;
      public:
        template <typename... Args>
        explicit StreamRenderer(const Backend &owner, Args &&...args)
            : Renderer(std::forward<Args>(args)...), streams(owner.liveStreams) {}
        void ReleaseTexture(Rml::TextureHandle id) override
        {
            if (!streams.contains(id))
                Renderer::ReleaseTexture(id);
        }
    };

  public:
    struct StreamLease
    {
        Backend &owner;
        Rml::TextureHandle id = 0;
        explicit StreamLease(Backend &backend) : owner(backend) {}
        ~StreamLease()
        {
            if (id)
            {
                owner.liveStreams.erase(id);
                owner.renderer()->ReleaseTexture(id);
            }
        }
    };
    std::shared_ptr<const StreamLease> makeStream(int side, bool target)
    {
        auto lease = std::make_shared<StreamLease>(*this);
        lease->id = allocate(side, target);
        if (!lease->id)
            throw FrameFailure("Stream texture allocation failed");
        liveStreams.insert(lease->id);
        return lease;
    }
    virtual ~Backend() = default;
    virtual Rml::RenderInterface *renderer() const = 0;
    virtual std::string driver() const = 0;
    virtual bool begin(Rml::Vector2i size, const char *snapshot) = 0;
    virtual void end(Rml::Vector2i size, const char *snapshot) = 0;
    virtual void finishPending() {}
    virtual Rml::TextureHandle allocate(int side, bool target) = 0;
    virtual void upload(const Host::Stream &, std::span<const unsigned char>) = 0;
    virtual SDL_GPUDevice *gpu() const { return nullptr; }
    virtual SDL_GPUCommandBuffer *frame() const { return nullptr; }
    virtual void draw(Rml::TextureHandle, const std::function<void()> &)
    {
        throw std::logic_error("Requires GL target");
    }
};
std::unique_ptr<Backend> makeGpu(SDL_Window *, const std::string &, bool benchmark);
#ifdef KIT_GL3
void configureGl();
std::unique_ptr<Backend> makeGl(SDL_Window *, bool benchmark);
#endif
}
