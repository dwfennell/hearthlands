// A tiny test harness for the Mac.
#ifndef CHECK_H
#define CHECK_H

#include <stdio.h>

static int check_failed, check_total, check_failures;

#define CHECK(cond) do { if (!(cond)) { \
    if (check_failed < 5) printf("  %s:%d: %s\n", __FILE__, __LINE__, #cond); check_failed++; } } while (0)
#define CHECK_MSG(cond, ...) do { if (!(cond)) { \
    if (check_failed < 5) { printf("  %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } \
    check_failed++; } } while (0)
#define RUN(t) do { check_failed = 0; t(); check_total++; check_failures += check_failed > 0; \
    printf("%s %s\n", check_failed ? "FAIL" : "ok  ", #t); } while (0)
#define FINISH() (printf("%d passed, %d failed\n", check_total - check_failures, check_failures), check_failures != 0)

#endif
