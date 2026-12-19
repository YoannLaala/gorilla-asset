#include "mesh_data.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>

namespace Gorilla::Asset
{
    namespace
    {
        constexpr uint32_t mesh_version = 1;
        constexpr size_t header_size = 16;
        constexpr size_t vertex_size = 8 * sizeof(uint32_t);

        void append_uint(Bytes& bytes, uint32_t value)
        {
            for (int32_t shift = 0; shift < 32; shift += 8)
                bytes.push_back(static_cast<uint8_t>(value >> shift));
        }

        uint32_t read_uint(const uint8_t*& data)
        {
            uint32_t result = 0;
            for (int32_t shift = 0; shift < 32; shift += 8)
                result |= static_cast<uint32_t>(*data++) << shift;
            return result;
        }

        template<size_t N>
        bool read_floats(const uint8_t*& data, std::array<float, N>& values)
        {
            for (auto& value : values)
            {
                value = std::bit_cast<float>(read_uint(data));
                if (!std::isfinite(value))
                    return false;
            }
            return true;
        }
    }

    Bytes write_mesh(const MeshData& mesh)
    {
        if (mesh.vertices.size() > std::numeric_limits<uint32_t>::max()
            || mesh.indices.size() > std::numeric_limits<uint32_t>::max())
            return {};

        Bytes bytes;
        bytes.reserve(header_size + mesh.vertices.size() * vertex_size + mesh.indices.size() * sizeof(uint32_t));
        bytes.insert(bytes.end(), {'G', 'M', 'E', 'S'});
        append_uint(bytes, mesh_version);
        append_uint(bytes, static_cast<uint32_t>(mesh.vertices.size()));
        append_uint(bytes, static_cast<uint32_t>(mesh.indices.size()));
        for (const auto& vertex : mesh.vertices)
        {
            for (float value : vertex.position)
                append_uint(bytes, std::bit_cast<uint32_t>(value));
            for (float value : vertex.normal)
                append_uint(bytes, std::bit_cast<uint32_t>(value));
            for (float value : vertex.texcoord)
                append_uint(bytes, std::bit_cast<uint32_t>(value));
        }
        for (auto index : mesh.indices)
            append_uint(bytes, index);
        return bytes;
    }

    bool read_mesh(std::span<const uint8_t> bytes, MeshData& mesh, std::string& error)
    {
        if (bytes.size() < header_size || std::memcmp(bytes.data(), "GMES", 4) != 0)
        {
            error = "Invalid cooked mesh header";
            return false;
        }

        const uint8_t* data = bytes.data() + 4;
        const uint32_t version = read_uint(data);
        const uint32_t vertices = read_uint(data);
        const uint32_t indices = read_uint(data);
        const uint64_t size = header_size + uint64_t(vertices) * vertex_size + uint64_t(indices) * sizeof(uint32_t);
        if (version != mesh_version || size != bytes.size() || vertices == 0 || indices == 0 || indices % 3 != 0)
        {
            error = "Invalid cooked mesh size, topology, or version";
            return false;
        }

        MeshData result;
        result.vertices.resize(vertices);
        result.indices.resize(indices);
        for (auto& vertex : result.vertices)
        {
            if (!read_floats(data, vertex.position) || !read_floats(data, vertex.normal)
                || !read_floats(data, vertex.texcoord))
            {
                error = "Non-finite cooked mesh vertex";
                return false;
            }
        }
        for (auto& index : result.indices)
        {
            index = read_uint(data);
            if (index >= vertices)
            {
                error = "Cooked mesh index is out of bounds";
                return false;
            }
        }
        mesh = std::move(result);
        return true;
    }
}
