#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace sudoku {

// Reads a whole file. Returns nullopt if it is missing or unreadable.
std::optional<std::string> readTextFile(const std::filesystem::path& path);

// Writes `text` to a temporary file next to `path`, then renames it over `path`, so a failed or interrupted
// write leaves the previous contents intact. Creates the parent directory if needed. Returns false on any
// failure (and removes the temporary file).
bool writeTextFileAtomically(const std::filesystem::path& path, const std::string& text);

// Moves an unreadable file out of the way (to `<name>.corrupt`, replacing an older one) so it is not parsed
// again and is kept for inspection. Returns false if it could not be moved; the file is then left where it is,
// and the caller must not overwrite or delete it.
bool quarantineFile(const std::filesystem::path& path);

}  // namespace sudoku
