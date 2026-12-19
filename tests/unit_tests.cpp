#include "asset_manager.hpp"
#include "mesh_data.hpp"

#include <array>
#include <chrono>
#include <fstream>
#include <iostream>

namespace
{
    using namespace Gorilla::Asset;

    struct TempDirectory
    {
        std::filesystem::path path = std::filesystem::temp_directory_path()
            / ("gorilla-asset-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        ~TempDirectory()
        {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    };

    bool cook_text(const std::filesystem::path& path, Bytes& bytes, std::string& error)
    {
        if (!read_bytes(path, bytes, error))
            return false;
        if (bytes.front() == '!')
        {
            error = "Invalid test asset";
            return false;
        }
        return true;
    }

    bool test_package()
    {
        TempDirectory directory;
        std::filesystem::create_directory(directory.path);
        std::ofstream(directory.path / "ok.txt") << "ok";
        AssetManager manager(directory.path);

        std::string error;
        const auto asset = manager.load("ok.txt", error);
        return asset && *asset == Bytes{'o', 'k'} && error.empty()
            && !manager.load("missing.txt", error) && !error.empty()
            && !manager.load("../not-an-asset.txt", error);
    }

    bool test_live()
    {
        TempDirectory directory;
        auto source = directory.path / "source";
        auto cooked = directory.path / "cooked";
        std::filesystem::create_directories(source);
        const auto file = source / "live.txt";
        std::ofstream(file) << "first";

        std::array<CookRecipe, 1> recipes{{{".txt", cook_text}}};
        AssetManager manager(cooked, source, recipes);
        std::string error;
        auto first = manager.load("live.txt", error);
        if (!first || *first != Bytes{'f', 'i', 'r', 's', 't'} || !error.empty())
            return false;

        std::ofstream(file) << "!";
        if (manager.load("live.txt", error) != first || error.empty())
            return false;

        std::ofstream(file) << "second";
        auto second = manager.load("live.txt", error);
        AssetManager packaged(cooked);
        const auto staged = packaged.load("live.txt", error);
        return second && second != first && staged && *staged == *second && error.empty();
    }

    bool test_mesh()
    {
        MeshData mesh;
        mesh.vertices = {{{0, 0, 0}, {0, 0, 1}, {0, 0}},
                         {{1, 0, 0}, {0, 0, 1}, {1, 0}},
                         {{0, 1, 0}, {0, 0, 1}, {0, 1}}};
        mesh.indices = {0, 1, 2};
        auto bytes = write_mesh(mesh);

        MeshData result;
        std::string error;
        if (!read_mesh(bytes, result, error) || result.indices != mesh.indices
            || result.vertices[1].position != mesh.vertices[1].position)
            return false;

        bytes.back() = 1;
        return !read_mesh(bytes, result, error);
    }
}

int main(int argc, char** argv)
{
    const std::string_view name = argc == 2 ? argv[1] : "";
    if ((name == "package" && test_package()) || (name == "live" && test_live())
        || (name == "mesh" && test_mesh()))
        return 0;

    std::cerr << "Failed asset test " << name << '\n';
    return 1;
}
