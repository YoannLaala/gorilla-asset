#include "glb.hpp"

#include "mesh_data.hpp"

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#include <cmath>
#include <limits>

namespace Gorilla::Asset
{
    namespace
    {
        const cgltf_accessor* attribute(const cgltf_primitive& primitive, cgltf_attribute_type type)
        {
            for (size_t i = 0; i < primitive.attributes_count; ++i)
            {
                if (primitive.attributes[i].type == type && primitive.attributes[i].index == 0)
                    return primitive.attributes[i].data;
            }

            return nullptr;
        }

        bool append_primitive(const cgltf_node& node, const cgltf_primitive& primitive, MeshData& mesh)
        {
            const auto* positions = attribute(primitive, cgltf_attribute_type_position);
            const auto* normals = attribute(primitive, cgltf_attribute_type_normal);
            const auto* texcoords = attribute(primitive, cgltf_attribute_type_texcoord);
            if (primitive.type != cgltf_primitive_type_triangles || !positions || !normals || node.skin
                || primitive.has_draco_mesh_compression || positions->type != cgltf_type_vec3
                || normals->type != cgltf_type_vec3 || normals->count != positions->count
                || (texcoords && (texcoords->type != cgltf_type_vec2 || texcoords->count != positions->count))
                || positions->count > std::numeric_limits<uint32_t>::max() - mesh.vertices.size())
                return false;

            float transform[16];
            cgltf_node_transform_world(&node, transform);
            const std::array<float, 3> normal_x{
                transform[5] * transform[10] - transform[6] * transform[9],
                transform[6] * transform[8] - transform[4] * transform[10],
                transform[4] * transform[9] - transform[5] * transform[8]
            };
            const std::array<float, 3> normal_y{
                transform[9] * transform[2] - transform[10] * transform[1],
                transform[10] * transform[0] - transform[8] * transform[2],
                transform[8] * transform[1] - transform[9] * transform[0]
            };
            const std::array<float, 3> normal_z{
                transform[1] * transform[6] - transform[2] * transform[5],
                transform[2] * transform[4] - transform[0] * transform[6],
                transform[0] * transform[5] - transform[1] * transform[4]
            };
            const float determinant = transform[0] * normal_x[0]
                + transform[1] * normal_x[1] + transform[2] * normal_x[2];
            if (determinant == 0 || !std::isfinite(determinant))
                return false;

            const uint32_t first_vertex = static_cast<uint32_t>(mesh.vertices.size());
            for (size_t i = 0; i < positions->count; ++i)
            {
                MeshVertex vertex{};
                float position[3];
                float normal[3];
                if (!cgltf_accessor_read_float(positions, i, position, 3)
                    || !cgltf_accessor_read_float(normals, i, normal, 3)
                    || (texcoords && !cgltf_accessor_read_float(texcoords, i, vertex.texcoord.data(), 2)))
                    return false;

                float length_squared = 0;
                for (size_t axis = 0; axis < 3; ++axis)
                {
                    vertex.position[axis] = transform[axis] * position[0]
                        + transform[axis + 4] * position[1] + transform[axis + 8] * position[2] + transform[axis + 12];
                    vertex.normal[axis] = normal_x[axis] * normal[0] + normal_y[axis] * normal[1] + normal_z[axis] * normal[2];
                    length_squared += vertex.normal[axis] * vertex.normal[axis];
                }
                if (length_squared == 0 || !std::isfinite(length_squared))
                    return false;

                const float inverse_length = (determinant < 0 ? -1.0f : 1.0f) / std::sqrt(length_squared);
                for (auto& axis : vertex.normal)
                    axis *= inverse_length;
                mesh.vertices.push_back(vertex);
            }

            const size_t count = primitive.indices ? primitive.indices->count : positions->count;
            if (count == 0 || count % 3 != 0 || count > std::numeric_limits<uint32_t>::max() - mesh.indices.size())
                return false;

            for (size_t i = 0; i < count; i += 3)
            {
                uint32_t triangle[3];
                for (size_t j = 0; j < 3; ++j)
                {
                    const size_t index = primitive.indices ? cgltf_accessor_read_index(primitive.indices, i + j) : i + j;
                    if (index >= positions->count)
                        return false;
                    triangle[j] = first_vertex + static_cast<uint32_t>(index);
                }
                if (determinant < 0)
                    std::swap(triangle[1], triangle[2]);
                mesh.indices.insert(mesh.indices.end(), std::begin(triangle), std::end(triangle));
            }

            return true;
        }

        bool append_node(const cgltf_node& node, MeshData& mesh, size_t depth)
        {
            if (depth >= 128)
                return false;

            if (node.mesh)
            {
                for (size_t i = 0; i < node.mesh->primitives_count; ++i)
                {
                    if (!append_primitive(node, node.mesh->primitives[i], mesh))
                        return false;
                }
            }
            for (size_t i = 0; i < node.children_count; ++i)
            {
                if (!append_node(*node.children[i], mesh, depth + 1))
                    return false;
            }
            return true;
        }
    }

    bool cook_glb(const std::filesystem::path& source, Bytes& output, std::string& error)
    {
        Bytes input;
        if (!read_bytes(source, input, error))
            return false;

        cgltf_options options{};
        cgltf_data* parsed = nullptr;
        if (cgltf_parse(&options, input.data(), input.size(), &parsed) != cgltf_result_success)
        {
            error = "Invalid GLB " + source.string();
            return false;
        }

        const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(parsed, &cgltf_free);
        if (data->file_type != cgltf_file_type_glb || data->buffers_count != 1 || data->buffers[0].uri
            || cgltf_load_buffers(&options, data.get(), nullptr) != cgltf_result_success
            || cgltf_validate(data.get()) != cgltf_result_success)
        {
            error = "Expected a valid self-contained GLB " + source.string();
            return false;
        }

        MeshData mesh;
        const cgltf_scene* scene = data->scene;
        if (!scene && data->scenes_count != 0)
            scene = &data->scenes[0];
        if (scene)
        {
            for (size_t i = 0; i < scene->nodes_count; ++i)
            {
                if (!append_node(*scene->nodes[i], mesh, 0))
                {
                    error = "Unsupported static mesh geometry in " + source.string();
                    return false;
                }
            }
        }

        auto bytes = write_mesh(mesh);
        MeshData validated;
        if (!read_mesh(bytes, validated, error))
            return false;

        output = std::move(bytes);
        return true;
    }
}
