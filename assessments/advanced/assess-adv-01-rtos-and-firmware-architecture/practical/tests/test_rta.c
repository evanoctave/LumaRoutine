/* Acceptance tests. Every expected number can be re-derived by hand from the recurrence. */
#include <stdio.h>
#include <string.h>
#include "rta.h"

static int failures;

#define CHECK(cond) do { if (!(cond)) { failures++; \
    printf("FAIL %s:%d  %s\n", __func__, __LINE__, #cond); } } while (0)

static void basic_three_tasks(void)
{
    const rta_task t[] = { {7, 7, 3, 0, 3}, {12, 12, 3, 0, 2}, {20, 20, 5, 0, 1} };
    rta_result r[3] = {{0}};
    CHECK(rta_analyze(t, 3, NULL, 0, r));
    CHECK(r[0].response == 3 && r[1].response == 6);
    CHECK(r[2].response == 20 && r[2].schedulable); /* exactly on the deadline still passes */
}

static void array_order_is_not_priority_order(void)
{
    const rta_task t[] = { {20, 20, 5, 0, 10}, {7, 7, 3, 0, 200}, {12, 12, 3, 0, 90} };
    rta_result r[3] = {{0}};
    CHECK(rta_analyze(t, 3, NULL, 0, r));
    CHECK(r[0].response == 20 && r[1].response == 3 && r[2].response == 6);
}

static void ceiling_blocking(void)
{
    const rta_task t[] = { {10, 10, 2, 0, 3}, {20, 20, 4, 0, 2}, {50, 50, 10, 0, 1} };
    const rta_cs cs[] = { {0, 0, 1}, {2, 0, 3}, {1, 1, 2}, {2, 1, 5} };
    rta_result r[3] = {{0}};
    CHECK(rta_analyze(t, 3, cs, 4, r));
    CHECK(r[0].blocking == 3 && r[0].response == 5);
    CHECK(r[1].blocking == 5 && r[1].response == 13);
    CHECK(r[2].blocking == 0 && r[2].response == 18);
}

static void middle_task_blocked_without_using_the_resource(void)
{
    const rta_task t[] = { {100, 100, 5, 0, 3}, {100, 100, 5, 0, 2}, {100, 100, 20, 0, 1} };
    const rta_cs cs[] = { {0, 7, 1}, {2, 7, 9} };
    rta_result r[3] = {{0}};
    CHECK(rta_analyze(t, 3, cs, 2, r));
    CHECK(r[1].blocking == 9 && r[1].response == 19);
}

static void release_jitter(void)
{
    const rta_task t[] = { {10, 10, 3, 4, 2}, {30, 30, 8, 0, 1} };
    rta_result r[2] = {{0}};
    CHECK(rta_analyze(t, 2, NULL, 0, r));
    CHECK(r[0].response == 7);
    CHECK(r[1].response == 14);
}

static void own_jitter_can_miss_the_deadline(void)
{
    const rta_task t[] = { {10, 6, 3, 4, 1} };
    rta_result r[1] = {{0}};
    CHECK(rta_analyze(t, 1, NULL, 0, r));
    CHECK(!r[0].schedulable && r[0].response == RTA_UNSCHEDULABLE);
}

static void overload_terminates(void)
{
    const rta_task t[] = { {5, 5, 5, 0, 2}, {1000, 1000, 1, 0, 1} };
    rta_result r[2] = {{0}};
    CHECK(rta_analyze(t, 2, NULL, 0, r));
    CHECK(r[0].response == 5 && r[0].schedulable);
    CHECK(!r[1].schedulable && r[1].response == RTA_UNSCHEDULABLE);
}

static void large_values_do_not_wrap(void)
{
    const rta_task t[] = { {4000000000u, 4000000000u, 3000000000u, 0, 2},
                           {4000000000u, 4000000000u, 2000000000u, 0, 1} };
    rta_result r[2] = {{0}};
    CHECK(rta_analyze(t, 2, NULL, 0, r));
    CHECK(r[0].response == 3000000000u);
    CHECK(!r[1].schedulable);
}

static void rejects_bad_input_without_writing(void)
{
    const rta_task good[] = { {10, 10, 2, 0, 2}, {20, 20, 2, 0, 1} };
    const rta_task dup[]  = { {10, 10, 2, 0, 1}, {20, 20, 2, 0, 1} };
    const rta_task late[] = { {10, 11, 2, 0, 1} };
    const rta_task zero[] = { {10, 10, 0, 0, 1} };
    const rta_cs bad_index[] = { {2, 0, 1} };
    const rta_cs too_long[]  = { {0, 0, 3} };
    rta_result r[2], before[2];
    memset(r, 0x5A, sizeof r);
    memcpy(before, r, sizeof r);

    CHECK(!rta_analyze(dup, 2, NULL, 0, r));
    CHECK(!rta_analyze(late, 1, NULL, 0, r));
    CHECK(!rta_analyze(zero, 1, NULL, 0, r));
    CHECK(!rta_analyze(good, 0, NULL, 0, r));
    CHECK(!rta_analyze(good, 2, NULL, 1, r));
    CHECK(!rta_analyze(good, 2, bad_index, 1, r));
    CHECK(!rta_analyze(good, 2, too_long, 1, r));
    CHECK(!rta_analyze(NULL, 2, NULL, 0, r));
    CHECK(memcmp(r, before, sizeof r) == 0);
}

int main(void)
{
    basic_three_tasks();
    array_order_is_not_priority_order();
    ceiling_blocking();
    middle_task_blocked_without_using_the_resource();
    release_jitter();
    own_jitter_can_miss_the_deadline();
    overload_terminates();
    large_values_do_not_wrap();
    rejects_bad_input_without_writing();
    printf("%s (%d failed checks)\n", failures ? "FAIL" : "PASS", failures);
    return failures ? 1 : 0;
}
