#include "path_utils.h"

#include <cctype>
#include <cstdlib>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#ifdef _WIN32
namespace
{
std::wstring ToWide(const std::string &text, UINT codePage)
{
    if (text.empty())
        return {};
    const int inputSize = static_cast<int>(text.size());
    const int size = MultiByteToWideChar(codePage, 0, text.data(), inputSize,
                                         nullptr, 0);
    std::wstring wide(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(codePage, 0, text.data(), inputSize, wide.data(), size);
    return wide;
}

// Never throws: names with invalid UTF-16 are possible on Windows.
std::string ToUtf8(const std::wstring &wide)
{
    if (wide.empty())
        return {};
    const int inputSize = static_cast<int>(wide.size());
    const int size = WideCharToMultiByte(CP_UTF8, 0, wide.data(), inputSize,
                                         nullptr, 0, nullptr, nullptr);
    std::string text(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), inputSize, text.data(), size,
                        nullptr, nullptr);
    return text;
}
} // namespace
#endif

bool IsValidUtf8(const std::string &text)
{
    const size_t size = text.size();
    for (size_t i = 0; i < size;)
    {
        const auto lead = static_cast<unsigned char>(text[i]);
        size_t length = 1;
        char32_t value = lead;
        char32_t minimum = 0;
        if (lead >= 0xF0 && lead <= 0xF4)
        {
            length = 4;
            value = lead & 0x07;
            minimum = 0x10000;
        }
        else if (lead >= 0xE0 && lead <= 0xEF)
        {
            length = 3;
            value = lead & 0x0F;
            minimum = 0x800;
        }
        else if (lead >= 0xC0 && lead <= 0xDF)
        {
            length = 2;
            value = lead & 0x1F;
            minimum = 0x80;
        }
        else if (lead >= 0x80)
        {
            return false;
        }

        if (length > size - i)
            return false;
        for (size_t k = 1; k < length; k++)
        {
            const auto next = static_cast<unsigned char>(text[i + k]);
            if ((next & 0xC0) != 0x80)
                return false;
            value = (value << 6) | (next & 0x3F);
        }
        if (value < minimum || value > 0x10FFFF ||
            (value >= 0xD800 && value <= 0xDFFF))
            return false;
        i += length;
    }
    return true;
}

std::filesystem::path PathFromUtf8(const std::string &text)
{
#ifdef _WIN32
    return std::filesystem::path(ToWide(text, CP_UTF8));
#else
    return std::filesystem::path(text);
#endif
}

std::string PathToUtf8(const std::filesystem::path &path)
{
#ifdef _WIN32
    return ToUtf8(path.native());
#else
    return path.native();
#endif
}

std::string LegacyTextToUtf8(const std::string &text)
{
#ifdef _WIN32
    if (!IsValidUtf8(text))
        return ToUtf8(ToWide(text, CP_ACP));
#endif
    return text;
}

std::string ExecutableSiblingPath(const std::string &filename)
{
#ifdef _WIN32
    std::wstring exePath(MAX_PATH, L'\0');
    while (true)
    {
        const DWORD length = GetModuleFileNameW(
            nullptr, exePath.data(), static_cast<DWORD>(exePath.size()));
        if (length == 0)
            return filename;
        if (length < exePath.size())
        {
            exePath.resize(length);
            break;
        }
        exePath.resize(exePath.size() * 2);
    }
    return PathToUtf8(std::filesystem::path(exePath).parent_path() /
                      PathFromUtf8(filename));
#else
    return filename;
#endif
}

std::string UserDataPath(const std::string &filename)
{
#ifdef __APPLE__
    // macOS application bundles are not a writable data location. Keep user
    // data in the standard per-user Application Support directory instead.
    if (const char *home = std::getenv("HOME"))
    {
        try
        {
            const std::filesystem::path dataDirectory =
                std::filesystem::path(home) / "Library" /
                "Application Support" / "PDF Manager";
            std::filesystem::create_directories(dataDirectory);
            return PathToUtf8(dataDirectory / filename);
        }
        catch (const std::filesystem::filesystem_error &)
        {
            // Fall through to the existing working-directory behavior.
        }
    }
#endif
    return ExecutableSiblingPath(filename);
}

bool HasPdfExtension(const std::string &filename)
{
    if (filename.size() < 4)
        return false;
    std::string extension = filename.substr(filename.size() - 4);
    for (char &c : extension)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return extension == ".pdf";
}
