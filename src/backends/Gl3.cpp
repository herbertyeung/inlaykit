#include "RmlUi_Include_GL3.h"
#include "RmlUi_Renderer_GL3.h"
#include "Backend.hpp"

namespace kit::detail
{
namespace
{
class Gl3 final : public Backend
{
    SDL_Window *window;
    SDL_GLContext gl = nullptr;
    bool drawing = false;
    std::unique_ptr<RenderInterface_GL3> glRenderer;

  public:
    explicit Gl3(SDL_Window *w) : window(w) {}
    ~Gl3() override
    {
        glRenderer.reset();
        if (gl)
        {
            RmlGL3::Shutdown();
            SDL_GL_DestroyContext(gl);
        }
    }
    void open(bool benchmark)
    {
        gl = SDL_GL_CreateContext(window);
        check(gl != nullptr);
        check(SDL_GL_SetSwapInterval(benchmark ? 0 : 1));
        Rml::String message;
        if (!RmlGL3::Initialize(&message))
            throw std::runtime_error(message);
        glRenderer = std::make_unique<StreamRenderer<RenderInterface_GL3>>(*this);
        if (!*glRenderer)
            throw std::runtime_error("GL3 pipeline initialization failed");
    }
    Rml::RenderInterface *renderer() const override { return glRenderer.get(); }
    std::string driver() const override
    {
        return std::string("GL / ") + reinterpret_cast<const char *>(glGetString(GL_RENDERER));
    }
    bool begin(Rml::Vector2i size, const char *) override
    {
        glRenderer->SetViewport(size.x, size.y);
        glRenderer->Clear();
        glRenderer->BeginFrame();
        drawing = true;
        return true;
    }
    void finishPending() override
    {
        if (std::exchange(drawing, false))
            glRenderer->EndFrame();
    }
    void end(Rml::Vector2i size, const char *glSnapshot) override
    {
        finishPending();
        if (glSnapshot)
        {
            auto [w, h] = size;
            std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> image(
                SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
            check(image != nullptr);
            glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, image->pixels);
            check(SDL_FlipSurface(image.get(), SDL_FLIP_VERTICAL));
            check(SDL_SavePNG(image.get(), glSnapshot));
        }
        if (glGetError() != GL_NO_ERROR)
            throw std::runtime_error("GL frame error");
        check(SDL_GL_SwapWindow(window));
    }
    Rml::TextureHandle allocate(int side, bool) override
    {
        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, side, side, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        return id;
    }
    void upload(const Host::Stream &stream, std::span<const unsigned char> rgba) override
    {
        glBindTexture(GL_TEXTURE_2D, GLuint(stream.native));
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, stream.side, stream.side, GL_RGBA, GL_UNSIGNED_BYTE,
                        rgba.data());
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    void draw(Rml::TextureHandle handle, const std::function<void()> &drawGL) override
    {
        GLint previousRead = 0, previousDraw = 0;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDraw);
        GLuint fbo = 0, texture = GLuint(handle);
        glGenFramebuffers(1, &fbo);
        if (!fbo)
            throw FrameFailure("Cannot create shared framebuffer");
        struct RestoreFramebuffer
        {
            GLint read, draw;
            GLuint id;
            ~RestoreFramebuffer()
            {
                glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(read));
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(draw));
                glDeleteFramebuffers(1, &id);
            }
        } restore{previousRead, previousDraw, fbo};
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Incomplete shared target");
        drawGL();
        if (glGetError() != GL_NO_ERROR)
            throw std::runtime_error("Scene draw failed");
    }
};
}
void configureGl()
{
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
}
std::unique_ptr<Backend> makeGl(SDL_Window *window, bool benchmark)
{
    auto result = std::make_unique<Gl3>(window);
    result->open(benchmark);
    return result;
}
}
