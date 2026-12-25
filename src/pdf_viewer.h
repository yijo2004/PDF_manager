#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <GLFW/glfw3.h>
#include <fpdfview.h>

#include "document_viewer.h"
#include "page_spread.h"

// OpenGL constant not always defined in basic headers
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

/**
 * @brief Manages PDF document loading, rendering, and display state.
 * 
 * Handles PDFium document lifecycle, page rendering to OpenGL textures,
 * and provides controls for navigation and zoom.
 */
class PdfViewer : public DocumentViewer
{
public:
    PdfViewer();
    ~PdfViewer() override;

    // Prevent copying (OpenGL resources)
    PdfViewer(const PdfViewer&) = delete;
    PdfViewer& operator=(const PdfViewer&) = delete;

    // --- Document Operations ---
    
    /**
     * @brief Load a PDF file from disk.
     * @param filepath Path to the PDF file (UTF-8 encoded).
     * @return true if loaded successfully, false otherwise.
     */
    bool Load(const std::string& filepath) override;
    
    /**
     * @brief Close the current document. Its textures may still be part of the
     *        frame being drawn, so they are freed by the next Update().
     */
    void Close();
    
    /**
     * @brief Check if a document is currently loaded.
     */
    bool IsLoaded() const override { return m_document != nullptr; }

    // --- Page Navigation ---
    
    int GetCurrentPage() const { return m_currentPage; }
    int GetPageCount() const override { return m_pageCount; }
    
    void NextPage() override;
    void PreviousPage() override;
    void GoToPage(int page) override;
    
    bool CanGoNext() const override
    {
        return m_currentPage + m_pagesPerView < m_pageCount;
    }
    bool CanGoPrevious() const override { return m_currentPage > 0; }

    /**
     * @brief Show and turn one or two pages at a time. In pairs the current
     *        page is always the left one, and a last odd page stands alone.
     */
    void SetPagesPerView(int count);
    /** Pages to draw, starting at the current one. */
    int GetVisiblePageCount() const;
    const std::vector<PageSize> &GetPageSizes() const { return m_pageSizes; }

    // --- Zoom Controls ---
    
    float GetZoom() const override { return m_zoomLevel; }
    void SetZoom(float zoom) override;
    void ZoomIn(float factor = 1.25f);
    void ZoomOut(float factor = 1.25f);
    void ResetZoom() { SetZoom(1.0f); }

    // --- Rendering ---
    
    struct PageTexture
    {
        GLuint texture = 0;
        int width = 0;
        int height = 0;
    };

    /**
     * @brief Render the visible pages, then get a nearby one ready so that the
     *        next turn doesn't wait. Call once per frame.
     */
    void Update();

    /** Free the textures of closed documents now, before OpenGL goes away. */
    void FreeRetiredTextures();

    /** A rendered page; texture == 0 if it isn't ready or can't be shown. */
    const PageTexture &GetPageTexture(int page) const;
    GLuint GetTexture() const { return GetPageTexture(m_currentPage).texture; }
    int GetTextureWidth() const { return GetPageTexture(m_currentPage).width; }
    int GetTextureHeight() const { return GetPageTexture(m_currentPage).height; }

    // --- Thumbnails ---

    struct Thumbnail
    {
        GLuint texture = 0;
        int width = 0;
        int height = 0;
        bool failed = false; // could not be rendered; don't retry
    };

    /**
     * @brief Lazily render up to `budget` missing thumbnails, nearest to the
     *        current page first. Call once per frame while thumbnails are shown.
     */
    void UpdateThumbnails(int budget = 2);

    /** Thumbnail for a page; texture == 0 until it has been rendered. */
    const Thumbnail &GetThumbnail(int page) const;

    // --- Document Info ---
    
    const std::string& GetFilename() const { return m_filename; }
    const std::string& GetFilepath() const { return m_filepath; }
    

private:
    bool RenderPage(int page);
    void CleanupPages();
    void CleanupThumbnails();
    static bool RenderPageToGLTexture(FPDF_PAGE page, double scale,
                                      int maxTextureSize, bool crispMagnify,
                                      GLuint &texture, int &outWidth,
                                      int &outHeight);

    std::vector<Thumbnail> m_thumbnails;
    /** Textures of closed documents, to be freed once nothing draws them. */
    std::vector<GLuint> m_retiredTextures;

    // PDFium handles
    FPDF_DOCUMENT m_document = nullptr;
    
    // PDF data kept in memory (required by FPDF_LoadMemDocument)
    std::vector<unsigned char> m_pdfData;
    
    /** Rendered pages near the current one. Broken pages have no texture. */
    std::map<int, PageTexture> m_pages;
    std::vector<PageSize> m_pageSizes;

    // State
    int m_currentPage = 0;
    int m_pageCount = 0;
    int m_pagesPerView = 1;
    float m_zoomLevel = 1.0f;
    std::string m_filename;
    std::string m_filepath;
    
    // Zoom limits
    static constexpr float MIN_ZOOM = 0.1f;
    static constexpr float MAX_ZOOM = 5.0f;
    
    // Base render scale — renders texture at this multiple of native size
    // for crisp display. Zoom only affects display, not render resolution.
    static constexpr double BASE_RENDER_SCALE = 2.0;
};
