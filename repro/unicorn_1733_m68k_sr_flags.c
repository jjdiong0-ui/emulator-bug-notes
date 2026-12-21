/* Unicorn 2.1.4 / m68k: condition codes read back through UC_M68K_REG_SR.
 *
 * Sequences (all on d0, CPU model forced to a plain 68000):
 *   moveq #-19              -> CCR 0x08 (N)
 *   moveq #5                -> CCR 0x00
 *   moveq #-1 ; addi.l #1,d0 -> CCR 0x15 (X Z C: result 0, carry out)
 *   moveq #0  ; subi.l #1,d0 -> CCR 0x19 (X N C: result -1, borrow)
 *
 * Only the CCR byte (SR & 0x1F) is compared: the system byte (S, IPL) is
 * reset state, not something these instructions set.
 * Every run's uc_emu_start error, PC and D0 are printed, so a run that never
 * executed cannot pass for a flag result.
 *
 * Build: cc repro/unicorn_1733_m68k_sr_flags.c -lunicorn
 */
#include <unicorn/unicorn.h>
#include <stdio.h>

static const struct {
    const char *name;
    uint8_t code[16];
    size_t len;
    uint32_t want_d0;
    uint32_t want_ccr;
} cases[] = {
    {"moveq #-19              ", {0x70, 0xED},                                     2, 0xFFFFFFED, 0x08},
    {"moveq #5                ", {0x70, 0x05},                                     2, 0x00000005, 0x00},
    {"moveq #-1; addi.l #1,d0 ", {0x70, 0xFF, 0x06, 0x80, 0x00, 0x00, 0x00, 0x01}, 8, 0x00000000, 0x15},
    {"moveq #0;  subi.l #1,d0 ", {0x70, 0x00, 0x04, 0x80, 0x00, 0x00, 0x00, 0x01}, 8, 0xFFFFFFFF, 0x19},
};

#define BASE 0x1000

int main(void) {
    int bad = 0;
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        uc_engine *uc;
        uc_err err = uc_open(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN, &uc);
        if (err) { printf("uc_open: %s\n", uc_strerror(err)); return 2; }
        if ((err = uc_ctl_set_cpu_model(uc, UC_CPU_M68K_M68000)) ||
            (err = uc_mem_map(uc, BASE, 0x1000, UC_PROT_ALL)) ||
            (err = uc_mem_write(uc, BASE, cases[i].code, cases[i].len))) {
            printf("setup: %s\n", uc_strerror(err)); return 2;
        }
        uint32_t d0 = 0x12345678;            /* sentinel: must be overwritten */
        uc_reg_write(uc, UC_M68K_REG_D0, &d0);

        err = uc_emu_start(uc, BASE, BASE + cases[i].len, 0, 0);

        uint32_t sr = 0, pc = 0;
        uc_reg_read(uc, UC_M68K_REG_SR, &sr);
        uc_reg_read(uc, UC_M68K_REG_PC, &pc);
        uc_reg_read(uc, UC_M68K_REG_D0, &d0);

        int ran = err == UC_ERR_OK && pc == BASE + cases[i].len && d0 == cases[i].want_d0;
        uint32_t ccr = sr & 0x1F;
        const char *verdict = !ran ? "DID NOT RUN" : ccr == cases[i].want_ccr ? "OK" : "WRONG";
        if (!ran || ccr != cases[i].want_ccr) bad = 1;
        printf("%s err=%d PC=0x%04X D0=0x%08X SR=0x%04X CCR=0x%02X (expected 0x%02X) %s\n",
               cases[i].name, err, pc, d0, sr, ccr, cases[i].want_ccr, verdict);
        uc_close(uc);
    }
    return bad;
}
