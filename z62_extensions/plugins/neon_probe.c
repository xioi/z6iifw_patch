/* SPDX-License-Identifier: MIT */
#include "z62.h"

#define FW_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))
#define EXPECTED 0x00060006u

enum neon_status {
    NEON_PASSED,
    NEON_UNPRIVILEGED,
    NEON_CP_ACCESS_DISABLED,
    NEON_ASEDIS_SET,
    NEON_FPEXC_DISABLED,
    NEON_BAD_RESULT,
    NEON_ABOUT_TO_EXECUTE,
};

struct neon_report {
    z62_u32 magic, version, status;
    z62_u32 cpsr, midr, cpacr, fpexc;
    z62_u32 result[4];
    z62_u32 expected;
    z62_u32 cpacr_enabled, fpexc_enabled, cpacr_restored, reserved;
};

static z62_u32 write_report(const char *path, struct neon_report *report)
{
    int file=FW_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
    if(file<0) return (z62_u32)file;
    z62_u32 actual=0;
    struct { z62_u32 kind; void *buffer; z62_u32 capacity; } request={1,report,sizeof(*report)};
    FW_CALL(0x1034bdad,void,void *,z62_u32)(report,sizeof(*report));
    z62_u32 result=FW_CALL(0x105c17e5,z62_u32,int,void *,z62_u32,z62_u32 *)(file,&request,sizeof(*report),&actual);
    z62_u32 closed=FW_CALL(0x105c1749,z62_u32,int)(file);
    if(result) return result;
    if(closed) return closed;
    return actual!=sizeof(*report);
}

static enum neon_status check_access(struct neon_report *report)
{
    __asm__ volatile("mrs %0, cpsr" : "=r"(report->cpsr));
    if((report->cpsr&0x1fu)==0x10u) return NEON_UNPRIVILEGED;
    __asm__ volatile("mrc p15, 0, %0, c0, c0, 0" : "=r"(report->midr));
    __asm__ volatile("mrc p15, 0, %0, c1, c0, 2" : "=r"(report->cpacr));
    return NEON_ABOUT_TO_EXECUTE;
}

static void run_neon(struct neon_report *report)
{
    z62_u32 saved_cpsr, saved_cpacr;
    __asm__ volatile("mrs %0, cpsr\n cpsid if\n mrc p15, 0, %1, c1, c0, 2"
                     : "=r"(saved_cpsr), "=r"(saved_cpacr) :: "memory", "cc");
    report->cpacr=saved_cpacr;
    z62_u32 enabled=(saved_cpacr&~(1u<<31))|(0xfu<<20);
    __asm__ volatile("mcr p15, 0, %1, c1, c0, 2\n isb\n mrc p15, 0, %0, c1, c0, 2"
                     : "=r"(report->cpacr_enabled) : "r"(enabled) : "memory");

    if(report->cpacr_enabled&(1u<<31)) {
        report->status=NEON_ASEDIS_SET;
    } else if((report->cpacr_enabled&(0xfu<<20))!=(0xfu<<20)) {
        report->status=NEON_CP_ACCESS_DISABLED;
    } else {
        __asm__ volatile(".fpu neon\n vmrs %0, fpexc" : "=r"(report->fpexc));
        enabled=report->fpexc|(1u<<30);
        __asm__ volatile(".fpu neon\n vmsr fpexc, %1\n isb\n vmrs %0, fpexc"
                         : "=r"(report->fpexc_enabled) : "r"(enabled) : "memory");
        report->status=NEON_FPEXC_DISABLED;
        if(report->fpexc_enabled&(1u<<30)) {
            _Alignas(16) z62_u32 saved_q0[4];
            __asm__ volatile(".fpu neon\n"
                             "vst1.32 {d0-d1}, [%0]\n"
                             "vmov.i16 q0, #3\n"
                             "vadd.i16 q0, q0, q0\n"
                             "vst1.32 {d0-d1}, [%1]\n"
                             "vld1.32 {d0-d1}, [%0]"
                             :: "r"(saved_q0), "r"(report->result) : "memory", "d0", "d1");
            report->status=NEON_PASSED;
            for(z62_u32 i=0;i<4;++i)
                if(report->result[i]!=EXPECTED) report->status=NEON_BAD_RESULT;
        }
        __asm__ volatile(".fpu neon\n vmsr fpexc, %0\n isb" :: "r"(report->fpexc) : "memory");
    }

    __asm__ volatile("mcr p15, 0, %1, c1, c0, 2\n isb\n mrc p15, 0, %0, c1, c0, 2\n"
                     "msr cpsr_c, %2"
                     : "=&r"(report->cpacr_restored) : "r"(saved_cpacr), "r"(saved_cpsr)
                     : "memory", "cc");
}

z62_u32 z62_main(const struct z62_api *api)
{
    if(!api || api->abi!=Z62_ABI || api->size<sizeof(*api) || api->target!=Z62_TARGET) return 1;
    _Alignas(64) struct neon_report report;
    for(z62_u32 i=0;i<sizeof(report);++i) ((volatile unsigned char *)&report)[i]=0;
    report.magic=0x4e4f454eu;
    report.version=2;
    report.expected=EXPECTED;
    report.status=check_access(&report);

    const char *path="B:\\NEONTEST.BIN";
    z62_u32 result=write_report(path,&report);
    if(result) {
        path="A:\\NEONTEST.BIN";
        result=write_report(path,&report);
    }
    if(result || report.status!=NEON_ABOUT_TO_EXECUTE) return result;
    run_neon(&report);
    return write_report(path,&report);
}
