#include "test_support.h"

#include <set>

#include "pdf_viewer.h"

// A fake PDFium. A "PDF" is a file holding its page count, optionally followed
// by the digits of pages that fail to load: "8:12" is 8 pages, 1 and 2 broken.

namespace
{
struct FakeDocument
{
    int pageCount = 0;
    std::set<int> broken;
};
struct FakePage
{
};
int g_openDocuments = 0;
int g_openPages = 0;
int g_pageLoads = 0;
} // namespace

extern "C"
{
FPDF_DOCUMENT FPDF_LoadMemDocument(const void *data, int size, FPDF_BYTESTRING)
{
    const std::string text(static_cast<const char *>(data),
                           static_cast<size_t>(size));
    if (text[0] < '0' || text[0] > '9')
        return nullptr;
    auto *document = new FakeDocument;
    document->pageCount = text[0] - '0';
    for (size_t i = 2; i < text.size(); i++)
        document->broken.insert(text[i] - '0');
    g_openDocuments++;
    return reinterpret_cast<FPDF_DOCUMENT>(document);
}
void FPDF_CloseDocument(FPDF_DOCUMENT document)
{
    delete reinterpret_cast<FakeDocument *>(document);
    g_openDocuments--;
}
int FPDF_GetPageCount(FPDF_DOCUMENT document)
{
    return reinterpret_cast<FakeDocument *>(document)->pageCount;
}
unsigned long FPDF_GetLastError() { return FPDF_ERR_FORMAT; }
FPDF_PAGE FPDF_LoadPage(FPDF_DOCUMENT document, int page)
{
    g_pageLoads++;
    if (reinterpret_cast<FakeDocument *>(document)->broken.count(page))
        return nullptr;
    g_openPages++;
    return reinterpret_cast<FPDF_PAGE>(new FakePage);
}
void FPDF_ClosePage(FPDF_PAGE page)
{
    delete reinterpret_cast<FakePage *>(page);
    g_openPages--;
}
FPDF_BOOL FPDF_GetPageSizeByIndexF(FPDF_DOCUMENT, int, FS_SIZEF *size)
{
    size->width = 6.0f;
    size->height = 8.0f;
    return 1;
}
double FPDF_GetPageWidth(FPDF_PAGE) { return 6.0; }
double FPDF_GetPageHeight(FPDF_PAGE) { return 8.0; }
FPDF_BITMAP FPDFBitmap_CreateEx(int, int, int, void *buffer, int)
{
    return reinterpret_cast<FPDF_BITMAP>(buffer);
}
FPDF_BOOL FPDFBitmap_FillRect(FPDF_BITMAP, int, int, int, int, FPDF_DWORD)
{
    return 1;
}
void FPDF_RenderPageBitmap(FPDF_BITMAP, FPDF_PAGE, int, int, int, int, int, int)
{
}
void FPDFBitmap_Destroy(FPDF_BITMAP) {}
}

TEST(failed_load_keeps_the_open_document)
{
    TempDir dir;
    WriteFile(dir.File("good.pdf"), "3");
    WriteFile(dir.File("broken_first_page.pdf"), "2:0");
    WriteFile(dir.File("not_a_pdf.pdf"), "hello");
    WriteFile(dir.File("no_pages.pdf"), "0");
    WriteFile(dir.File("empty.pdf"), "");

    PdfViewer viewer;
    CHECK(viewer.Load(dir.File("good.pdf")));
    viewer.NextPage();
    viewer.Update();
    viewer.SetZoom(1.5f);
    const GLuint texture = viewer.GetTexture();

    for (const char *name : {"broken_first_page.pdf", "not_a_pdf.pdf",
                             "no_pages.pdf", "empty.pdf", "missing.pdf"})
    {
        CHECK(!viewer.Load(dir.File(name)));
        CHECK(viewer.IsLoaded());
        CHECK_EQ(viewer.GetFilename(), "good.pdf");
        CHECK_EQ(viewer.GetPageCount(), 3);
        CHECK_EQ(viewer.GetCurrentPage(), 1);
        CHECK_EQ(viewer.GetZoom(), 1.5f);
        CHECK_EQ(viewer.GetTexture(), texture);
        CHECK(g_liveTextures.count(texture) == 1);
    }
}

TEST(broken_pages_do_not_block_other_thumbnails)
{
    TempDir dir;
    WriteFile(dir.File("a.pdf"), "8:12");
    PdfViewer viewer;
    CHECK(viewer.Load(dir.File("a.pdf")));
    for (int frame = 0; frame < 20; frame++)
        viewer.UpdateThumbnails(2);
    for (int page = 0; page < 8; page++)
        CHECK_EQ(viewer.GetThumbnail(page).texture != 0,
                 page != 1 && page != 2);

    // Broken pages are not retried every frame.
    const int loads = g_pageLoads;
    viewer.UpdateThumbnails(2);
    CHECK_EQ(g_pageLoads, loads);
}

TEST(can_turn_past_a_broken_page)
{
    TempDir dir;
    WriteFile(dir.File("a.pdf"), "3:1");
    PdfViewer viewer;
    CHECK(viewer.Load(dir.File("a.pdf")));
    viewer.NextPage();
    viewer.Update();
    CHECK(viewer.IsLoaded());
    CHECK_EQ(viewer.GetTexture(), 0u);
    viewer.NextPage();
    viewer.Update();
    CHECK(viewer.GetTexture() != 0);
}

