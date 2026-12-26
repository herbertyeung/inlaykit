#pragma once
#include <kit/Host.hpp>
#include <array>

struct Pattern
{
    explicit Pattern(kit::Host &);
    struct Sample
    {
        Rml::CallbackTexture texture;
        int side = 96;
    } target;
    std::array<Rml::CallbackTexture, 3> swatches;
};
