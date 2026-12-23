#include <unicorn/unicorn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char codebuf[0x1000];
static uc_err attempt(int set_model, int use_stdu) {
    uc_engine *uc;
    if (uc_open(UC_ARCH_PPC, UC_MODE_64 | UC_MODE_BIG_ENDIAN, &uc)) return UC_ERR_HANDLE;
    if (set_model) uc_ctl(uc, UC_CTL_CPU_MODEL, UC_CPU_PPC64_970_V2_2);
    uc_mem_map_ptr(uc, 0x1000, 0x1000, UC_PROT_ALL, codebuf);
    
    memset(codebuf, 0, 16);
    /* stdu r1,-32(r1): DS-form, opcode 62, XO=1 (XO=0 would be std).
       stwu r1,-32(r1): D-form, opcode 37. */
    uint8_t stdu_[4] = {0xF8,0x21,0xFF,0xE1}, stwu_[4] = {0x94,0x21,0xFF,0xE0};
    uint8_t *ins = use_stdu ? stdu_ : stwu_;
    memcpy(codebuf, ins, 4);
    uc_err err = uc_emu_start(uc, 0x1000, 0x1004, 0, 0);
    printf("%s %s -> %d (%s)\n", set_model ? "set(970)" : "default ", use_stdu ? "stdu(64-bit)" : "stwu(32-bit)", err, uc_strerror(err));
    uc_close(uc);
    return err;
}
int main(void) {
    attempt(0,0); attempt(0,1); attempt(1,0);
    /* a real 970 decodes stdu and then faults on the unmapped store */
    return attempt(1,1) != UC_ERR_WRITE_UNMAPPED;
}
