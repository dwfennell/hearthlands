// Mac-side tests for the timing display. Run with: make -C look-test test
#include <math.h>
#include <stdio.h>
#include "../src/timing.h"

static int failures, current_failed;
#define CHECK(cond) do { if (!(cond)) { \
    printf("  %s:%d: %s\n", __FILE__, __LINE__, #cond); current_failed = 1; } } while (0)

static void add(Timing *t, float ms, int n) { while (n--) timing_add(t, ms); }

static void reads_average_and_worst(void)
{
    Timing t; float fps, worst;
    timing_reset(&t);
    add(&t, 20, TIMING_SKIP + 9);
    timing_add(&t, 40);
    timing_read(&t, &fps, &worst);
    CHECK(fabsf(fps - 10 * 1000 / 220.0f) < 0.01f);
    CHECK(worst == 40);
}

static void ignores_the_previous_view(void)
{
    Timing t; float fps, worst;
    timing_reset(&t);
    add(&t, 90, 3);     // the old view's frames still finishing
    add(&t, 16, 10);
    timing_read(&t, &fps, &worst);
    CHECK(worst == 16);
}

static void ignores_frames_slowed_by_logging(void)
{
    Timing t; float fps, worst;
    timing_reset(&t);
    int logs = 0;
    for (int i = 0; i < 400; i++) {
        bool logged = timing_log_due(&t);
        logs += logged;
        timing_add(&t, logged ? 100 : 16);
    }
    timing_read(&t, &fps, &worst);
    CHECK(logs >= 5 && logs <= 7);
    CHECK(worst == 16);
}

static void empty_reads_as_zero(void)
{
    Timing t; float fps, worst;
    timing_reset(&t);
    timing_read(&t, &fps, &worst);
    CHECK(fps == 0 && worst == 0);
}

#define RUN(t) do { current_failed = 0; t(); \
    printf("%s %s\n", current_failed ? "FAIL" : "ok  ", #t); failures += current_failed; total++; } while (0)

int main(void)
{
    int total = 0;
    RUN(reads_average_and_worst); RUN(ignores_the_previous_view);
    RUN(ignores_frames_slowed_by_logging); RUN(empty_reads_as_zero);
    printf("%d passed, %d failed\n", total - failures, failures);
    return failures != 0;
}
