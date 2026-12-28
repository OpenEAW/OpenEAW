#pragma once

#include <khepri/io/exceptions.hpp>
#include <khepri/io/file.hpp>
#include <khepri/io/stream.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace openglyph::io {

/**
 * @brief Represents a single MegaFile archive.
 *
 * This class provides functionality to open files stored inside
 * a MegaFile archive (.meg). It manages the archive's metadata,
 * including filenames and file info necessary for accessing
 * individual files within the archive.
 *
 * Instances of this class are non-copyable and non-movable.
 */
class MegaFile final
{
public:
    /**
     * @brief Opens a MegaFile archive and reads its index.
     *
     * Every entry's payload is checked against the archive's size, so an archive containing
     * an entry whose payload runs past the end of the archive is refused as a whole.
     *
     * @param mega_file_path The path of the archive to open.
     *
     * @throws khepri::io::Error if the archive cannot be opened.
     * @throws khepri::io::InvalidFormatError if the archive's index is corrupt, in particular
     *         if an entry name index is out of range, the entries are not sorted by CRC32, or
     *         an entry's payload runs past the end of the archive.
     */
    explicit MegaFile(const std::filesystem::path& mega_file_path);
    ~MegaFile() = default;

    MegaFile(const MegaFile&)                = delete;
    MegaFile& operator=(const MegaFile&)     = delete;
    MegaFile(MegaFile&&) noexcept            = delete;
    MegaFile& operator=(MegaFile&&) noexcept = delete;

    /// Information about a single file stored in the archive.
    struct FileEntry
    {
        /// The name exactly as stored in the archive.
        /// This is a view into the archive's filename table: it is only valid while the
        /// owning MegaFile is alive.
        std::string_view path;
        std::uint32_t    size;
    };

    /**
     * @brief Returns the archive's entries in index order.
     *
     * The entries are in the order they are stored in the archive's index,
     * with names exactly as stored in the archive.
     *
     * @return A read-only view of the archive's entries.
     *
     * @note The returned entries, and the entry names they contain, are views into this
     * instance's state, so they must not outlive this instance.
     */
    std::span<const FileEntry> files() const noexcept;

    /**
     * @brief Opens a file from the MegaFile archive by entry index.
     *
     * Opens the entry at \a index in the order returned by #files().
     *
     * @param index The index of the entry to open, in the order of #files().
     * @return A unique pointer to a `khepri::io::Stream` for reading the file contents.
     *
     * @throws std::out_of_range if \a index is not a valid entry index.
     *
     * @note The returned `khepri::io::Stream` must not outlive parent `openglyph::io::MegaFile`
     * instance that created it.
     */
    std::unique_ptr<khepri::io::Stream> open_file(std::size_t index);

    /**
     * @brief Opens a file from the MegaFile archive.
     *
     * Attempts to locate and open a file using the provided relative path.
     * Returns a `Stream` for reading the file's contents if found; otherwise returns `nullptr`.
     *
     * @param path The relative path of the file to open.
     * @return A unique pointer to a `khepri::io::Stream` for reading the file contents,
     *         or `nullptr` if the file was not found.
     *
     * @note The returned `khepri::io::Stream` must not outlive parent `openglyph::io::MegaFile`
     * instance that created it.
     */
    std::unique_ptr<khepri::io::Stream> open_file(const std::filesystem::path& path);

private:
    class SubFile;
    struct SubFileInfo
    {
        std::uint32_t crc32;
        std::uint32_t file_index;
        std::uint32_t file_size;
        std::uint32_t file_offset;
        std::uint32_t file_name_index;
    };

    std::tuple<std::vector<std::string>, std::vector<SubFileInfo>> extract_metadata();

    std::unique_ptr<khepri::io::File> m_file;

    std::vector<std::string> m_filenames;
    std::vector<SubFileInfo> m_fileinfo;
    std::vector<FileEntry>   m_files;
};

} // namespace openglyph::io