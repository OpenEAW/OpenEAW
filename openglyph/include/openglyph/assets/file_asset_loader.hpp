#pragma once

#include <openglyph/assets/asset_loader.hpp>

#include <filesystem>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace openglyph {

/**
 * Locates and loads assets from files, according to Glyph's asset layout.
 *
 * It can look in multiple paths, loading a requested asset from the first path it is found in.
 *
 * It is also flexible in finding asset filenames. Each asset type has a list of extensions that the
 * FileAssetLoader will attempt to look through. For instance, when requesting texture "W_BLANK", it
 * may look for "W_BLANK", "W_BLANK.DDS" and "W_BLANK.TGA".
 */
class FileAssetLoader final : public AssetLoader
{
public:
    /**
     * Constructs a new FileAssetLoader.
     *
     * @param data_paths ordered list of paths where to look for assets
     */
    explicit FileAssetLoader(std::vector<std::filesystem::path> data_paths);

    ~FileAssetLoader() override;

    FileAssetLoader(const FileAssetLoader&)            = delete;
    FileAssetLoader(FileAssetLoader&&)                 = delete;
    FileAssetLoader& operator=(const FileAssetLoader&) = delete;
    FileAssetLoader& operator=(FileAssetLoader&&)      = delete;

    std::unique_ptr<khepri::io::Stream> open_config(std::string_view name) override;
    std::unique_ptr<khepri::io::Stream> open_texture(std::string_view name) override;
    std::unique_ptr<khepri::io::Stream> open_mega_texture(std::string_view name) override;
    std::unique_ptr<khepri::io::Stream> open_model(std::string_view name) override;
    std::unique_ptr<khepri::io::Stream> open_shader(std::string_view name) override;
    std::unique_ptr<khepri::io::Stream> open_map(std::string_view name) override;
    std::unique_ptr<khepri::io::Stream> open_font(std::string_view name) override;
    std::unique_ptr<khepri::io::Stream> open_resource(std::string_view name) override;
    std::unique_ptr<khepri::io::Stream> open_text(std::string_view name) override;

private:
    class AssetLayer;

    std::unique_ptr<khepri::io::Stream> open_file(const std::filesystem::path&      base_path,
                                                  std::string_view                  name,
                                                  std::span<const std::string_view> extensions);

    std::vector<std::unique_ptr<AssetLayer>> m_asset_layers;
};

} // namespace openglyph
