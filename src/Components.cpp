#include <RmlUi/Core/ComputedValues.h>
#include <algorithm>
#include <cmath>
#include <kit/Components.hpp>
#include <stdexcept>

namespace kit
{

Point Canvas::relative(Point screen)
{
    auto s = size();
    auto p = screen - GetAbsoluteOffset();
    return {std::clamp(p.x / std::max(1.f, s.x), 0.f, 1.f), std::clamp(p.y / std::max(1.f, s.y), 0.f, 1.f)};
}

void Canvas::quad(Point a, Point b, Point c, Point d, Color color, bool flip)
{
    const int i = int(mesh.vertices.size());
    float v = flip ? 1.f : 0.f;
    mesh.vertices.insert(
        mesh.vertices.end(),
        {{a, color, {0, v}}, {b, color, {1, v}}, {c, color, {1, 1 - v}}, {d, color, {0, 1 - v}}});
    mesh.indices.insert(mesh.indices.end(), {i, i + 1, i + 2, i, i + 2, i + 3});
}
void Canvas::line(Point a, Point b, float width, Color color)
{
    Point d = b - a;
    float length = d.Magnitude();
    if (length < .001f || width <= 0)
        return;
    Point unit = Point{-d.y, d.x} / length;
    Point n = unit * std::max(0.f, (width - 1) * .5f);
    Point outer = unit * ((width + 1) * .5f);
    if (width < 1)
        color = color * width;
    quad(a - n, b - n, b + n, a + n, color);
    // Feather one physical pixel on each side, including on SDL_GPU without MSAA.
    auto base = mesh.vertices.size();
    quad(a - outer, b - outer, b - n, a - n, color);
    quad(a + n, b + n, b + outer, a + outer, color);
    for (int i : {0, 1, 6, 7})
        mesh.vertices[base + i].colour = {0, 0, 0, 0};
}
void Canvas::rect(float x, float y, float w, float h, Color color)
{
    quad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, color);
}
void Canvas::diamond(Point p, float r, Color color)
{
    quad({p.x, p.y - r}, {p.x + r, p.y}, {p.x, p.y + r}, {p.x - r, p.y}, color);
}
void Canvas::image(Rml::Texture texture, Point p, Point s, bool flip)
{
    flush();
    quad(p, {p.x + s.x, p.y}, p + s, {p.x, p.y + s.y}, {255, 255, 255, 255}, flip);
    flush(texture);
}
void Canvas::flush(Rml::Texture texture)
{
    if (mesh.indices.empty())
        return;
    const float opacity = GetComputedValues().opacity();
    if (opacity < 1)
        for (auto &v : mesh.vertices)
            v.colour = v.colour * opacity;
    auto geo = GetRenderManager()->MakeGeometry(std::move(mesh));
    geo.Render(GetAbsoluteOffset(), texture);
    mesh = geo.Release();
    mesh.vertices.clear();
    mesh.indices.clear();
}
void Canvas::OnRender()
{
    if (!paint || (frameError && *frameError) || size().x <= 0 || size().y <= 0)
        return;
    auto &rm = *GetRenderManager();
    auto old = rm.GetScissorRegion();
    auto clip = Rml::Rectanglei::FromPositionSize(Rml::Vector2i(GetAbsoluteOffset()), Rml::Vector2i(size()))
                    .IntersectIfValid(old)
                    .Intersect(Rml::Rectanglei::FromSize(rm.GetViewport()));
    if (!clip.Width() || !clip.Height())
        return;
    rm.SetScissorRegion(clip);
    auto restore = [&] {
        if (old.Valid())
            rm.SetScissorRegion(old);
        else
            rm.DisableScissorRegion();
    };
    try
    {
        paint(*this);
        flush();
    }
    catch (...)
    {
        mesh = {};
        restore();
        if (!frameError)
            throw;
        // Let RmlUi finish the document's layer stack before Host rethrows.
        *frameError = std::current_exception();
        return;
    }
    restore();
}
void Timeline::paint(Canvas &c, const Palette &p, std::span<const float> keys) const
{
    auto [w, h] = c.size();
    for (int i = 0; i <= 60; ++i)
        c.rect(w * i / 60.f, 0, 1, i % 5 ? 6.f : h, p.grid);
    c.rect(0, h * .48f, w, 2, p.muted);
    for (float t : keys)
        c.diamond({w * t, h * .48f}, 5, p.accent);
    c.rect(w * phase - 1, 0, 2, h, p.cursor);
    c.diamond({w * phase, 4}, 7, p.cursor);
}
float Curve::sample(float t) const
{
    // Piecewise cubic ease through the draggable point; endpoints are fixed.
    float x = std::clamp(control.x, .01f, .99f);
    bool left = t < x;
    float u = left ? t / x : (t - x) / (1 - x);
    return std::lerp(left ? 0.f : control.y, left ? control.y : 1.f, u * u * (3 - 2 * u));
}
void Curve::paint(Canvas &c, const Palette &p, float phase) const
{
    auto [w, h] = c.size();
    for (int i = 1; i < 12; ++i)
        c.rect(i * w / 12, 0, 1, h, p.grid);
    for (int i = 1; i < 5; ++i)
        c.rect(0, i * h / 5, w, 1, p.grid);
    Point last{0, h};
    for (int i = 1; i <= 128; ++i)
    {
        Point next{w * i / 128, h * (1 - sample(i / 128.f))};
        c.line(last, next, 2, p.accent);
        last = next;
    }
    c.diamond({w * control.x, h * (1 - control.y)}, 7, p.accent);
    c.rect(w * phase, 0, 1, h, p.cursor);
    c.diamond({w * phase, h * (1 - sample(phase))}, 4, p.cursor);
}

} // namespace kit
