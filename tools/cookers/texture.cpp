#include "texture.hpp"

#include "texture_data.hpp"

#define STBI_MAX_DIMENSIONS 4096
#define STBI_NO_STDIO
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <algorithm>
#include <fstream>

namespace Gorilla::Asset
{
    namespace
    {
        using Pixels = std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>;

        Pixels decode(const std::filesystem::path& source, int32_t& width, int32_t& height, std::string& error)
        {
            Bytes input;
            if (!read_bytes(source, input, error))
                return Pixels(nullptr, &stbi_image_free);

            int32_t channels = 0;
            auto pixels = Pixels(stbi_load_from_memory(input.data(), static_cast<int32_t>(input.size()),
                &width, &height, &channels, 4), &stbi_image_free);
            if (!pixels)
                error = "Could not decode texture " + source.string();
            return pixels;
        }
    }

    bool cook_texture(const std::filesystem::path& source, Bytes& output, std::string& error)
    {
        int32_t width = 0;
        int32_t height = 0;
        auto pixels = decode(source, width, height, error);
        if (!pixels)
            return false;

        output = write_texture({uint32_t(width), uint32_t(height), 1,
            {pixels.get(), size_t(width) * height * 4}});
        return !output.empty();
    }

    bool cubemap_faces(const std::filesystem::path& source,
                       std::vector<std::filesystem::path>& faces, std::string& error)
    {
        std::ifstream file(source);
        std::string line;
        while (std::getline(file, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.empty())
                continue;

            std::filesystem::path path(line);
            if (path.has_root_path() || std::any_of(path.begin(), path.end(), [](const auto& part)
                {
                    return part == "." || part == "..";
                }))
            {
                error = "Cubemap faces must be relative to the list";
                return false;
            }

            faces.push_back(std::move(path));
        }
        if (faces.size() != 6)
        {
            error = "Expected six cubemap faces in " + source.string();
            return false;
        }
        return true;
    }

    bool cook_cubemap(const std::filesystem::path& source, Bytes& output, std::string& error)
    {
        std::vector<std::filesystem::path> faces;
        if (!cubemap_faces(source, faces, error))
            return false;

        uint32_t size = 0;
        Bytes bytes;
        for (const auto& face : faces)
        {
            int32_t width = 0;
            int32_t height = 0;
            auto pixels = decode(source.parent_path() / face, width, height, error);
            if (!pixels)
                return false;

            if (width != height || (size && uint32_t(width) != size))
            {
                error = "Cubemap faces must be square and have equal dimensions";
                return false;
            }
            size = uint32_t(width);
            const size_t count = size_t(size) * size * 4;
            bytes.reserve(count * 6);
            bytes.insert(bytes.end(), pixels.get(), pixels.get() + count);
        }
        output = write_texture({size, size, 6, bytes});
        return !output.empty();
    }
}
