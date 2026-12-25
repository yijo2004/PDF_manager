#include "pdf_viewer.h"

#include "path_utils.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <system_error>
#include <utility>

PdfViewer::PdfViewer() {}

PdfViewer::~PdfViewer()
{
    Close();
    FreeRetiredTextures();
}

PdfViewer::FileData PdfViewer::ReadPdfFile(const std::string &filepath)
{
    FileData result;
    result.path = filepath;

    // Read file into memory to avoid path encoding issues on Windows
    const std::filesystem::path path = PathFromUtf8(filepath);
    std::error_code ignored;
    result.modified = std::filesystem::last_write_time(path, ignored);
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open())
    {
        printf("[PdfViewer] Failed to open file: %s\n", filepath.c_str());
        return result;
    }

    const std::streamsize fileSize = file.tellg();
    if (fileSize <= 0 ||
        fileSize > static_cast<std::streamsize>(
                       (std::numeric_limits<int>::max)()))
    {
        printf("[PdfViewer] Invalid or unsupported file size\n");
        return result;
    }
    file.seekg(0, std::ios::beg);

    result.bytes.resize(static_cast<size_t>(fileSize));
    if (!file.read(reinterpret_cast<char *>(result.bytes.data()), fileSize))
    {
        printf("[PdfViewer] Failed to read file contents\n");
        result.bytes.clear();
    }
    return result;
}

bool PdfViewer::IsUnchanged(const FileData &file)
{
    const std::filesystem::path path = PathFromUtf8(file.path);
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size != file.bytes.size())
        return false;
    const auto modified = std::filesystem::last_write_time(path, error);
    return !error && modified == file.modified;
}

PdfViewer::OpenedDocument PdfViewer::OpenDocument(FileData file)
{
    OpenedDocument opened;
    opened.file = std::move(file);
    if (opened.file.bytes.empty())
        return opened;

    FPDF_DOCUMENT document =
        FPDF_LoadMemDocument(opened.file.bytes.data(),
                             static_cast<int>(opened.file.bytes.size()), nullptr);
    if (!document)
    {
        printf("[PdfViewer] Failed to load PDF: error code %lu\n",
               FPDF_GetLastError());
        return opened;
    }
    if (FPDF_GetPageCount(document) <= 0)
    {
        printf("[PdfViewer] PDF contains no readable pages\n");
        FPDF_CloseDocument(document);
        return opened;
    }

    opened.firstPage =
        RenderToTexture(document, 0, m_renderScale, MAX_PAGE_PIXELS);
    if (!opened.firstPage.texture)
    {
        FPDF_CloseDocument(document);
        return opened;
    }
    opened.document = document;
    return opened;
}

bool PdfViewer::Load(const std::string &filepath)
{
    // Nothing is closed before the new file is known to work, so one that can't
    // be displayed leaves the viewer as it was.
    OpenedDocument next = TakePrepared(filepath);
    if (!next.document)
        next = OpenDocument(ReadPdfFile(filepath));
    if (!next.document)
        return false;

    Close();
    m_pdfData = std::move(next.file.bytes);
    m_document = next.document;
    m_pages[0] = next.firstPage;
    m_pageCount = FPDF_GetPageCount(m_document);
    for (int i = 0; i < m_pageCount; i++)
    {
        FS_SIZEF size{};
        if (!FPDF_GetPageSizeByIndexF(m_document, i, &size))
            size = {};
        m_pageSizes.push_back({size.width, size.height});
    }

    // Extract filename for display
    size_t lastSlash = filepath.find_last_of("/\\");
    m_filename = (lastSlash != std::string::npos)
                     ? filepath.substr(lastSlash + 1)
                     : filepath;
    m_filepath = filepath;

    return true;
}

void PdfViewer::Close()
{
    if (m_document)
    {
        FPDF_CloseDocument(m_document);
        m_document = nullptr;
    }

    CleanupTextures();
    DiscardPrepared();
    m_prepareTarget.clear();

    m_pdfData.clear();
    m_currentPage = 0;
    m_pageCount = 0;
    m_zoomLevel = 1.0f;
    m_filename.clear();
    m_filepath.clear();
    m_pageSizes.clear();
}

void PdfViewer::FreeRetiredTextures()
{
    for (const GLuint texture : m_retiredTextures)
        glDeleteTextures(1, &texture);
    m_retiredTextures.clear();
}

