#pragma once

#include "asset_manager.hpp"

namespace Gorilla::Asset
{
    bool cook_texture(const std::filesystem::path& source, Bytes& output, std::string& error);
    bool cook_cubemap(const std::filesystem::path& source, Bytes& output, std::string& error);
    bool cubemap_faces(const std::filesystem::path& source,
                       std::vector<std::filesystem::path>& faces, std::string& error);
}
