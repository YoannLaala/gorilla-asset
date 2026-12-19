#pragma once

#include "asset_manager.hpp"

namespace Gorilla::Asset
{
    bool cook_glb(const std::filesystem::path& source, Bytes& output, std::string& error);
}
