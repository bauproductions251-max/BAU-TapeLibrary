#include "TestHarness.h"

TEST(registry_runs)
{
    CHECK(1 + 1 == 2);
}

int main()
{
    int passed = 0, failed = 0;

    for (auto& t : Registry::tests())
    {
        const int before = Registry::failures();
        std::printf("[ RUN  ] %s\n", t.name);
        t.fn();
        if (Registry::failures() == before)
            ++passed;
        else
            ++failed;
    }

    std::printf("%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
