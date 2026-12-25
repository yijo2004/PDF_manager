#include "pdf_viewer.h"

#include "path_utils.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>

PdfViewer::PdfViewer() {}

PdfViewer::~PdfViewer() { Close(); }

bool PdfViewer::Load(const std::string &filepath)
{
    // Read file into memory to avoid path encoding issues on Windows
    const std::filesystem::path path = PathFromUtf8(filepath);
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open())
    {
        printf("[PdfViewer] Failed to open file: %s\n", filepath.c_str());
        return false;
    }

    std::streamsize fileSize = file.tellg();
    if (fileSize <= 0 ||
        fileSize > static_cast<std::streamsize>(
                       (std::numeric_limits<int>::max)()))
    {
        printf("[PdfViewer] Invalid or unsupported file size\n");
        return false;
    }
    file.seekg(0, std::ios::beg);

    std::vector<unsigned char> pdfData(static_cast<size_t>(fileSize));
    if (!file.read(reinterpret_cast<char *>(pdfData.data()), fileSize))
    {
        printf("[PdfViewer] Failed to read file contents\n");
        return false;
    }
    file.close();

    // Load PDF from memory
    FPDF_DOCUMENT document = FPDF_LoadMemDocument(
        pdfData.data(), static_cast<int>(pdfData.size()), nullptr);
    if (!document)
    {
        unsigned long error = FPDF_GetLastError();
        printf("[PdfViewer] Failed to load PDF: error code %lu\n", error);
        return false;
    }

    const int pageCount = FPDF_GetPageCount(document);
    if (pageCount <= 0)
    {
        printf("[PdfViewer] PDF contains no readable pages\n");
        FPDF_CloseDocument(document);
        return false;
    }

    // Render the first page before closing the current document, so a file that
    // can't be displayed leaves the viewer as it was.
    FPDF_PAGE page = FPDF_LoadPage(document, 0);
    GLuint texture = 0;
    int textureWidth = 0;
    int textureHeight = 0;
    if (!page ||
        !RenderPageToGLTexture(page, BASE_RENDER_SCALE, 4096, true, texture,
                               textureWidth, textureHeight))
    {
        printf("[PdfViewer] Failed to render the first page\n");
        if (page)
            FPDF_ClosePage(page);
        FPDF_CloseDocument(document);
        return false;
    }

    Close();
    m_pdfData = std::move(pdfData);
    m_document = document;
    m_page = page;
    m_texture = texture;
    m_textureWidth = textureWidth;
    m_textureHeight = textureHeight;
    m_pageNativeWidth = FPDF_GetPageWidth(page);
    m_pageNativeHeight = FPDF_GetPageHeight(page);
    m_pageCount = pageCount;
    m_currentPage = 0;
    m_zoomLevel = 1.0f;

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
    if (m_page)
    {
        FPDF_ClosePage(m_page);
        m_page = nullptr;
    }
    if (m_document)
    {
        FPDF_CloseDocument(m_document);
        m_document = nullptr;
    }

    CleanupTexture();
    CleanupThumbnails();

    m_pdfData.clear();
    m_currentPage = 0;
    m_pageCount = 0;
    m_zoomLevel = 1.0f;
    m_needsRender = false;
    m_filename.clear();
    m_filepath.clear();
    m_pageNativeWidth = 0.0;
    m_pageNativeHeight = 0.0;
}

void PdfViewer::CleanupTexture()
{
    if (m_texture)
    {
        glDeleteTextures(1, &m_texture);
        m_texture = 0;
    }
    m_textureWidth = 0;
    m_textureHeight = 0;
}

void PdfViewer::NextPage()
{
    if (CanGoNext())
    {
        m_currentPage++;
        m_needsRender = true;
    }
}

void PdfViewer::PreviousPage()
{
    if (CanGoPrevious())
    {
        m_currentPage--;
        m_needsRender = true;
    }
}

void PdfViewer::GoToPage(int page)
{
    if (page >= 0 && page < m_pageCount && page != m_currentPage)
    {
        m_currentPage = page;
        m_needsRender = true;
    }
}

void PdfViewer::SetZoom(float zoom)
{
    zoom = (zoom < MIN_ZOOM) ? MIN_ZOOM : (zoom > MAX_ZOOM) ? MAX_ZOOM
                                                            : zoom;
    m_zoomLevel = zoom;
    // Zoom is display-only; no re-render needed.
}

void PdfViewer::ZoomIn(float factor) { SetZoom(m_zoomLevel * factor); }

void PdfViewer::ZoomOut(float factor) { SetZoom(m_zoomLevel / factor); }

void PdfViewer::Update()
{
    if (m_needsRender && m_document)
    {
        RenderPageToTexture();
        m_needsRender = false;
    }
}

