#pragma once

#include <filesystem>
#include <string>

// All strings in the app are UTF-8, including paths. On Windows,
// std::filesystem::path(std::string) and path::string() use the system code
// page instead, so convert through these functions rather than using those.

std::filesystem::path PathFromUtf8(const std::string &text);
std::string PathToUtf8(const std::filesystem::path &path);

/**
 * Older Windows versions saved names and paths in the system code page.
 * Returns such text as UTF-8, and text that is already UTF-8 unchanged.
 */
std::string LegacyTextToUtf8(const std::string &text);

bool IsValidUtf8(const std::string &text);

/** Path of a file next to the executable (Windows only; else unchanged). */
std::string ExecutableSiblingPath(const std::string &filename);

/**
 * Where to keep a file the app writes: Application Support on macOS, next to
 * the program elsewhere.
 */
std::string UserDataPath(const std::string &filename);

/** True for names that end in .pdf, in any letter case. */
bool HasPdfExtension(const std::string &filename);
