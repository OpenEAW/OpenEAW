#pragma once

#include "memory_stream.hpp"

#include <khepri/io/stream.hpp>

#include <openglyph/assets/asset_loader.hpp>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace openglyph::test {

// An asset loader that serves assets from memory. Names must match exactly: it does not try any
// extensions.
class FakeAssetLoader final : public AssetLoader
{
public:
    // The contents of the assets, by name. Assets of all types share these names.
    using Assets = std::map<std::string, std::string, std::less<>>;

    explicit FakeAssetLoader(Assets assets) : m_assets(std::move(assets)) {}

    std::unique_ptr<khepri::io::Stream> open_config(std::string_view name) override
    {
        return open(name);
    }
    std::unique_ptr<khepri::io::Stream> open_texture(std::string_view name) override
    {
        return open(name);
    }
    std::unique_ptr<khepri::io::Stream> open_mega_texture(std::string_view name) override
    {
        return open(name);
    }
    std::unique_ptr<khepri::io::Stream> open_model(std::string_view name) override
    {
        return open(name);
    }
    std::unique_ptr<khepri::io::Stream> open_shader(std::string_view name) override
    {
        return open(name);
    }
    std::unique_ptr<khepri::io::Stream> open_map(std::string_view name) override
    {
        return open(name);
    }
    std::unique_ptr<khepri::io::Stream> open_font(std::string_view name) override
    {
        return open(name);
    }
    std::unique_ptr<khepri::io::Stream> open_resource(std::string_view name) override
    {
        return open(name);
    }
    std::unique_ptr<khepri::io::Stream> open_text(std::string_view name) override
    {
        return open(name);
    }

private:
    std::unique_ptr<khepri::io::Stream> open(std::string_view name) const
    {
        const auto it = m_assets.find(name);
        return it != m_assets.end() ? std::make_unique<MemoryStream>(it->second) : nullptr;
    }

    Assets m_assets;
};

} // namespace openglyph::test
