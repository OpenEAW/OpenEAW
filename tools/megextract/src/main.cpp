#include <khepri/io/exceptions.hpp>
#include <khepri/io/file.hpp>
#include <khepri/io/stream.hpp>
#include <khepri/utility/string.hpp>
#include <openglyph/io/mega_file.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cxxopts.hpp>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
constexpr auto PROGRAM_NAME = "megextract";

void check_required(const cxxopts::ParseResult& result, const std::vector<std::string>& required)
{
    for (const auto& r : required) {
        if (result.count(r) == 0) {
            throw std::runtime_error("missing option '" + r + "'");
        }
    }
}

// '\\' -> '/', so nested archive names become real directories on Linux as well as Windows
std::string normalize(std::string_view name)
{
    std::string result(name);
    std::replace(result.begin(), result.end(), '\\', '/');
    return result;
}

// Rejects absolute paths (root, drive, or leading '/') and any ".." component
bool is_safe(const std::filesystem::path& normalized)
{
    if (normalized.is_absolute() || normalized.has_root_name() || normalized.has_root_directory()) {
        return false;
    }

    return std::none_of(normalized.begin(), normalized.end(),
                        [](const auto& part) { return part == ".."; });
}

// out_dir / normalized, directories created with std::filesystem::create_directories
std::filesystem::path output_path(const std::filesystem::path& out_dir,
                                  const std::string&           normalized)
{
    const auto out_path = out_dir / normalized;
    std::filesystem::create_directories(out_path.parent_path());
    return out_path;
}

// 4096-byte chunks, reading src until read() returns 0, writing every byte to dst.
// Throws when a write fails, and when fewer bytes than the entry's declared size were
// written, so a truncated payload never ends up reported as a successful extraction.
void copy_stream(khepri::io::Stream& src, khepri::io::Stream& dst, std::uint32_t expected_size,
                 std::string_view entry)
{
    std::array<char, 4096> buffer{};
    std::uint64_t          total = 0;
    for (auto count = src.read(buffer.data(), buffer.size()); count != 0;
         count      = src.read(buffer.data(), buffer.size())) {
        if (dst.write(buffer.data(), count) != count) {
            throw khepri::io::Error("failed to write payload of entry: " + std::string{entry});
        }
        total += count;
    }

    if (total != expected_size) {
        throw khepri::io::Error("payload of entry is truncated: " + std::string{entry});
    }
}
} // namespace

int main(int argc, char* argv[])
{
    try {
        cxxopts::Options options(PROGRAM_NAME, "Extracts files from a MegaFile (.meg) archive");
        options.positional_help("ARCHIVE");

        auto adder = options.add_options();
        adder("h,help", "display this help and exit");
        adder("e,entry", "Entry to extract, as stored in the archive",
              cxxopts::value<std::string>());
        adder("o,output", "Directory to write to (default: current directory)",
              cxxopts::value<std::filesystem::path>()->default_value("."));
        adder("archive", "Archive to extract from", cxxopts::value<std::filesystem::path>());

        options.parse_positional({"archive"});
        auto result = options.parse(argc, argv);
        if (result.count("help") != 0) {
            std::cout << options.help() << "\n";
            return 0;
        }

        check_required(result, {"archive"});

        const auto archive_path = result["archive"].as<std::filesystem::path>();
        const auto out_dir      = result["output"].as<std::filesystem::path>();

        openglyph::io::MegaFile mega_file(archive_path);
        const auto              entries = mega_file.files();

        if (result.count("entry") != 0) {
            // Single-file mode: find the first entry, in archive index order, whose
            // normalized and uppercased name matches the entry as typed.
            const auto entry  = result["entry"].as<std::string>();
            const auto target = khepri::uppercase(normalize(entry));

            auto it = std::find_if(entries.begin(), entries.end(), [&](const auto& e) {
                return khepri::uppercase(normalize(e.path)) == target;
            });

            if (it == entries.end()) {
                throw khepri::io::Error("entry not found: " + entry);
            }

            const auto normalized = normalize(it->path);
            if (!is_safe(normalized)) {
                throw khepri::io::Error("unsafe entry path: " + std::string{it->path});
            }

            const auto index    = static_cast<std::size_t>(std::distance(entries.begin(), it));
            const auto out_path = output_path(out_dir, normalized);

            khepri::io::File out(out_path, khepri::io::OpenMode::read_write);
            copy_stream(*mega_file.open_file(index), out, it->size, it->path);

            std::cout << out_path.string() << "\n";
        } else {
            // Extract-all mode. Pass 1, before any output file is opened: validate every
            // entry's name, so an archive containing an escaping entry is refused as a whole
            // and the output directory stays empty. Payload bounds are already checked, by
            // the MegaFile constructor.
            for (const auto& e : entries) {
                const auto normalized = normalize(e.path);
                if (!is_safe(normalized)) {
                    throw khepri::io::Error("unsafe entry path: " + std::string{e.path});
                }
            }

            // Pass 2: write every entry in index order. create_directories runs per entry,
            // so the tree is created as needed, and duplicate names overwrite in index
            // order, leaving the last entry's bytes.
            for (std::size_t i = 0; i < entries.size(); ++i) {
                const auto normalized = normalize(entries[i].path);
                const auto out_path   = output_path(out_dir, normalized);

                khepri::io::File out(out_path, khepri::io::OpenMode::read_write);
                copy_stream(*mega_file.open_file(i), out, entries[i].size, entries[i].path);

                std::cout << out_path.string() << "\n";
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << "unknown error\n";
        return 1;
    }
    return 0;
}
