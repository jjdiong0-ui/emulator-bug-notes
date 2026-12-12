/* Unicorn 2.1.4 / m68k: UC_M68K_REG_SR returns stale flags.
 * Sequence: movq #-19; movq #5; movq #-1 + addi.l #1; movq #0 + subi.l #1
 * Expected SR per M68000 reference: 0x0008, 0x0000, 0x0015, 0x0019
 */
#include <unicorn/unicorn.h>
#include <stdio.h>

static const struct { const char *name; uint8_t code[16]; size_t len; uint32_t want; } cases[] = {
    {"movq #-19          ", {0x70, 0xED},                                   2, 0x0008},
    {"movq #5            ", {0x70, 0x05},                                   2, 0x0000},
    {"movq #-1, addi.l #1", {0x70, 0xFF, 0x06, 0xC1, 0x00, 0x00, 0x00, 0x01}, 8, 0x0015},
    {"movq #0, subi.l #1 ", {0x70, 0x00, 0x04, 0xC1, 0x00, 0x00, 0x00, 0x01}, 8, 0x0019},
};

int main(void) {
    for (unsigned i = 0; i < 4; i++) {
        uc_engine *uc;
        if (uc_open(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN, &uc)) return 1;
        uc_mem_map(uc, 0x1000, 0x1000, 0);
        uc_mem_write(uc, 0x1000, cases[i].code, cases[i].len);
        uint32_t sr = 0;
        uc_emu_start(uc, 0x1000, 0x1000 + cases[i].len, 0, 0);
        uc_reg_read(uc, UC_M68K_REG_SR, &sr);
        printf("%s SR=0x%04X (expected 0x%04X) %s\n", cases[i].name, sr, cases[i].want,
               sr == cases[i].want ? "OK" : "WRONG");
        uc_close(uc);
    }
    return 0;
}
