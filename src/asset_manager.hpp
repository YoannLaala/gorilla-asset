#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Gorilla::Asset
{
    using Bytes = std::vector<uint8_t>;
    using AssetHandle = std::shared_ptr<const Bytes>;
    using CookAsset = bool (*)(const std::filesystem::path&, Bytes&, std::string&);

    using FindDependencies = bool (*)(const std::filesystem::path&,
                                      std::vector<std::filesystem::path>&, std::string&);

    struct CookRecipe
    {
        std::string extension;
        CookAsset cook;
        FindDependencies prerequisites = nullptr;
    };

    class AssetManager
    {
    public:
        explicit AssetManager(std::filesystem::path cooked_root);
        AssetManager(std::filesystem::path cooked_root, std::filesystem::path source_root,
                     std::span<const CookRecipe> recipes);

        AssetHandle load(const std::filesystem::path& id, std::string& error,
                         std::span<const std::filesystem::path> dependencies = {});

    private:
        struct Stamp
        {
            std::filesystem::file_time_type time;
            uintmax_t size;
            bool operator==(const Stamp&) const = default;
        };

        struct Entry
        {
            AssetHandle asset;
            std::vector<Stamp> stamps;
            std::string error;
        };

        AssetHandle load_live(Entry& entry, const std::filesystem::path& id,
                              const std::filesystem::path& output, std::string& error,
                              std::span<const std::filesystem::path> dependencies);

        std::filesystem::path m_cooked_root;
        std::filesystem::path m_source_root;
        std::vector<CookRecipe> m_recipes;
        std::mutex m_mutex;
        std::unordered_map<std::string, Entry> m_entries;
    };

    bool read_bytes(const std::filesystem::path& path, Bytes& bytes, std::string& error);
    bool copy_asset(const std::filesystem::path& path, Bytes& bytes, std::string& error);
}
