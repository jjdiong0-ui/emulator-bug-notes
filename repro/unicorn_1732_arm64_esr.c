/* #1732: after svc #0 on aarch64, ESR_EL1 should hold the SVC syndrome
   0x56000000. Unicorn reads 0. aarch32 is the control: its syndrome (EC 0x11)
   is readable. Exit 1 while the bug is present. */
#include <stdint.h>
#include <stdio.h>
#include <unicorn/unicorn.h>

static int hits;
static uint64_t esr64;
static uint32_t esr32;
static void on64(uc_engine *uc, uint32_t no, void *u) { hits++; uc_reg_read(uc, UC_ARM64_REG_ESR_EL1, &esr64); }
static void on32(uc_engine *uc, uint32_t no, void *u) { hits++; uc_reg_read(uc, UC_ARM_REG_ESR, &esr32); }

static uc_err run(uc_arch arch, const char *svc, void *cb) {
    uc_engine *uc;
    uc_hook h;
    if (uc_open(arch, UC_MODE_ARM, &uc)) return UC_ERR_HANDLE;
    uc_mem_map(uc, 0x1000, 0x1000, UC_PROT_ALL);
    uc_mem_write(uc, 0x1000, svc, 4);
    uc_hook_add(uc, &h, UC_HOOK_INTR, cb, NULL, 1, 0);
    uc_err err = uc_emu_start(uc, 0x1000, 0x1004, 0, 0);
    uc_close(uc);
    return err;
}

int main(void) {
    uc_err a = run(UC_ARCH_ARM64, "\x01\x00\x00\xd4", on64);
    uc_err b = run(UC_ARCH_ARM, "\x00\x00\x00\xef", on32);
    if (a || b || hits != 2) { puts("test did not run"); return 2; }
    printf("aarch64 svc #0: ESR_EL1 = 0x%08llX (expected 0x56000000)\n", (unsigned long long)esr64);
    printf("aarch32 svc #0: ESR     = 0x%08X (control, 0x46000000)\n", esr32);
    return esr64 != 0x56000000;
}
