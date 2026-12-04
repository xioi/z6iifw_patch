/* SPDX-License-Identifier: MIT */
#include "z62.h"

#define FW_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))
#define REGISTER_COUNT 4u
#define UNMAPPED 1u
#define READ_OK 2u
#define WRONG_PHYSICAL_PAGE 3u

struct register_sample {
    z62_u32 address, par_low, par_high, status, value;
};

struct lli_report {
    z62_u32 magic, version, cpsr, sctlr, status, count;
    struct register_sample samples[REGISTER_COUNT];
};

static void sample_registers(struct lli_report *report)
{
    static const z62_u32 addresses[REGISTER_COUNT] = {
        0x04280000u, 0x2013c908u, 0x2013c90cu, 0x2013d020u,
    };
    for (z62_u32 i = 0; i < REGISTER_COUNT; ++i)
        report->samples[i].address = addresses[i];

    __asm__ volatile("mrs %0, cpsr" : "=r"(report->cpsr));
    z62_u32 mode = report->cpsr & 0x1fu;
    if (mode != 0x13u && mode != 0x1fu) {
        report->status = 1;
        return;
    }
    __asm__ volatile("mrc p15, 0, %0, c1, c0, 0" : "=r"(report->sctlr));
    if (!(report->sctlr & 1u)) {
        report->status = 2;
        return;
    }

    z62_u32 saved_low, saved_high;
    __asm__ volatile("cpsid if\n mrrc p15, 0, %0, %1, c7"
                     : "=r"(saved_low), "=r"(saved_high) :: "memory", "cc");
    for (z62_u32 i = 0; i < REGISTER_COUNT; ++i) {
        struct register_sample *sample = &report->samples[i];
        __asm__ volatile("mcr p15, 0, %2, c7, c8, 0\n isb\n mrrc p15, 0, %0, %1, c7"
                         : "=r"(sample->par_low), "=r"(sample->par_high)
                         : "r"(sample->address) : "memory");
    }
    __asm__ volatile("mcrr p15, 0, %0, %1, c7\n isb\n msr cpsr_c, %2"
                     :: "r"(saved_low), "r"(saved_high), "r"(report->cpsr) : "memory", "cc");

    for (z62_u32 i = 0; i < REGISTER_COUNT; ++i) {
        struct register_sample *sample = &report->samples[i];
        z62_u32 par = sample->par_low;
        if (par & 1u) {
            sample->status = UNMAPPED;
            continue;
        }
        z62_u32 mask = (par & 0x802u) == 2u ? 0xff000000u : 0xfffff000u;
        if (((par ^ sample->address) & mask) || ((par & 0x800u) && (sample->par_high & 0xffu))) {
            sample->status = WRONG_PHYSICAL_PAGE;
            continue;
        }
        sample->value = *(const volatile z62_u32 *)sample->address;
        sample->status = READ_OK;
    }
}

z62_u32 z62_main(const struct z62_api *api)
{
    if (!api || api->abi != Z62_ABI || api->size < sizeof(*api) || api->target != Z62_TARGET)
        return 1;

    _Alignas(64) struct lli_report report;
    unsigned char *bytes = (unsigned char *)&report;
    for (z62_u32 i = 0; i < sizeof(report); ++i)
        bytes[i] = 0;
    report.magic = 0x31494c4cu;
    report.version = 1;
    report.count = REGISTER_COUNT;
    sample_registers(&report);

    int file = FW_CALL(0x105c1897, int, const char *, z62_u32)("B:\\LLISTAT.BIN", 0);
    if (file < 0)
        file = FW_CALL(0x105c1897, int, const char *, z62_u32)("A:\\LLISTAT.BIN", 0);
    if (file < 0)
        return (z62_u32)file;

    z62_u32 actual = 0;
    struct { z62_u32 kind; void *buffer; z62_u32 capacity; } request = {1, &report, sizeof(report)};
    FW_CALL(0x1034bdad, void, void *, z62_u32)(&report, sizeof(report));
    z62_u32 result = FW_CALL(0x105c17e5, z62_u32, int, void *, z62_u32, z62_u32 *)(
        file, &request, sizeof(report), &actual);
    z62_u32 closed = FW_CALL(0x105c1749, z62_u32, int)(file);
    if (result)
        return result;
    if (closed)
        return closed;
    return actual != sizeof(report);
}
