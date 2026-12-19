#pragma once

#include "asset_manager.hpp"

namespace Gorilla::Asset
{
    struct TextureView
    {
        uint32_t width;
        uint32_t height;
        uint32_t layers;
        std::span<const uint8_t> rgba;
    };

    Bytes write_texture(const TextureView& texture);
    bool read_texture(std::span<const uint8_t> bytes, TextureView& texture, std::string& error);
}
