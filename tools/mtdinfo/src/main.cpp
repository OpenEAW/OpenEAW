#include <khepri/io/exceptions.hpp>
#include <khepri/io/file.hpp>
#include <openglyph/assets/io/mega_texture.hpp>

#include <cxxopts.hpp>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
constexpr auto PROGRAM_NAME = "mtdinfo";

void check_required(const cxxopts::ParseResult& result, const std::vector<std::string>& required)
{
    for (const auto& r : required) {
        if (result.count(r) == 0) {
            throw std::runtime_error("missing option '" + r + "'");
        }
    }
}

void print_rect(std::string_view name, const khepri::Rect& rect)
{
    std::cout << name << " x=" << rect.x << " y=" << rect.y << " width=" << rect.width
              << " height=" << rect.height << "\n";
}

int run(int argc, const char* argv[])
{
    cxxopts::Options options(PROGRAM_NAME,
                             "Prints texture rectangles from a MegaTexture index (.mtd) file");
    options.add_options()("h,help", "Print help")(
        "t,texture", "Texture to report, as stored in the index", cxxopts::value<std::string>())(
        "mtd", "MegaTexture index file", cxxopts::value<std::filesystem::path>());
    options.parse_positional({"mtd"});
    options.positional_help("MTD");

    const auto result = options.parse(argc, argv);
    if (result["help"].as<bool>()) {
        std::cout << options.help() << "\n";
        return 0;
    }

    check_required(result, {"mtd"});

    khepri::io::File mtd_file(result["mtd"].as<std::filesystem::path>(),
                              khepri::io::OpenMode::read);
    const auto       mega_texture = openglyph::io::read_mega_texture(mtd_file);

    if (result.count("texture") > 0) {
        const auto name  = result["texture"].as<std::string>();
        const auto entry = mega_texture.find_texture(name);
        if (!entry) {
            throw khepri::io::Error("texture not found: " + name);
        }
        print_rect(entry->name, entry->rect);
    } else {
        for (const auto& entry : mega_texture.textures()) {
            print_rect(entry.name, entry.rect);
        }
    }

    return 0;
}
} // namespace

int main(int argc, const char* argv[])
{
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
