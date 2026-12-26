#pragma once
#include "Mesh.hpp"
#include <kit/Host.hpp>

struct Sculpture
{
    explicit Sculpture(kit::Host &);
    kit::Host::Stream target;
    std::array<Rml::CallbackTexture, 3> swatches;
    std::unique_ptr<mesh::Renderer> gpu;
    unsigned count = 0;
    void draw(kit::Host &, mesh::Pose pose, int material, bool ghost);
};
