#include "pdf_library.h"

#include "path_utils.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace
{
    bool CaseInsensitiveFilenameLess(const PdfEntry &left,
                                     const PdfEntry &right)
    {
        const size_t sharedLength =
            (std::min)(left.filename.size(), right.filename.size());

        for (size_t i = 0; i < sharedLength; i++)
        {
            const auto leftChar = static_cast<unsigned char>(left.filename[i]);
            const auto rightChar =
                static_cast<unsigned char>(right.filename[i]);
            const int foldedLeft = std::tolower(leftChar);
            const int foldedRight = std::tolower(rightChar);

            if (foldedLeft != foldedRight)
                return foldedLeft < foldedRight;
        }

        if (left.filename.size() != right.filename.size())
            return left.filename.size() < right.filename.size();

        // Keep the order deterministic when filenames differ only by case.
        return left.filename < right.filename;
    }
} // namespace

bool PdfLibrary::LoadFolder(const std::string &folderPath)
{
    // Validate the folder exists
    const fs::path path = PathFromUtf8(folderPath);
    std::error_code pathError;
    if (!fs::exists(path, pathError) || pathError ||
        !fs::is_directory(path, pathError) || pathError)
    {
        return false;
    }

    Clear();
    m_folderPath = folderPath;
    m_folderName = PathToUtf8(path.filename());

    // Handle root drives on Windows (e.g., "C:\")
    if (m_folderName.empty())
    {
        m_folderName = folderPath;
    }

    ScanFolder();
    return true;
}

void PdfLibrary::Clear()
{
    m_folderPath.clear();
    m_folderName.clear();
    m_files.clear();
    m_revision++;
}

void PdfLibrary::Refresh()
{
    if (!m_folderPath.empty())
    {
        m_files.clear();
        ScanFolder();
    }
}

void PdfLibrary::ScanFolder()
{
    m_revision++;
    const fs::path folderPath = PathFromUtf8(m_folderPath);

    // An entry that can't be read is left out without giving up on the rest.
    m_hasUnreadableFiles = false;
    std::error_code scanError;
    fs::directory_iterator it(folderPath, scanError);
    while (!scanError && it != fs::directory_iterator())
    {
        const std::string filename = PathToUtf8(it->path().filename());
        if (HasPdfExtension(filename))
        {
            std::error_code fileError;
            if (it->is_regular_file(fileError))
                m_files.emplace_back(filename, PathToUtf8(it->path()));
            else if (fileError)
                m_hasUnreadableFiles = true;
        }
        it.increment(scanError);
    }
    if (scanError)
        m_hasUnreadableFiles = true;

    std::sort(m_files.begin(), m_files.end(), CaseInsensitiveFilenameLess);
}
