#pragma once

#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "document_viewer.h"
#include "setlist_gen.h"

// A very small test harness, so the tests need no downloads.

struct TestCase
{
    const char *name;
    std::function<void()> run;
};

std::vector<TestCase> &AllTests();
void ReportFailure(const char *file, int line, const std::string &message);

struct TestRegistrar
{
    TestRegistrar(const char *name, std::function<void()> run)
    {
        AllTests().push_back({name, std::move(run)});
    }
};

#define TEST(name)                                                             \
    static void name();                                                        \
    static const TestRegistrar name##_registrar(#name, name);                  \
    static void name()

#define CHECK(condition)                                                       \
    do                                                                         \
    {                                                                          \
        if (!(condition))                                                      \
            ReportFailure(__FILE__, __LINE__, #condition);                     \
    } while (false)

template <typename A, typename B>
void CheckEqual(const char *file, int line, const char *expression,
                const A &actual, const B &expected)
{
    if (actual == expected)
        return;
    std::cerr << "    actual:   [" << actual << "]\n    expected: ["
              << expected << "]\n";
    ReportFailure(file, line, expression);
}

#define CHECK_EQ(actual, expected)                                             \
    CheckEqual(__FILE__, __LINE__, #actual " == " #expected, actual, expected)

/** A unique directory that is removed when the test ends. */
struct TempDir
{
    std::filesystem::path path;

    TempDir()
    {
        path = std::filesystem::temp_directory_path() /
               ("pdf_manager_test_" + std::to_string(std::random_device{}()));
        std::filesystem::create_directories(path);
    }
    ~TempDir()
    {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
    std::string File(const char *name) const { return (path / name).string(); }
};

inline void WriteFile(const std::string &path, const std::string &contents)
{
    std::ofstream(std::filesystem::path(path), std::ios::binary) << contents;
}

inline std::string ReadFile(const std::string &path)
{
    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

/** In-memory viewer. A path only loads if it was given a page count. */
class FakeViewer : public DocumentViewer
{
public:
    std::map<std::string, int> documents;
    std::string path;
    int page = 0;

    bool Load(const std::string &filepath) override
    {
        const auto found = documents.find(filepath);
        if (found == documents.end())
            return false;
        path = filepath;
        m_pageCount = found->second;
        page = 0;
        m_zoom = 1.0f;
        return true;
    }
    bool IsLoaded() const override { return !path.empty(); }
    int GetPageCount() const override { return m_pageCount; }
    void NextPage() override { page++; }
    void PreviousPage() override { page--; }
    void GoToPage(int target) override { page = target; }
    bool CanGoNext() const override { return page < m_pageCount - 1; }
    bool CanGoPrevious() const override { return page > 0; }
    float GetZoom() const override { return m_zoom; }
    void SetZoom(float zoom) override { m_zoom = zoom; }

private:
    int m_pageCount = 0;
    float m_zoom = 1.0f;
};

/** Append a setlist whose songs have the given paths (also used as names). */
inline size_t AddSetlist(SetlistManager &manager, const std::string &name,
                         const std::vector<std::string> &paths)
{
    const size_t index = manager.CreateSetlist(name);
    for (const std::string &path : paths)
        manager.InsertItem(index, manager.GetSetlist(index)->GetItemCount(),
                           path, path);
    return index;
}
