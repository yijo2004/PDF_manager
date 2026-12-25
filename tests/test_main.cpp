#include "test_support.h"

#include <exception>

static int g_failures = 0;

std::vector<TestCase> &AllTests()
{
    static std::vector<TestCase> tests;
    return tests;
}

void ReportFailure(const char *file, int line, const std::string &message)
{
    g_failures++;
    std::cerr << "    " << file << ":" << line << ": " << message << "\n";
}

int main()
{
    int failedTests = 0;
    for (const TestCase &test : AllTests())
    {
        const int before = g_failures;
        try
        {
            test.run();
        }
        catch (const std::exception &e)
        {
            ReportFailure(test.name, 0, std::string("exception: ") + e.what());
        }
        const bool passed = g_failures == before;
        failedTests += passed ? 0 : 1;
        std::cout << (passed ? "PASS " : "FAIL ") << test.name << std::endl;
    }
    std::cout << AllTests().size() - static_cast<size_t>(failedTests) << "/"
              << AllTests().size() << " tests passed\n";
    return failedTests == 0 ? 0 : 1;
}
