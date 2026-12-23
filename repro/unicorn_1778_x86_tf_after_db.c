/* #1778: the CPU clears EFLAGS.TF when it delivers a single-step #DB.
   Unicorn leaves it set. Exit 1 while the bug is present. */
#include <stdint.h>
#include <stdio.h>
#include <unicorn/unicorn.h>

int main(void) {
    uc_engine *uc;
    if (uc_open(UC_ARCH_X86, UC_MODE_64, &uc)) return 2;
    uc_mem_map(uc, 0x1000, 0x1000, UC_PROT_ALL);
    uc_mem_write(uc, 0x1000, "\x90", 1); /* nop */
    uint64_t fl = 0x102; /* TF + the always-one bit */
    uc_reg_write(uc, UC_X86_REG_RFLAGS, &fl);
    uc_err err = uc_emu_start(uc, 0x1000, 0, 0, 0);
    uc_reg_read(uc, UC_X86_REG_RFLAGS, &fl);
    uc_close(uc);
    printf("emu_start -> %d (%s)\n", err, uc_strerror(err));
    if (err != UC_ERR_EXCEPTION) { puts("no #DB, test did not run"); return 2; }
    printf("RFLAGS = 0x%04llX, TF %s\n", (unsigned long long)fl, fl & 0x100 ? "still set (bug)" : "cleared");
    return !!(fl & 0x100);
}
