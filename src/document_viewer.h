#pragma once

#include <string>

/**
 * @brief The part of a document viewer that setlist playback depends on.
 *
 * Keeps SetlistManager independent of PDFium and OpenGL so it can be tested
 * without a window. PdfViewer is the real implementation.
 */
class DocumentViewer
{
public:
    virtual ~DocumentViewer() = default;

    virtual bool Load(const std::string &filepath) = 0;
    virtual bool IsLoaded() const = 0;

    virtual int GetPageCount() const = 0;
    virtual void NextPage() = 0;
    virtual void PreviousPage() = 0;
    virtual void GoToPage(int page) = 0;
    virtual bool CanGoNext() const = 0;
    virtual bool CanGoPrevious() const = 0;

    virtual float GetZoom() const = 0;
    virtual void SetZoom(float zoom) = 0;
};
