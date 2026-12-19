#pragma once

#include "asset_manager.hpp"

#include <array>

namespace Gorilla::Asset
{
    struct MeshVertex
    {
        std::array<float, 3> position;
        std::array<float, 3> normal;
        std::array<float, 2> texcoord;
    };

    struct MeshData
    {
        std::vector<MeshVertex> vertices;
        std::vector<uint32_t> indices;
    };

    Bytes write_mesh(const MeshData& mesh);
    bool read_mesh(std::span<const uint8_t> bytes, MeshData& mesh, std::string& error);
}
