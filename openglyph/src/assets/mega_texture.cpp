#include <openglyph/assets/mega_texture.hpp>

namespace openglyph {

void MegaTexture::add_texture(std::string_view texture_name, const khepri::Rect& rect)
{
    const auto [it, inserted] = m_lookup.emplace(std::string{texture_name}, m_textures.size());
    if (!inserted) {
        return;
    }

    m_textures.push_back({std::string_view{it->first}, rect});
}

std::optional<MegaTexture::TextureEntry>
MegaTexture::find_texture(std::string_view texture_name) const noexcept
{
    if (const auto it = m_lookup.find(texture_name); it != m_lookup.end()) {
        return m_textures[it->second];
    }
    return {};
}

std::span<const MegaTexture::TextureEntry> MegaTexture::textures() const noexcept
{
    return m_textures;
}

} // namespace openglyph
