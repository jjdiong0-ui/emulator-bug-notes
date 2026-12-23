#include <unicorn/unicorn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const struct { const char *seq; uint8_t code[8]; size_t len; } cases[] = {
    {"90 (nop)           ", {0x90}, 1},
    {"65 2e 00 00 (GS,CS)", {0x65, 0x2e, 0x00, 0x00}, 4},
    {"2e 65 00 00 (CS,GS)", {0x2e, 0x65, 0x00, 0x00}, 4},
    {"65 00 00    (GS)   ", {0x65, 0x00, 0x00}, 3},
    {"2e 00 00    (CS)   ", {0x2e, 0x00, 0x00}, 3},
};
int main(void) {
    uc_err got[5];
    char *buf = calloc(1, 0x1000);
    for (unsigned i = 0; i < 5; i++) {
        uc_engine *uc;
        if (uc_open(UC_ARCH_X86, UC_MODE_64, &uc)) return 1;
        uc_mem_map_ptr(uc, 0x100000, 0x1000, UC_PROT_ALL, buf);
        uc_mem_map_ptr(uc, 0x2000, 0x1000, UC_PROT_READ | UC_PROT_WRITE, buf);
        memcpy(buf, cases[i].code, cases[i].len);
        uint64_t rax = 0x17D4, gs = 0x17D4, rip = 0;
        uc_reg_write(uc, UC_X86_REG_RAX, &rax);
        uc_reg_write(uc, UC_X86_REG_GS_BASE, &gs);
        uc_err err = uc_emu_start(uc, 0x100000, 0x100000 + cases[i].len, 0, 0);
        uc_reg_read(uc, UC_X86_REG_RIP, &rip); uc_reg_read(uc, UC_X86_REG_RAX, &rax);
        printf("%s -> %d (%s) RIP=0x%llX RAX=0x%llX\n", cases[i].seq, err, uc_strerror(err),
               (unsigned long long)rip, (unsigned long long)rax);
        got[i] = err;
        uc_close(uc);
    }
    free(buf);
    /* prefix order must not matter: exit 1 while the two results differ */
    return got[1] != got[2];
}
