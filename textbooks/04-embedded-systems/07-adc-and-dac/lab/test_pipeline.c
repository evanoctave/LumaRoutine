/* Acceptance tests for the lab. You should not need to edit this file. */
#include "pipeline.h"
#include "sim_sensor.h"

#include <stdio.h>
#include <stdlib.h>

static int checks, failures;

static void expect(const char *what, long got, long want, long tol)
{
    checks++;
    if (labs(got - want) > tol) {
        failures++;
        if (failures <= 25) {
            printf("FAIL %-32s got %ld, want %ld (+/- %ld)\n", what, got, want,
                   tol);
        }
    }
}

static void test_block(void)
{
    uint16_t s[PL_BLOCK];
    for (unsigned i = 0; i < PL_BLOCK; i++) {
        s[i] = 1000;
    }
    expect("block: constant", pl_block_code14(s), 4000, 0);
    s[5] = 4095;
    expect("block: one high spike", pl_block_code14(s), 4000, 0);
    s[5] = 0;
    expect("block: one low spike", pl_block_code14(s), 4000, 0);
    for (unsigned i = 0; i < PL_BLOCK; i++) {
        s[i] = (uint16_t)(1000 + (i & 1));
    }
    expect("block: half-LSB resolution", pl_block_code14(s), 4002, 0);
    for (unsigned i = 0; i < PL_BLOCK; i++) {
        s[i] = 4095;
    }
    expect("block: full scale", pl_block_code14(s), 16380, 0);
}

static void test_units(void)
{
    expect("vdda: nominal", pl_vdda_mv(1502, 1502), 3300, 0);
    expect("vdda: low supply", pl_vdda_mv(1502, 1652), 3000, 0);
    expect("vdda: rounds", pl_vdda_mv(1502, 1400), 3540, 0);
    expect("vdda: raw 0", pl_vdda_mv(1502, 0), 0, 0);
    expect("uv: mid-scale", pl_sense_uv(8192, 3300), 0, 0);
    expect("uv: top", pl_sense_uv(16380, 3600), 1799121, 0);
    expect("uv: bottom", pl_sense_uv(0, 3600), -1800000, 0);
    expect("uv: one step up", pl_sense_uv(8193, 3300), 201, 0);
    expect("uv: one step down", pl_sense_uv(8191, 3300), -201, 0);

    pl_cal c = {12000, 0, 1032000, 4000};
    expect("cal: low point", pl_current_ma(&c, 12000), 0, 0);
    expect("cal: high point", pl_current_ma(&c, 1032000), 4000, 0);
    expect("cal: extrapolate down", pl_current_ma(&c, -1008000), -4000, 0);
    expect("cal: rounding", pl_current_ma(&c, 12128), 1, 0);
    expect("cal: negative rounding", pl_current_ma(&c, 11872), -1, 0);
}

/* Measure one known current the way a production fixture would. */
static int32_t measure_uv(sim_sensor *sim, double amps)
{
    int64_t sum = 0;
    sim->current_a = amps;
    for (int i = 0; i < 64; i++) {
        uint16_t block[PL_BLOCK];
        sim_block(sim, block, PL_BLOCK);
        uint32_t mv = pl_vdda_mv(sim_vrefint_cal(), sim_vrefint(sim));
        sum += pl_sense_uv(pl_block_code14(block), mv);
    }
    return (int32_t)(sum / 64);
}

static int32_t run(pl_state *p, sim_sensor *sim, double amps, int blocks)
{
    int32_t y = 0;
    sim->current_a = amps;
    for (int i = 0; i < blocks; i++) {
        uint16_t block[PL_BLOCK];
        sim_block(sim, block, PL_BLOCK);
        y = pl_process(p, block, sim_vrefint(sim));
    }
    return y;
}

static void test_system(void)
{
    sim_sensor sim;
    sim_init(&sim, 42);
    pl_cal cal = {0, 0, 0, 4000};
    cal.uv1 = measure_uv(&sim, 0.0);
    cal.uv2 = measure_uv(&sim, 4.0);
    if (cal.uv1 == cal.uv2) {
        expect("system: calibration points differ", 0, 1, 0);
        return;
    }
    sim.spike_every = 37;

    const double vdda[] = {3.05, 3.30, 3.55};
    const int amps_ma[] = {-4000, -1000, 0, 500, 3000, 5000};
    for (int v = 0; v < 3; v++) {
        for (int a = 0; a < 6; a++) {
            pl_state p;
            pl_init(&p, sim_vrefint_cal(), cal);
            sim.vdda = vdda[v];
            expect("system: accuracy", run(&p, &sim, amps_ma[a] / 1000.0, 60),
                   amps_ma[a], 20);
        }
    }

    sim.vdda = 3.3;
    pl_state p;
    pl_init(&p, sim_vrefint_cal(), cal);
    expect("filter: primed by first block", run(&p, &sim, 4.0, 1), 4000, 40);
    expect("filter: first step is 1/8", run(&p, &sim, 0.0, 1), 3500, 40);
    expect("filter: second step", run(&p, &sim, 0.0, 1), 3062, 40);

    uint16_t block[PL_BLOCK];
    sim_block(&sim, block, PL_BLOCK);
    pl_state before = p;
    expect("invalid reference: holds value", pl_process(&p, block, 0),
           before.acc / 8, 1);
    expect("invalid reference: state kept", p.acc, before.acc, 0);

    expect("alarm: off at 5 A", (run(&p, &sim, 5.0, 60), p.alarm), 0, 0);
    expect("alarm: on at 6.3 A", (run(&p, &sim, 6.3, 60), p.alarm), 1, 0);
    expect("alarm: held at 5.75 A", (run(&p, &sim, 5.75, 60), p.alarm), 1, 0);
    expect("alarm: cleared at 5.2 A", (run(&p, &sim, 5.2, 60), p.alarm), 0, 0);
    expect("alarm: stays off at 5.75 A", (run(&p, &sim, 5.75, 60), p.alarm), 0,
           0);
}

int main(void)
{
    test_block();
    test_units();
    test_system();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
