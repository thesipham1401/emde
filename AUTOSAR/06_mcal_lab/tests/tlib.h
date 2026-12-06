/* tlib.h - tiny test framework for the MCAL lab (no dependencies).
 * Each tests/test_<name>.c defines:  const Tlib_Suite Suite_<Name> = { "<Name>", setup, cases, count };
 * build.py generates the suite list; tests/test_main.c runs them. */
#ifndef TLIB_H
#define TLIB_H

#include <stdio.h>
#include "Det.h"
#include "vmcu.h"

typedef struct {
    int         step;    /* exercise step that unlocks this test (0 = provided code) */
    const char *name;
    void      (*fn)(void);
} Tlib_Case;

typedef struct {
    const char      *name;
    void           (*setup)(void);   /* called before each test, after Vmcu_Reset; may be NULL */
    const Tlib_Case *cases;
    unsigned         count;
} Tlib_Suite;

#define TLIB_CASE(step, fn) { (step), #fn, fn }
#define TLIB_COUNT(arr)     (sizeof(arr) / sizeof((arr)[0]))

void Tlib_Fail(const char *file, int line, const char *fmt, ...);

#define EXPECT_TRUE(c) \
    do { if (!(c)) Tlib_Fail(__FILE__, __LINE__, "expected %s", #c); } while (0)

#define EXPECT_EQ(a, b) \
    do { unsigned long long tlib_a_ = (unsigned long long)(a), tlib_b_ = (unsigned long long)(b); \
         if (tlib_a_ != tlib_b_) Tlib_Fail(__FILE__, __LINE__, "%s == %s: got %llu (0x%llX), expected %llu (0x%llX)", \
                                           #a, #b, tlib_a_, tlib_a_, tlib_b_, tlib_b_); } while (0)

#define EXPECT_NEAR(a, b, tol) \
    do { long long tlib_a_ = (long long)(a), tlib_b_ = (long long)(b), tlib_d_ = tlib_a_ - tlib_b_; \
         if (tlib_d_ < 0) tlib_d_ = -tlib_d_; \
         if (tlib_d_ > (long long)(tol)) Tlib_Fail(__FILE__, __LINE__, "%s ~= %s: got %lld, expected %lld (+/- %lld)", \
                                                  #a, #b, tlib_a_, tlib_b_, (long long)(tol)); } while (0)

/* the last DET report must be exactly (module, api, error) */
#define EXPECT_DET(module, api, error) \
    do { DetSpy_EntryType tlib_e_ = DetSpy_Last(); \
         if (DetSpy_Count() == 0u) Tlib_Fail(__FILE__, __LINE__, "expected a DET report (api 0x%02X, error 0x%02X), got none", (unsigned)(api), (unsigned)(error)); \
         else if (tlib_e_.ModuleId != (module) || tlib_e_.ApiId != (api) || tlib_e_.ErrorId != (error)) \
             Tlib_Fail(__FILE__, __LINE__, "expected DET (module %u, api 0x%02X, error 0x%02X), got (module %u, api 0x%02X, error 0x%02X)", \
                       (unsigned)(module), (unsigned)(api), (unsigned)(error), \
                       (unsigned)tlib_e_.ModuleId, (unsigned)tlib_e_.ApiId, (unsigned)tlib_e_.ErrorId); } while (0)

#define EXPECT_NO_DET() \
    do { if (DetSpy_Count() != 0u) { DetSpy_EntryType tlib_e_ = DetSpy_Last(); \
         Tlib_Fail(__FILE__, __LINE__, "unexpected DET report (module %u, api 0x%02X, error 0x%02X)", \
                   (unsigned)tlib_e_.ModuleId, (unsigned)tlib_e_.ApiId, (unsigned)tlib_e_.ErrorId); } } while (0)

#endif /* TLIB_H */
