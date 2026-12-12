# unicorn 2.1.4, m68k: reading UC_M68K_REG_SR returns stale flags

Tracked upstream as [unicorn-engine/unicorn#1733](https://github.com/unicorn-engine/unicorn/issues/1733).
Verified on unicorn 2.1.4 Homebrew build, macOS arm64, 2026-12-13. Repro: [`repro/unicorn_1733_m68k_sr_flags.c`](../repro/unicorn_1733_m68k_sr_flags.c).

## Summary

After almost any flag-setting instruction, `uc_reg_read(UC_M68K_REG_SR)` returns
flags computed from stale `cc_z`/`cc_c`/`cc_v`. In my run every test case came back with `SR=0x0004`, i.e. Z set, regardless
of what the instructions should have produced.

## Reproduction

Four m68k sequences, expected SR values from the M68000 reference semantics
movq sets N/Z only, addi.l/subi.l set X/N/Z/C/V:

```c
movq #-19           -> expected SR=0x0008  (N set, negative result)
movq #5             -> expected SR=0x0000  (positive, nonzero)
movq #-1, addi.l #1 -> expected SR=0x0015  (X1 Z1 C1: result 0 with carry out)
movq #0, subi.l #1  -> expected SR=0x0019  (X1 N1 C1: result -1 with borrow)
```

Actual output on 2.1.4:

```text
movq #-19           SR=0x0004 (expected 0x0008) WRONG
movq #5             SR=0x0004 (expected 0x0000) WRONG
movq #-1, addi.l #1 SR=0x0004 (expected 0x0015) WRONG
movq #0, subi.l #1  SR=0x0004 (expected 0x0019) WRONG
```

## Root cause

The vendored qemu computes m68k flags lazily: `gen_logic_cc` only writes
`QREG_CC_N` and sets `cc_op=CC_OP_LOGIC` (target/m68k/translate.c, ~L690); Z/C/V
are derived from the cc_op state when the flags are actually read.

Unicorn's register read breaks that scheme. In `qemu/unicorn/unicorn.c` (~L73) the SR handler sets
`env->cc_op = CC_OP_FLAGS;` before calling
`cpu_m68k_get_sr`. `COMPUTE_CCR` then takes the `CC_OP_FLAGS` branch and uses the stored
`env->cc_z`, `env->cc_c`, `env->cc_v` (whatever the last write left there)
instead of computing from `cc_op` state. That is why Z is wrong on nearly every read.

## Fix

Deleting the single line `env->cc_op = CC_OP_FLAGS;` and rebuilding 2.1.4 makes
all four cases return the expected values 0x0008 / 0x0000 / 0x0015 / 0x0019.
I verified this against a locally patched build; the repro above still passes
against stock 2.1.4 unchanged.
