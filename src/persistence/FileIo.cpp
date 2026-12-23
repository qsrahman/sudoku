#include "persistence/FileIo.h"

#include <fstream>
#include <sstream>
#include <system_error>

namespace sudoku {

std::optional<std::string> readTextFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (in.bad()) {
        return std::nullopt;
    }
    return buffer.str();
}

bool writeTextFileAtomically(const std::filesystem::path& path, const std::string& text) {
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            return false;
        }
    }
    std::filesystem::path temp = path;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out << text;
        out.flush();
        if (!out) {
            out.close();
            std::filesystem::remove(temp, ec);
            return false;
        }
    }
    // rename() replaces an existing destination atomically on POSIX and Windows (std::filesystem specifies
    // replacement; MSVC implements it with MoveFileEx).
    std::filesystem::rename(temp, path, ec);
    if (ec) {
        std::filesystem::remove(temp, ec);
        return false;
    }
    return true;
}

namespace {

std::filesystem::path corruptName(std::filesystem::path path) {
    path += ".corrupt";
    return path;
}

}  // namespace

bool quarantineFile(const std::filesystem::path& path) {
    std::error_code ec;
    std::filesystem::rename(path, corruptName(path), ec);
    return !ec;
}

bool quarantineIfPresent(const std::filesystem::path& path) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) && !ec) {
        return true;
    }
    return quarantineFile(path);
}

bool backUpFile(const std::filesystem::path& path) {
    std::error_code ec;
    std::filesystem::copy_file(path, corruptName(path), std::filesystem::copy_options::overwrite_existing, ec);
    return !ec;
}

}  // namespace sudoku
