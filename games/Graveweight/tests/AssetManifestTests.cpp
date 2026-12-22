#include "Test.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

struct ManifestSprite {
    std::string Path;
    std::string Category;
    int Width = 0;
    int Height = 0;
};

std::string ReadFile(const std::filesystem::path& path)
{
    std::ifstream input_(path);
    return std::string((std::istreambuf_iterator<char>(input_)), std::istreambuf_iterator<char>());
}

std::string FieldAfter(const std::string& text, usize from, const char* key)
{
    const usize keyAt_ = text.find(key, from);
    if (keyAt_ == std::string::npos)
        return {};
    const usize quote_ = text.find('"', text.find(':', keyAt_) + 1);
    const usize end_ = text.find('"', quote_ + 1);
    if (quote_ == std::string::npos || end_ == std::string::npos)
        return {};
    return text.substr(quote_ + 1, end_ - quote_ - 1);
}

int IntFieldAfter(const std::string& text, usize from, const char* key)
{
    const usize keyAt_ = text.find(key, from);
    if (keyAt_ == std::string::npos)
        return 0;
    const usize colon_ = text.find(':', keyAt_);
    return std::atoi(text.c_str() + colon_ + 1);
}

std::vector<ManifestSprite> ReadManifest(const std::filesystem::path& manifest)
{
    const std::string text_ = ReadFile(manifest);
    std::vector<ManifestSprite> sprites_;
    usize cursor_ = 0;
    while (true) {
        const usize pathAt_ = text_.find("\"path\"", cursor_);
        if (pathAt_ == std::string::npos)
            break;
        ManifestSprite sprite_;
        sprite_.Path = FieldAfter(text_, pathAt_, "\"path\"");
        sprite_.Category = FieldAfter(text_, pathAt_, "\"category\"");
        sprite_.Width = IntFieldAfter(text_, pathAt_, "\"width\"");
        sprite_.Height = IntFieldAfter(text_, pathAt_, "\"height\"");
        sprites_.push_back(sprite_);
        cursor_ = pathAt_ + 6;
    }
    return sprites_;
}

bool ReadPngSize(const std::filesystem::path& path, int& width, int& height)
{
    std::ifstream input_(path, std::ios::binary);
    unsigned char header_[24]{};
    input_.read(reinterpret_cast<char*>(header_), 24);
    if (input_.gcount() != 24)
        return false;
    if (header_[0] != 0x89 || header_[1] != 'P' || header_[2] != 'N' || header_[3] != 'G')
        return false;
    width = (header_[16] << 24) | (header_[17] << 16) | (header_[18] << 8) | header_[19];
    height = (header_[20] << 24) | (header_[21] << 16) | (header_[22] << 8) | header_[23];
    return true;
}

bool CategoryMatchesPath(const ManifestSprite& sprite)
{
    const std::string prefix_ = sprite.Category + "/";
    return sprite.Path.rfind(prefix_, 0) == 0;
}

} // namespace

TEST(Phase0ManifestListsEverySpriteOnDisk)
{
    const std::filesystem::path root_ = std::filesystem::path(GRAVEWEIGHT_ASSET_DIR) / "phase0";
    CHECK(std::filesystem::exists(root_ / "manifest.json"));
    const std::vector<ManifestSprite> sprites_ = ReadManifest(root_ / "manifest.json");
    CHECK(sprites_.size() == 74);

    int pngCount_ = 0;
    for (const auto& entry_ : std::filesystem::recursive_directory_iterator(root_)) {
        if (entry_.path().extension() == ".png")
            ++pngCount_;
    }
    CHECK(pngCount_ == 74);

    for (const ManifestSprite& sprite_ : sprites_) {
        CHECK(!sprite_.Path.empty());
        CHECK(!sprite_.Category.empty());
        CHECK(CategoryMatchesPath(sprite_));
        const std::filesystem::path file_ = root_ / sprite_.Path;
        CHECK(std::filesystem::exists(file_));
        int width_ = 0;
        int height_ = 0;
        CHECK(ReadPngSize(file_, width_, height_));
        CHECK(width_ == sprite_.Width);
        CHECK(height_ == sprite_.Height);
    }
}
