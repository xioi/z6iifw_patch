/* SPDX-License-Identifier: MIT */
#include "z62.h"

#define FW_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))
#define PAGE_BYTES 0x1000u
#define PAGE_COUNT 4u
#define SOURCE_BASE 0x40000000u
#define PEER_BASE 0xc0000000u
#define NOR_BASE 0x10000000u
#define BOOT_BASE 0x04000000u

struct translation {
    z62_u32 low, high;
};

struct page_report {
    z62_u32 address, copied_from;
    struct translation source, peer, nor, boot;
};

struct boot_report {
    z62_u32 magic, version, cpsr, sctlr, status, page_bytes, page_count, payload_offset;
    struct page_report pages[PAGE_COUNT];
    unsigned char payload[PAGE_COUNT][PAGE_BYTES];
};

static struct translation translate(z62_u32 address)
{
    struct translation par;
    __asm__ volatile("mcr p15, 0, %2, c7, c8, 0\n isb\n mrrc p15, 0, %0, %1, c7"
                     : "=r"(par.low), "=r"(par.high) : "r"(address) : "memory");
    return par;
}

static z62_u32 physical_page(struct translation par, z62_u32 address)
{
    if ((par.low & ((1u << 11) | 2u)) == 2u)
        return (par.low & 0xff000000u) | (address & 0x00fff000u);
    return par.low & 0xfffff000u;
}

static int same_page(struct translation first, z62_u32 first_address,
                     struct translation second, z62_u32 second_address)
{
    if ((first.low | second.low) & 1u)
        return 0;
    if ((first.low ^ second.low) & ((1u << 11) | (1u << 9)))
        return 0;
    if ((first.low & (1u << 11)) && ((first.high ^ second.high) & 0xffu))
        return 0;
    return physical_page(first, first_address) == physical_page(second, second_address);
}

static void collect(struct boot_report *report)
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
    for (z62_u32 i = 0; i < PAGE_COUNT; ++i) {
        z62_u32 offset = i * PAGE_BYTES;
        struct page_report *page = &report->pages[i];
        page->address = SOURCE_BASE + offset;
        page->source = translate(page->address);
        page->peer = translate(PEER_BASE + offset);
        page->nor = translate(NOR_BASE + offset);
        page->boot = translate(BOOT_BASE + offset);
    }
    __asm__ volatile("mcrr p15, 0, %0, %1, c7\n isb\n msr cpsr_c, %2"
                     :: "r"(saved.low), "r"(saved.high), "r"(report->cpsr) : "memory", "cc");

    for (z62_u32 i = 0; i < PAGE_COUNT; ++i) {
        struct page_report *page = &report->pages[i];
        z62_u32 offset = i * PAGE_BYTES;
        if (same_page(page->source, page->address, page->nor, NOR_BASE + offset))
            page->copied_from = NOR_BASE + offset;
        else if (same_page(page->source, page->address, page->boot, BOOT_BASE + offset))
            page->copied_from = BOOT_BASE + offset;
        if (!page->copied_from)
            continue;
        const volatile unsigned char *source = (const volatile unsigned char *)page->copied_from;
        for (z62_u32 byte = 0; byte < PAGE_BYTES; ++byte)
            report->payload[i][byte] = source[byte];
    }
}

z62_u32 z62_main(const struct z62_api *api)
{
    if (!api || api->abi != Z62_ABI || api->size < sizeof(*api) || api->target != Z62_TARGET)
        return 1;

    _Alignas(64) static struct boot_report report;
    unsigned char *bytes = (unsigned char *)&report;
    for (z62_u32 i = 0; i < sizeof(report); ++i)
        bytes[i] = 0;
    report.magic = 0x30303442u;
    report.version = 1;
    report.page_bytes = PAGE_BYTES;
    report.page_count = PAGE_COUNT;
    report.payload_offset = __builtin_offsetof(struct boot_report, payload);
    collect(&report);

    int file = FW_CALL(0x105c1897, int, const char *, z62_u32)("B:\\BOOT400.BIN", 0);
    if (file < 0)
        file = FW_CALL(0x105c1897, int, const char *, z62_u32)("A:\\BOOT400.BIN", 0);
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