void PdfViewer::RetireTexture(const PageTexture &rendered)
{
    if (rendered.texture)
        m_retiredTextures.push_back(rendered.texture);
}

void PdfViewer::CleanupTextures()
{
    for (const auto &[page, rendered] : m_pages)
        RetireTexture(rendered);
    m_pages.clear();
    for (const auto &[page, rendered] : m_thumbnails)
        RetireTexture(rendered);
    m_thumbnails.clear();
}

// -----------------------------------------------------------------------------
// Preparing the next file
// -----------------------------------------------------------------------------

void PdfViewer::DiscardPrepared()
{
    if (m_prepared.document)
        FPDF_CloseDocument(m_prepared.document);
    RetireTexture(m_prepared.firstPage);
    m_prepared = {};
}

/** The prepared document if it is this file and still up to date. */
PdfViewer::OpenedDocument PdfViewer::TakePrepared(const std::string &filepath)
{
    // Wait for a read that has started rather than begin another.
    if (m_reading.valid() && m_prepareTarget == filepath)
    {
        FileData file = m_reading.get();
        if (file.path == filepath)
        {
            DiscardPrepared();
            m_prepared = OpenDocument(std::move(file));
        }
    }
    if (!m_prepared.document || m_prepared.file.path != filepath ||
        !IsUnchanged(m_prepared.file))
        return {};
    return std::exchange(m_prepared, {});
}

void PdfViewer::ContinuePreparing()
{
    if (m_reading.valid())
    {
        if (m_reading.wait_for(std::chrono::seconds(0)) !=
            std::future_status::ready)
            return;
        FileData file = m_reading.get();
        if (file.path == m_prepareTarget)
            m_prepared = OpenDocument(std::move(file));
        return;
    }
    // A file that failed keeps its path here, so it isn't tried every frame.
    if (m_prepared.file.path == m_prepareTarget)
        return;
    DiscardPrepared();
    if (!m_prepareTarget.empty())
        m_reading = std::async(std::launch::async, ReadPdfFile, m_prepareTarget);
}

// -----------------------------------------------------------------------------
// Pages
// -----------------------------------------------------------------------------

void PdfViewer::NextPage()
{
    if (CanGoNext())
        m_currentPage += m_pagesPerView;
}

void PdfViewer::PreviousPage()
{
    if (CanGoPrevious())
        m_currentPage = (std::max)(0, m_currentPage - m_pagesPerView);
}

void PdfViewer::GoToPage(int page)
{
    if (page >= 0 && page < m_pageCount)
        m_currentPage = page - page % m_pagesPerView;
}

void PdfViewer::SetPagesPerView(int count)
{
    m_pagesPerView = std::clamp(count, 1, 2);
    m_currentPage -= m_currentPage % m_pagesPerView;
}

int PdfViewer::GetVisiblePageCount() const
{
    return (std::min)(m_pagesPerView, m_pageCount - m_currentPage);
}

void PdfViewer::SetZoom(float zoom)
{
    zoom = (zoom < MIN_ZOOM) ? MIN_ZOOM : (zoom > MAX_ZOOM) ? MAX_ZOOM
                                                            : zoom;
    m_zoomLevel = zoom;
}

void PdfViewer::ZoomIn(float factor) { SetZoom(m_zoomLevel * factor); }

void PdfViewer::ZoomOut(float factor) { SetZoom(m_zoomLevel / factor); }

void PdfViewer::Update()
{
    FreeRetiredTextures();
    if (!m_document)
        return;

    const int current = m_currentPage;
    const int n = m_pagesPerView;
    for (auto it = m_pages.begin(); it != m_pages.end();)
    {
        if (it->first >= current - n && it->first < current + 2 * n)
        {
            ++it;
            continue;
        }
        RetireTexture(it->second);
        it = m_pages.erase(it);
    }

    bool renderedVisible = false;
    for (int page = current; page < current + GetVisiblePageCount(); page++)
        renderedVisible = RenderPage(page) || renderedVisible;
    if (renderedVisible)
        return;

    // One more per frame: the next pages first, then the previous ones.
    for (int page = current + n; page < current + 2 * n; page++)
    {
        if (RenderPage(page))
            return;
    }
    for (int page = current - 1; page >= current - n; page--)
    {
        if (RenderPage(page))
            return;
    }
    ContinuePreparing();
}

