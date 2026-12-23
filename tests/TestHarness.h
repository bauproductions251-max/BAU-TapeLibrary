#pragma once

#include <cstdio>
#include <vector>

// Tiny self-registering test harness: TEST(name) { CHECK(cond); }
struct Registry
{
    struct Entry
    {
        const char* name;
        void (*fn)();
    };

    static std::vector<Entry>& tests()
    {
        static std::vector<Entry> t;
        return t;
    }

    static int& failures()
    {
        static int f = 0;
        return f;
    }
};

#define TEST(name)                                                          \
    static void name();                                                     \
    static struct name##_registrar                                          \
    {                                                                       \
        name##_registrar() { Registry::tests().push_back ({ #name, &name }); } \
    } name##_instance;                                                      \
    static void name()

#define CHECK(cond)                                                         \
    do                                                                      \
    {                                                                       \
        if (! (cond))                                                       \
        {                                                                   \
            ++Registry::failures();                                         \
            std::printf ("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
        }                                                                   \
    } while (0)
