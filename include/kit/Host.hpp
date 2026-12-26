#pragma once
#include "Components.hpp"
#include <SDL3/SDL.h>
#include <stdexcept>

namespace kit
{
struct FrameFailure : std::runtime_error
{
    using std::runtime_error::runtime_error;
};
struct FontFace
{
    std::string path;
    std::string family = "studio";
    Rml::Style::FontWeight weight = Rml::Style::FontWeight::Normal;
    bool fallback = false;
};
struct HostOptions
{
    std::string backend = "auto";
    bool benchmark = false;
    Rml::Vector2i preferred{1240, 780}, minimum{880, 620};
    float dpi = 0; // zero follows the current display
    std::vector<FontFace> fonts; // empty selects platform defaults
};
class Host
{
  public:
    explicit Host(const char *title, HostOptions options = {});
    Host(const char *title, const std::string &backend, bool benchmark,
         Rml::Vector2i preferred = {1240, 780});
    ~Host();
    Host(const Host &) = delete;
    Host &operator=(const Host &) = delete;
    Rml::Context &context() const;
    Rml::ElementDocument &loadDocument(const std::string &rml);
    SDL_Window *window() const;
    std::string driver() const;
    bool gl() const;
    SDL_GPUDevice *device() const;
    SDL_GPUCommandBuffer *commands() const;
    void resize();
    void previewDpi(float scale); // zero restores the system scale
    // Returns false if minimized. begin/end bracket all geometry submissions.
    bool begin(const char *gpuSnapshot = nullptr);
    void end(const char *glSnapshot = nullptr);
    void route(SDL_Event event);
    void capture(Rml::Element &owner, std::function<void(Point)> move, Rml::Element *coordinates = nullptr,
                 std::function<void(bool)> finish = {});
    void cancel();
    bool captured() const;
    bool composing() const;
    // Returns a render-manager-owned texture. The GL callback draws to a bound FBO.
    Rml::CallbackTexture target(int side, const std::function<void()> &drawGL);
    Rml::CallbackTexture rgba(int side, std::span<const unsigned char> pixels);
    // Allocate once per viewport. Upload between begin and end, ahead of Context::Render.
    struct Stream
    {
        Rml::CallbackTexture texture;
        Rml::TextureHandle native = 0;
        int side = 0;
    };
    Stream stream(int side, bool renderTarget = false);
    void upload(const Stream &, std::span<const unsigned char> rgba);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace kit
