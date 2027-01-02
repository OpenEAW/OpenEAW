#pragma once

#include <khepri/io/stream.hpp>

#include <memory>
#include <string_view>

namespace openglyph {

/**
 * Opens assets by name.
 *
 * Opening an asset that does not exist returns a null pointer. The returned streams must not
 * outlive the loader.
 */
class AssetLoader
{
public:
    virtual ~AssetLoader() = default;

    AssetLoader(const AssetLoader&)            = delete;
    AssetLoader(AssetLoader&&)                 = delete;
    AssetLoader& operator=(const AssetLoader&) = delete;
    AssetLoader& operator=(AssetLoader&&)      = delete;

    /**
     * Opens a configuration asset
     */
    virtual std::unique_ptr<khepri::io::Stream> open_config(std::string_view name) = 0;

    /**
     * Opens a texture asset
     */
    virtual std::unique_ptr<khepri::io::Stream> open_texture(std::string_view name) = 0;

    /**
     * Opens a mega texture asset
     */
    virtual std::unique_ptr<khepri::io::Stream> open_mega_texture(std::string_view name) = 0;

    /**
     * Opens a model asset
     */
    virtual std::unique_ptr<khepri::io::Stream> open_model(std::string_view name) = 0;

    /**
     * Opens a shader asset
     */
    virtual std::unique_ptr<khepri::io::Stream> open_shader(std::string_view name) = 0;

    /**
     * Opens a map asset
     */
    virtual std::unique_ptr<khepri::io::Stream> open_map(std::string_view name) = 0;

    /**
     * Opens a font
     */
    virtual std::unique_ptr<khepri::io::Stream> open_font(std::string_view name) = 0;

    /**
     * Opens a resource
     */
    virtual std::unique_ptr<khepri::io::Stream> open_resource(std::string_view name) = 0;

    /**
     * Opens a text file
     */
    virtual std::unique_ptr<khepri::io::Stream> open_text(std::string_view name) = 0;

protected:
    AssetLoader() = default;
};

} // namespace openglyph