TEST(viewer_releases_everything)
{
    TempDir dir;
    WriteFile(dir.File("a.pdf"), "3");
    WriteFile(dir.File("b.pdf"), "2:0");
    {
        PdfViewer viewer;
        CHECK(viewer.Load(dir.File("a.pdf")));
        viewer.UpdateThumbnails(5);
        CHECK(viewer.Load(dir.File("a.pdf")));
        CHECK(!viewer.Load(dir.File("b.pdf")));
    }
    CHECK_EQ(g_openDocuments, 0);
    CHECK_EQ(g_openPages, 0);
    CHECK_EQ(g_liveTextures.size(), 0u);
}

TEST(textures_stay_alive_until_the_frame_using_them_is_drawn)
{
    TempDir dir;
    WriteFile(dir.File("a.pdf"), "3");
    WriteFile(dir.File("b.pdf"), "2");
    PdfViewer viewer;
    CHECK(viewer.Load(dir.File("a.pdf")));
    viewer.UpdateThumbnails(1);
    const GLuint page = viewer.GetTexture();
    const GLuint thumbnail = viewer.GetThumbnail(0).texture;

    CHECK(viewer.Load(dir.File("b.pdf")));
    CHECK(g_liveTextures.count(page) == 1);
    CHECK(g_liveTextures.count(thumbnail) == 1);
    viewer.Update(); // the next frame
    CHECK(g_liveTextures.count(page) == 0);
    CHECK(g_liveTextures.count(thumbnail) == 0);

    // Also when no document is left to update.
    viewer.Close();
    CHECK(!g_liveTextures.empty());
    viewer.Update();
    CHECK(g_liveTextures.empty());
}

// --- Two pages at a time ------------------------------------------------------

TEST(pairs_turn_together)
{
    TempDir dir;
    WriteFile(dir.File("a.pdf"), "5");
    PdfViewer viewer;
    CHECK(viewer.Load(dir.File("a.pdf")));
    viewer.SetPagesPerView(2);
    CHECK(!viewer.CanGoPrevious());
    CHECK_EQ(viewer.GetVisiblePageCount(), 2);
    viewer.NextPage();
    CHECK_EQ(viewer.GetCurrentPage(), 2);
    viewer.NextPage();
    CHECK_EQ(viewer.GetCurrentPage(), 4);
    CHECK_EQ(viewer.GetVisiblePageCount(), 1);
    CHECK(!viewer.CanGoNext());
    viewer.NextPage();
    CHECK_EQ(viewer.GetCurrentPage(), 4);
    viewer.PreviousPage();
    CHECK_EQ(viewer.GetCurrentPage(), 2);
    viewer.PreviousPage();
    CHECK_EQ(viewer.GetCurrentPage(), 0);
}

TEST(going_back_into_a_song_shows_its_last_pages)
{
    TempDir dir;
    WriteFile(dir.File("four.pdf"), "4");
    WriteFile(dir.File("three.pdf"), "3");
    PdfViewer viewer;
    CHECK(viewer.Load(dir.File("four.pdf")));
    viewer.SetPagesPerView(2);
    viewer.GoToPage(3);
    CHECK_EQ(viewer.GetCurrentPage(), 2);
    // The view stays in pairs when the next song is opened.
    CHECK(viewer.Load(dir.File("three.pdf")));
    viewer.GoToPage(2);
    CHECK_EQ(viewer.GetCurrentPage(), 2);
    CHECK_EQ(viewer.GetVisiblePageCount(), 1);
}

TEST(switching_to_pairs_keeps_the_page_visible)
{
    TempDir dir;
    WriteFile(dir.File("a.pdf"), "5");
    PdfViewer viewer;
    CHECK(viewer.Load(dir.File("a.pdf")));
    viewer.GoToPage(3);
    viewer.SetPagesPerView(2);
    CHECK_EQ(viewer.GetCurrentPage(), 2);
    viewer.SetPagesPerView(1);
    CHECK_EQ(viewer.GetCurrentPage(), 2);
    CHECK_EQ(viewer.GetVisiblePageCount(), 1);
}

TEST(broken_page_in_a_pair_does_not_block_the_other)
{
    TempDir dir;
    WriteFile(dir.File("a.pdf"), "4:1");
    PdfViewer viewer;
    CHECK(viewer.Load(dir.File("a.pdf")));
    viewer.SetPagesPerView(2);
    viewer.Update();
    CHECK(viewer.GetPageTexture(0).texture != 0);
    CHECK_EQ(viewer.GetPageTexture(1).texture, 0u);
}

TEST(next_pages_are_ready_before_the_turn)
{
    TempDir dir;
    WriteFile(dir.File("a.pdf"), "9");
    PdfViewer viewer;
    CHECK(viewer.Load(dir.File("a.pdf")));
    viewer.SetPagesPerView(2);
    for (int frame = 0; frame < 10; frame++)
        viewer.Update();
    viewer.NextPage();
    CHECK(viewer.GetPageTexture(2).texture != 0);
    CHECK(viewer.GetPageTexture(3).texture != 0);
    // Only nearby pages are kept.
    viewer.GoToPage(8);
    for (int frame = 0; frame < 10; frame++)
        viewer.Update();
    CHECK_EQ(viewer.GetPageTexture(0).texture, 0u);
    // Once everything is ready, nothing more is rendered.
    const int loads = g_pageLoads;
    viewer.Update();
    CHECK_EQ(g_pageLoads, loads);
}

TEST(page_sizes_are_known_after_loading)
{
    TempDir dir;
    WriteFile(dir.File("a.pdf"), "3");
    PdfViewer viewer;
    CHECK(viewer.Load(dir.File("a.pdf")));
    CHECK_EQ(viewer.GetPageSizes().size(), 3u);
    CHECK_EQ(viewer.GetPageSizes()[2].height, 8.0);
}
