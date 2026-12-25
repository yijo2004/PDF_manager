#pragma once

#include <cstdint>
#include <filesystem>
#include <future>
#include <map>
#include <string>
#include <vector>

#include <GLFW/glfw3.h>
#include <fpdfview.h>

#include "document_viewer.h"
#include "page_spread.h"

// OpenGL constants not always defined in basic headers
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_BGRA
#define GL_BGRA 0x80E1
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
        /** The render scale that was asked for. */
        double scale = 0.0;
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

    /**
     * Pixels per point needed to show pages sharply at their current size. The
     * pages are rendered again by Update() when that makes a real difference.
     */
    void SetRenderScale(double needed);

    /**
     * @brief Get a file ready in the background, so that Load() of the same
     *        path is quick. Only the latest path is kept; empty for none.
     *
     * Update() does the work when the open document leaves nothing to do.
     */
    void Prepare(const std::string &filepath) { m_prepareTarget = filepath; }

    /** Goes up with everything rendered, i.e. while there is work to do. */
    unsigned int GetRenderCount() const { return m_renderCount; }

    // --- Thumbnails ---

    /**
     * @brief Render a thumbnail unless that was done before. Call it for the
     *        ones on screen. Returns false if there was nothing to do.
     */
    bool RenderThumbnail(int page);

    /** Thumbnail for a page; texture == 0 until it has been rendered. */
    const PageTexture &GetThumbnail(int page) const;

    // --- Document Info ---
    
    const std::string& GetFilename() const { return m_filename; }
    const std::string& GetFilepath() const { return m_filepath; }
    

private:
    /** A file in memory; no bytes if it couldn't be read. */
    struct FileData
    {
        std::string path;
        std::vector<unsigned char> bytes;
        std::filesystem::file_time_type modified{};
    };
    /** PDFium needs the bytes for as long as the document is open. */
    struct OpenedDocument
    {
        FileData file;
        FPDF_DOCUMENT document = nullptr;
        PageTexture firstPage;
    };

    static FileData ReadPdfFile(const std::string &filepath);
    static bool IsUnchanged(const FileData &file);
    /** Open the file and render its first page. */
    OpenedDocument OpenDocument(FileData file);
    void DiscardPrepared();
    OpenedDocument TakePrepared(const std::string &filepath);
    void ContinuePreparing();

    bool RenderPage(int page);
    void RetireTexture(const PageTexture &rendered);
    void CleanupTextures();
    /** No texture if the page can't be rendered. */
    PageTexture RenderToTexture(FPDF_DOCUMENT document, int page, double scale,
                                int maxTextureSize);

    /** Textures of closed documents, to be freed once nothing draws them. */
    std::vector<GLuint> m_retiredTextures;

    // PDFium handles
    FPDF_DOCUMENT m_document = nullptr;

    // PDF data kept in memory (required by FPDF_LoadMemDocument)
    std::vector<unsigned char> m_pdfData;

    // The file being prepared. Only reading it happens on another thread;
    // PDFium and OpenGL must stay on this one.
    std::string m_prepareTarget;
    std::future<FileData> m_reading;
    OpenedDocument m_prepared;

    unsigned int m_renderCount = 0;
    /** Thumbnails rendered so far. Broken pages have no texture. */
    std::map<int, PageTexture> m_thumbnails;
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
    
    // Lowest render scale. Zoom and large screens ask for more.
    static constexpr double BASE_RENDER_SCALE = 2.0;
    static constexpr int MAX_PAGE_PIXELS = 4096;
    double m_renderScale = BASE_RENDER_SCALE;
};
