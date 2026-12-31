#pragma once

#include <khepri/math/rect.hpp>
#include <khepri/utility/string.hpp>

#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace openglyph {

/**
 * A mega texture description.
 *
 * This class is essentially an index for a mega texture: it contains a list of textures by name,
 * and their respective dimensions within the larger image.
 *
 * This class is JUST the index. The actual image data is stored separately, in a normal texture.
 *
 * This class is move-only. Texture names in `textures()` refer into the lookup map, so a copy
 * would leave the names of the copied-from object dangling.
 */
class MegaTexture final
{
public:
    /**
     * One texture in the mega texture.
     *
     * `name` refers to the key stored in the lookup map, so it needs no allocation of its own,
     * and is only valid for the lifetime of the owning MegaTexture.
     */
    struct TextureEntry
    {
        std::string_view name;
        khepri::Rect     rect;
    };

    MegaTexture()  = default;
    ~MegaTexture() = default;

    MegaTexture(const MegaTexture&)            = delete;
    MegaTexture& operator=(const MegaTexture&) = delete;

    MegaTexture(MegaTexture&&) noexcept            = default;
    MegaTexture& operator=(MegaTexture&&) noexcept = default;

    /**
     * Adds a texture to the mega texture.
     *
     * If a texture with the same name already exists, this method does nothing.
     * This method does NOT check for overlap with other textures.
     */
    void add_texture(std::string_view texture_name, const khepri::Rect& rect);

    /**
     * Returns the entry for the specified texture, matched case-insensitively.
     *
     * Returns nothing if the texture is not in the mega texture. The name in the returned entry
     * is the name as stored, and is valid for the lifetime of this object.
     */
    std::optional<TextureEntry> find_texture(std::string_view texture_name) const noexcept;

    /**
     * Returns all textures in the order they were added, duplicates removed.
     */
    std::span<const TextureEntry> textures() const noexcept;

private:
    std::vector<TextureEntry>                                       m_textures;
    std::map<std::string, std::size_t, khepri::CaseInsensitiveLess> m_lookup;
};

} // namespace openglyph