void PdfViewer::SetRenderScale(double needed)
{
    // Few steps, so that resizing and zooming seldom render anything. The small
    // tolerance absorbs rounding.
    constexpr double kSteps[] = {BASE_RENDER_SCALE, 3.0, 4.0, 6.0};
    m_renderScale = kSteps[3];
    for (const double step : kSteps)
    {
        if (needed <= step * 1.01)
        {
            m_renderScale = step;
            return;
        }
    }
}

const PdfViewer::PageTexture &PdfViewer::GetPageTexture(int page) const
{
    static const PageTexture none;
    const auto found = m_pages.find(page);
    return found == m_pages.end() ? none : found->second;
}

/** Render a page unless it is ready. Returns false if nothing to do. */
bool PdfViewer::RenderPage(int page)
{
    if (page < 0 || page >= m_pageCount)
        return false;
    const auto found = m_pages.find(page);
    if (found != m_pages.end())
    {
        if (found->second.scale == m_renderScale)
            return false;
        RetireTexture(found->second);
    }
    m_pages[page] =
        RenderToTexture(m_document, page, m_renderScale, MAX_PAGE_PIXELS);
    return true;
}

PdfViewer::PageTexture PdfViewer::RenderToTexture(FPDF_DOCUMENT document,
                                                  int page, double scale,
                                                  int maxTextureSize)
{
    PageTexture result;
    result.scale = scale;
    m_renderCount++;

    FPDF_PAGE handle = FPDF_LoadPage(document, page);
    if (!handle)
    {
        printf("[PdfViewer] Failed to load page %d\n", page);
        return result;
    }
    const double pageWidth = FPDF_GetPageWidth(handle);
    const double pageHeight = FPDF_GetPageHeight(handle);
    if (!std::isfinite(pageWidth) || !std::isfinite(pageHeight) ||
        pageWidth <= 0.0 || pageHeight <= 0.0)
    {
        printf("[PdfViewer] Page %d has no size\n", page);
        FPDF_ClosePage(handle);
        return result;
    }

    const double renderScale =
        (std::min)(scale, maxTextureSize / (std::max)(pageWidth, pageHeight));
    const int width =
        (std::max)(1, static_cast<int>(std::lround(pageWidth * renderScale)));
    const int height =
        (std::max)(1, static_cast<int>(std::lround(pageHeight * renderScale)));

    // Starts out white, in the BGRA format that PDFium draws.
    const int stride = width * 4;
    std::vector<unsigned char> buffer(
        static_cast<size_t>(stride) * static_cast<size_t>(height), 0xFF);
    FPDF_BITMAP bitmap = FPDFBitmap_CreateEx(width, height, FPDFBitmap_BGRA,
                                             buffer.data(), stride);
    if (!bitmap)
    {
        printf("[PdfViewer] Failed to allocate page bitmap\n");
        FPDF_ClosePage(handle);
        return result;
    }
    // LCD text rendering improves perceived sharpness on screen.
    FPDF_RenderPageBitmap(bitmap, handle, 0, 0, width, height, 0,
                          FPDF_ANNOT | FPDF_LCD_TEXT);
    FPDFBitmap_Destroy(bitmap);
    FPDF_ClosePage(handle);

    glGenTextures(1, &result.texture);
    glBindTexture(GL_TEXTURE_2D, result.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_BGRA,
                 GL_UNSIGNED_BYTE, buffer.data());

    result.width = width;
    result.height = height;
    return result;
}

const PdfViewer::PageTexture &PdfViewer::GetThumbnail(int page) const
{
    static const PageTexture none;
    const auto found = m_thumbnails.find(page);
    return found == m_thumbnails.end() ? none : found->second;
}

bool PdfViewer::RenderThumbnail(int page)
{
    if (page < 0 || page >= m_pageCount || m_thumbnails.count(page))
        return false;

    constexpr double kWidth = 220.0;
    const double pageWidth = m_pageSizes[static_cast<size_t>(page)].width;
    m_thumbnails[page] = RenderToTexture(
        m_document, page, pageWidth > 0.0 ? kWidth / pageWidth : 1.0, 1024);
    return true;
}
