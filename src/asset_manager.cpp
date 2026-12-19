#include "asset_manager.hpp"

#include <algorithm>
#include <atomic>
#include <fstream>
#include <stdexcept>

namespace Gorilla::Asset
{
    namespace
    {
        bool relative_asset_path(const std::filesystem::path& path)
        {
            return !path.empty() && !path.has_root_path() && path.has_filename()
                && std::none_of(path.begin(), path.end(), [](const auto& part)
                {
                    return part == "." || part == "..";
                });
        }

        bool write_cooked(const std::filesystem::path& path, const Bytes& bytes, std::string& error)
        {
            std::error_code code;
            std::filesystem::create_directories(path.parent_path(), code);
            if (code)
            {
                error = code.message();
                return false;
            }

            static std::atomic<uint64_t> sequence{0};
            auto temporary = path;
            temporary += ".tmp." + std::to_string(sequence.fetch_add(1, std::memory_order_relaxed))
                + "." + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
            {
                std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
                stream.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
                stream.close();
                if (!stream)
                {
                    std::filesystem::remove(temporary, code);
                    error = "Could not write " + path.string();
                    return false;
                }
            }

            std::filesystem::rename(temporary, path, code);
            if (code)
            {
                error = code.message();
                std::filesystem::remove(temporary, code);
                return false;
            }

            return true;
        }
    }

    bool read_bytes(const std::filesystem::path& path, Bytes& bytes, std::string& error)
    {
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        const auto size = stream.tellg();
        if (size <= 0 || size > 512 * 1024 * 1024)
        {
            error = "Could not read asset " + path.string();
            return false;
        }

        Bytes buffer(static_cast<size_t>(size));
        stream.seekg(0);
        if (!stream.read(reinterpret_cast<char*>(buffer.data()), size))
        {
            error = "Could not read complete asset " + path.string();
            return false;
        }

        bytes = std::move(buffer);
        return true;
    }

    bool copy_asset(const std::filesystem::path& path, Bytes& bytes, std::string& error)
    {
        return read_bytes(path, bytes, error);
    }

    AssetManager::AssetManager(std::filesystem::path cooked_root)
        : m_cooked_root(std::move(cooked_root))
    {
    }

    AssetManager::AssetManager(std::filesystem::path cooked_root, std::filesystem::path source_root,
                               std::span<const CookRecipe> recipes)
        : m_cooked_root(std::move(cooked_root))
        , m_source_root(std::move(source_root))
        , m_recipes(recipes.begin(), recipes.end())
    {
        if (!m_source_root.empty() && std::filesystem::weakly_canonical(m_cooked_root)
            == std::filesystem::weakly_canonical(m_source_root))
            throw std::invalid_argument("Source and cooked asset roots must differ");
    }

    AssetHandle AssetManager::load(const std::filesystem::path& id, std::string& error,
                                   std::span<const std::filesystem::path> dependencies)
    {
        error.clear();
        if (!relative_asset_path(id))
        {
            error = "Expected an asset path relative to the asset root";
            return {};
        }

        std::lock_guard lock(m_mutex);
        auto& entry = m_entries[id.generic_string()];
        const auto output = m_cooked_root / id;
        if (!m_source_root.empty())
            return load_live(entry, id, output, error, dependencies);

        if (!entry.asset)
        {
            auto bytes = std::make_shared<Bytes>();
            if (read_bytes(output, *bytes, error))
                entry.asset = std::move(bytes);
        }

        return entry.asset;
    }

    AssetHandle AssetManager::load_live(Entry& entry, const std::filesystem::path& id,
                                        const std::filesystem::path& output, std::string& error,
                                        std::span<const std::filesystem::path> dependencies)
    {
        const auto extension = id.extension().string();
        const auto recipe = std::find_if(m_recipes.begin(), m_recipes.end(), [&](const CookRecipe& candidate)
        {
            return candidate.extension == extension;
        });
        if (recipe == m_recipes.end())
        {
            error = "No cooker for " + id.string();
            return entry.asset;
        }

        std::vector<std::filesystem::path> discovered;
        if (recipe->prerequisites && !recipe->prerequisites(m_source_root / id, discovered, error))
            return entry.asset;

        auto collect_stamps = [&](std::vector<Stamp>& stamps)
        {
            auto append = [&](const std::filesystem::path& relative)
            {
                std::error_code code;
                const auto path = m_source_root / relative;
                const auto time = std::filesystem::last_write_time(path, code);
                if (code)
                {
                    error = "Could not stat " + path.string() + " (" + code.message() + ")";
                    return false;
                }

                const auto size = std::filesystem::file_size(path, code);
                if (code)
                {
                    error = "Could not determine size of " + path.string() + " (" + code.message() + ")";
                    return false;
                }

                stamps.push_back({time, size});
                return true;
            };

            if (!append(id))
                return false;

            for (const auto& dependency : dependencies)
            {
                if (!relative_asset_path(dependency))
                {
                    error = "Expected a dependency path relative to the asset root";
                    return false;
                }
                if (!append(dependency))
                    return false;
            }

            for (const auto& input : discovered)
            {
                if (!relative_asset_path(input) || !append(id.parent_path() / input))
                    return false;
            }

            return true;
        };

        std::vector<Stamp> stamps;
        if (!collect_stamps(stamps))
            return entry.asset;
        if (stamps == entry.stamps)
        {
            error = entry.error;
            return entry.asset;
        }

        auto bytes = std::make_shared<Bytes>();
        if (!recipe->cook(m_source_root / id, *bytes, error))
        {
            if (error.empty())
                error = "Could not cook " + id.string();
            entry.stamps = std::move(stamps);
            entry.error = error;
            return entry.asset;
        }

        std::vector<Stamp> current;
        if (!collect_stamps(current))
            return entry.asset;
        if (current != stamps)
        {
            error = "Asset changed while cooking " + id.string();
            return entry.asset;
        }
        if (!write_cooked(output, *bytes, error))
            return entry.asset;

        entry.asset = std::move(bytes);
        entry.stamps = std::move(stamps);
        entry.error.clear();
        return entry.asset;
    }
}