bool PdfViewer::RenderPageToTexture()
{
    if (!m_document || m_currentPage < 0 || m_currentPage >= m_pageCount)
        return false;

    // Close previous page if open
    if (m_page)
    {
        FPDF_ClosePage(m_page);
        m_page = nullptr;
    }

    // Load the current page
    m_page = FPDF_LoadPage(m_document, m_currentPage);
    if (!m_page)
    {
        printf("[PdfViewer] Failed to load page %d\n", m_currentPage);
        CleanupTexture();
        return false;
    }

    // Get page dimensions and store native size
    double pageWidth = FPDF_GetPageWidth(m_page);
    double pageHeight = FPDF_GetPageHeight(m_page);
    if (!std::isfinite(pageWidth) || !std::isfinite(pageHeight) ||
        pageWidth <= 0.0 || pageHeight <= 0.0)
    {
        printf("[PdfViewer] Invalid page dimensions\n");
        CleanupTexture();
        return false;
    }
    m_pageNativeWidth = pageWidth;
    m_pageNativeHeight = pageHeight;

    // Render at fixed high-quality scale (independent of display zoom)
    return RenderPageToGLTexture(m_page, BASE_RENDER_SCALE, 4096, true,
                                 m_texture, m_textureWidth, m_textureHeight);
}

bool PdfViewer::RenderPageToGLTexture(FPDF_PAGE page, double scale,
                                      int maxTextureSize, bool crispMagnify,
                                      GLuint &texture, int &outWidth,
                                      int &outHeight)
{
    const double pageWidth = FPDF_GetPageWidth(page);
    const double pageHeight = FPDF_GetPageHeight(page);
    if (!std::isfinite(pageWidth) || !std::isfinite(pageHeight) ||
        pageWidth <= 0.0 || pageHeight <= 0.0)
        return false;

    const double renderScale =
        (std::min)(scale,
                   (std::min)(static_cast<double>(maxTextureSize) / pageWidth,
                              static_cast<double>(maxTextureSize) /
                                  pageHeight));
    const int renderWidth = (std::max)(
        1, static_cast<int>(std::lround(pageWidth * renderScale)));
    const int renderHeight = (std::max)(
        1, static_cast<int>(std::lround(pageHeight * renderScale)));

    // Allocate bitmap buffer (BGRA format)
    const int stride = renderWidth * 4;
    std::vector<unsigned char> buffer(
        static_cast<size_t>(stride) * static_cast<size_t>(renderHeight),
        0xFF);

    FPDF_BITMAP bitmap = FPDFBitmap_CreateEx(
        renderWidth, renderHeight, FPDFBitmap_BGRA, buffer.data(), stride);
    if (!bitmap)
    {
        printf("[PdfViewer] Failed to allocate page bitmap\n");
        return false;
    }

    FPDFBitmap_FillRect(bitmap, 0, 0, renderWidth, renderHeight, 0xFFFFFFFF);

    // LCD text rendering improves perceived sharpness on screen.
    FPDF_RenderPageBitmap(bitmap, page, 0, 0, renderWidth, renderHeight, 0,
                          FPDF_ANNOT | FPDF_LCD_TEXT);
    FPDFBitmap_Destroy(bitmap);

    // Convert BGRA to RGBA for OpenGL
    for (int i = 0; i < renderWidth * renderHeight; i++)
        std::swap(buffer[i * 4], buffer[i * 4 + 2]);

    if (texture == 0)
        glGenTextures(1, &texture);

    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                    crispMagnify ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, renderWidth, renderHeight, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, buffer.data());

    outWidth = renderWidth;
    outHeight = renderHeight;
    return true;
}

void PdfViewer::CleanupThumbnails()
{
    for (Thumbnail &thumb : m_thumbnails)
    {
        if (thumb.texture)
            glDeleteTextures(1, &thumb.texture);
    }
    m_thumbnails.clear();
}

const PdfViewer::Thumbnail &PdfViewer::GetThumbnail(int page) const
{
    static const Thumbnail empty;
    if (page < 0 || page >= static_cast<int>(m_thumbnails.size()))
        return empty;
    return m_thumbnails[static_cast<size_t>(page)];
}

void PdfViewer::UpdateThumbnails(int budget)
{
    if (!m_document || m_pageCount <= 0)
        return;

    if (static_cast<int>(m_thumbnails.size()) != m_pageCount)
        m_thumbnails.assign(static_cast<size_t>(m_pageCount), Thumbnail{});

    static constexpr double THUMB_WIDTH_PX = 220.0;
    for (int d = 0; d < m_pageCount && budget > 0; d++)
    {
        for (int sign = 0; sign < 2 && budget > 0; sign++)
        {
            if (d == 0 && sign == 1)
                continue;
            const int page = m_currentPage + (sign == 0 ? d : -d);
            if (page < 0 || page >= m_pageCount)
                continue;

            Thumbnail &thumb = m_thumbnails[static_cast<size_t>(page)];
            if (thumb.texture != 0 || thumb.failed)
                continue;

            budget--;
            FPDF_PAGE fpdfPage = FPDF_LoadPage(m_document, page);
            if (!fpdfPage)
            {
                thumb.failed = true;
                continue;
            }
            const double nativeWidth = FPDF_GetPageWidth(fpdfPage);
            const double scale =
                nativeWidth > 0.0 ? THUMB_WIDTH_PX / nativeWidth : 1.0;
            thumb.failed =
                !RenderPageToGLTexture(fpdfPage, scale, 1024, false,
                                       thumb.texture, thumb.width,
                                       thumb.height);
            FPDF_ClosePage(fpdfPage);
        }
    }
}
