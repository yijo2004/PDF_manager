#include "test_support.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "path_utils.h"
#include "pdf_library.h"

namespace fs = std::filesystem;

namespace
{
const std::string kKorean = "\xED\x95\x9C\xEA\xB8\x80";     // Hangeul, UTF-8
const std::string kKoreanCp949 = "\xC7\xD1\xB1\xDB";        // same, CP949
} // namespace

TEST(utf8_is_told_apart_from_other_text)
{
    CHECK(IsValidUtf8(""));
    CHECK(IsValidUtf8("plain.pdf"));
    CHECK(IsValidUtf8(kKorean));
    CHECK(IsValidUtf8("\xF0\x9F\x8E\xB5"));          // 4-byte character
    CHECK(!IsValidUtf8(kKoreanCp949));
    CHECK(!IsValidUtf8("\xED\x95"));                 // cut short
    CHECK(!IsValidUtf8("\xC0\xAF"));                 // overlong
    CHECK(!IsValidUtf8("\xED\xA0\x80"));             // surrogate
    CHECK(!IsValidUtf8("\xF5\x80\x80\x80"));         // beyond Unicode
}

TEST(path_conversion_is_lossless)
{
    // U+D55C U+AE00, independent of the system code page.
    const fs::path path = PathFromUtf8("dir/" + kKorean + ".pdf");
    CHECK(path == fs::path(u"dir/\uD55C\uAE00.pdf"));
    CHECK_EQ(PathToUtf8(path.filename()), kKorean + ".pdf");
}

TEST(library_and_setlists_work_in_a_korean_folder)
{
    TempDir dir;
    const fs::path folder = dir.path / fs::path(u"\uC545\uBCF4 \u266B");
    fs::create_directories(folder);
    for (const char16_t *name : {u"\uD55C\uAE00.PDF", u"b.pdf", u"A.pdf",
                                 u"notes.txt"})
        std::ofstream(folder / fs::path(name)) << "1";
    fs::create_directories(folder / "folder.pdf");

    PdfLibrary library;
    CHECK(library.LoadFolder(PathToUtf8(folder)));
    CHECK_EQ(library.GetFileCount(), 3u);
    if (library.GetFileCount() != 3)
        return;
    CHECK_EQ(library.GetFiles()[0].filename, "A.pdf");
    CHECK_EQ(library.GetFiles()[1].filename, "b.pdf");
    CHECK_EQ(library.GetFiles()[2].filename, kKorean + ".PDF");
    CHECK(fs::exists(PathFromUtf8(library.GetFiles()[2].fullPath)));

    const std::string file = PathToUtf8(folder / "setlists.dat");
    SetlistManager manager;
    AddSetlist(manager, kKorean, {library.GetFiles()[2].fullPath});
    CHECK(manager.SaveToFile(file));
    SetlistManager loaded;
    CHECK(loaded.LoadFromFile(file));
    CHECK_EQ(loaded.GetSetlist(0)->GetItems()[0].fullPath,
             library.GetFiles()[2].fullPath);
}

TEST(missing_library_folder_is_rejected)
{
    TempDir dir;
    PdfLibrary library;
    CHECK(library.LoadFolder(PathToUtf8(dir.path)));
    CHECK(!library.LoadFolder(PathToUtf8(dir.path / "missing")));
    CHECK_EQ(library.GetFolderPath(), PathToUtf8(dir.path));
}

#ifndef _WIN32 // Making links needs special rights on Windows.
TEST(one_unreadable_entry_does_not_hide_other_songs)
{
    TempDir dir;
    for (int i = 0; i < 20; i++)
        WriteFile(dir.File(("song" + std::to_string(i) + ".pdf").c_str()), "1");
    PdfLibrary library;
    CHECK(library.LoadFolder(PathToUtf8(dir.path)));
    CHECK(!library.HasUnreadableFiles());

    // A link to itself: asking what it is fails.
    fs::create_symlink("loop.pdf", dir.path / "loop.pdf");
    library.Refresh();
    CHECK_EQ(library.GetFileCount(), 20u);
    CHECK(library.HasUnreadableFiles());

    fs::remove(dir.path / "loop.pdf");
    library.Refresh();
    CHECK(!library.HasUnreadableFiles());
}
#endif

#ifdef _WIN32
TEST(setlists_saved_in_the_old_code_page_are_converted)
{
    if (GetACP() != 949)
    {
        std::cout << "  (skipped: needs the Korean code page)\n";
        return;
    }
    CHECK_EQ(LegacyTextToUtf8(kKoreanCp949), kKorean);

    TempDir dir;
    const std::string file = dir.File("setlists.dat");
    WriteFile(file, "SETLISTS_V4\r\nSETLIST:" + kKorean + "\r\nITEM:" +
                        kKoreanCp949 + "\tC:\\" + kKoreanCp949 +
                        ".pdf\r\nEND\r\n");
    SetlistManager manager;
    CHECK(manager.LoadFromFile(file));
    CHECK_EQ(manager.GetSetlist(0)->GetName(), kKorean);
    CHECK_EQ(manager.GetSetlist(0)->GetItems()[0].name, kKorean);
    CHECK_EQ(manager.GetSetlist(0)->GetItems()[0].fullPath,
             "C:\\" + kKorean + ".pdf");
}

TEST(windows_data_lives_next_to_the_executable)
{
    const fs::path path = PathFromUtf8(SetlistManager::GetDefaultSavePath());
    CHECK(path.is_absolute());
    CHECK(fs::exists(path.parent_path() / "setlist_tests.exe"));
    CHECK_EQ(PathToUtf8(path.filename()), "setlists.dat");
}
#endif
