#include "texture_data.hpp"

#include <cstring>

namespace Gorilla::Asset
{
    namespace
    {
        constexpr size_t header_size = 16;

        uint64_t texture_bytes(uint32_t width, uint32_t height, uint32_t layers)
        {
            if (!width || !height || width > 4096 || height > 4096
                || (layers != 1 && !(layers == 6 && width == height)))
                return 0;

            return uint64_t(width) * height * layers * 4;
        }
    }

    Bytes write_texture(const TextureView& texture)
    {
        const auto size = texture_bytes(texture.width, texture.height, texture.layers);
        if (!size || size != texture.rgba.size())
            return {};

        Bytes bytes{'G', 'T', 'X', '1'};
        bytes.reserve(header_size + size);
        for (auto word : {texture.width, texture.height, texture.layers})
        {
            for (int32_t shift = 0; shift < 32; shift += 8)
                bytes.push_back(static_cast<uint8_t>(word >> shift));
        }
        bytes.insert(bytes.end(), texture.rgba.begin(), texture.rgba.end());
        return bytes;
    }

    bool read_texture(std::span<const uint8_t> bytes, TextureView& texture, std::string& error)
    {
        if (bytes.size() < header_size || std::memcmp(bytes.data(), "GTX1", 4) != 0)
        {
            error = "Invalid cooked texture header";
            return false;
        }

        auto word = [&](size_t offset)
        {
            return uint32_t(bytes[offset]) | (uint32_t(bytes[offset + 1]) << 8)
                | (uint32_t(bytes[offset + 2]) << 16) | (uint32_t(bytes[offset + 3]) << 24);
        };
        TextureView view{word(4), word(8), word(12), bytes.subspan(header_size)};
        const auto size = texture_bytes(view.width, view.height, view.layers);
        if (!size || size != view.rgba.size())
        {
            error = "Invalid cooked texture dimensions";
            return false;
        }
        texture = view;
        return true;
    }
}
