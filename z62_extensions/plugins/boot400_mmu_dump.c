/* SPDX-License-Identifier: MIT */
#include "z62.h"

#define FW_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))
#define WINDOW 0x40000000u
#define TABLE_VA 0x10030000u

struct translation {
    z62_u32 low, high;
};

struct mmu_report {
    z62_u32 magic, version, status, cpsr, sctlr, ttbcr, ttbr0, ttbr1, dacr;
    z62_u32 window, descriptor_va, descriptor_pa, descriptor;
    struct translation read, write, table;
};

static void collect(struct mmu_report *report)
{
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

    struct translation saved;
    __asm__ volatile("cpsid if\n mrrc p15, 0, %0, %1, c7"
                     : "=r"(saved.low), "=r"(saved.high) :: "memory", "cc");
    __asm__ volatile("mrc p15, 0, %0, c2, c0, 2" : "=r"(report->ttbcr));
    __asm__ volatile("mcr p15, 0, %2, c7, c8, 0\n isb\n mrrc p15, 0, %0, %1, c7"
                     : "=r"(report->read.low), "=r"(report->read.high) : "r"(WINDOW) : "memory");
    __asm__ volatile("mcr p15, 0, %2, c7, c8, 1\n isb\n mrrc p15, 0, %0, %1, c7"
                     : "=r"(report->write.low), "=r"(report->write.high) : "r"(WINDOW) : "memory");

    report->status = 3;
    if (!(report->ttbcr & 0x80000000u)) {
        __asm__ volatile("mrc p15, 0, %0, c2, c0, 0" : "=r"(report->ttbr0));
        __asm__ volatile("mrc p15, 0, %0, c2, c0, 1" : "=r"(report->ttbr1));
        __asm__ volatile("mrc p15, 0, %0, c3, c0, 0" : "=r"(report->dacr));
        z62_u32 n = report->ttbcr & 7u;
        z62_u32 use_ttbr1 = n && (WINDOW >> (32u - n));
        z62_u32 align = 1u << (use_ttbr1 ? 14u : 14u - n);
        z62_u32 base = (use_ttbr1 ? report->ttbr1 : report->ttbr0) & ~(align - 1u);
        z62_u32 offset = ((WINDOW >> 18) & (align - 1u));
        report->descriptor_va = TABLE_VA + offset;
        report->descriptor_pa = base + offset;
        __asm__ volatile("mcr p15, 0, %2, c7, c8, 0\n isb\n mrrc p15, 0, %0, %1, c7"
                         : "=r"(report->table.low), "=r"(report->table.high)
                         : "r"(report->descriptor_va) : "memory");
        z62_u32 par = report->table.low;
        z62_u32 pa = (par & 2u) ? (par & 0xff000000u) | (report->descriptor_va & 0xffffffu)
                                : (par & 0xfffff000u) | (report->descriptor_va & 0xfffu);
        report->status = 4;
        if (!(par & 0x801u) && !(report->ttbcr & (use_ttbr1 ? 0x20u : 0x10u)) &&
            pa == report->descriptor_pa) {
            report->descriptor = *(const volatile z62_u32 *)report->descriptor_va;
            report->status = 0;
        }
    }

    __asm__ volatile("mcrr p15, 0, %0, %1, c7\n isb\n msr cpsr_c, %2"
                     :: "r"(saved.low), "r"(saved.high), "r"(report->cpsr) : "memory", "cc");
}

z62_u32 z62_main(const struct z62_api *api)
{
    if (!api || api->abi != Z62_ABI || api->size < sizeof(*api) || api->target != Z62_TARGET)
        return 1;

    _Alignas(64) struct mmu_report report;
    unsigned char *bytes = (unsigned char *)&report;
    for (z62_u32 i = 0; i < sizeof(report); ++i)
        bytes[i] = 0;
    report.magic = 0x31554d4du;
    report.version = 1;
    report.window = WINDOW;
    collect(&report);

    int file = FW_CALL(0x105c1897, int, const char *, z62_u32)("B:\\BOOTMMU.BIN", 0);
    if (file < 0)
        file = FW_CALL(0x105c1897, int, const char *, z62_u32)("A:\\BOOTMMU.BIN", 0);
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
