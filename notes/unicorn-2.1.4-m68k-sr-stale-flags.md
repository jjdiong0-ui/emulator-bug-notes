# unicorn 2.1.4, m68k: reading UC_M68K_REG_SR returns stale flags

Tracked upstream as [unicorn-engine/unicorn#1733](https://github.com/unicorn-engine/unicorn/issues/1733).
Verified on unicorn 2.1.4 (Homebrew build and a source build of the 2.1.4 tag), macOS arm64, 2026-12-18.
Repro: [`repro/unicorn_1733_m68k_sr_flags.c`](../repro/unicorn_1733_m68k_sr_flags.c).

**Status, 2026-12-23:** still in the 2.1.4 release, already fixed on the `dev`
branch by [#2420](https://github.com/unicorn-engine/unicorn/pull/2420)
(Saqib Khan, merged 2026-10-17). I looked at `master` only and missed it.
That fix is also more complete than the one below: it removes the same line and
initialises `cc_op` in `reg_reset()`, because without that a guest whose first
instruction reads the flags can abort with "Bad CC_OP 0".

## Summary

Reading `UC_M68K_REG_SR` forces the lazy flag state to `CC_OP_FLAGS` before
computing SR, so the condition codes come from stale `cc_z`/`cc_c`/`cc_v`
instead of the last instruction. Z reads as set after nearly every instruction
and C is lost after `addi`/`subi`.

## Reproduction

Four sequences on d0, CPU model forced to a plain 68000. Expected CCR (the low
5 bits of SR) from M68000 semantics: `moveq` sets N/Z and clears V/C,
`addi.l`/`subi.l` set X/N/Z/V/C.

```text
moveq #-19               -> CCR 0x08  (N)
moveq #5                 -> CCR 0x00
moveq #-1; addi.l #1,d0  -> CCR 0x15  (X Z C: result 0 with carry out)
moveq #0;  subi.l #1,d0  -> CCR 0x19  (X N C: result -1 with borrow)
```

The repro prints the `uc_emu_start` error, PC and D0 for every case, so a run
that did not execute cannot be mistaken for a flag result. Output on stock 2.1.4:

```text
moveq #-19               err=0 PC=0x1002 D0=0xFFFFFFED SR=0x000C CCR=0x0C (expected 0x08) WRONG
moveq #5                 err=0 PC=0x1002 D0=0x00000005 SR=0x0004 CCR=0x04 (expected 0x00) WRONG
moveq #-1; addi.l #1,d0  err=0 PC=0x1008 D0=0x00000000 SR=0x0014 CCR=0x14 (expected 0x15) WRONG
moveq #0;  subi.l #1,d0  err=0 PC=0x1008 D0=0xFFFFFFFF SR=0x001C CCR=0x1C (expected 0x19) WRONG
```

D0 and PC are right in every case, so the instructions ran. Only the flags
read back through SR are wrong: Z is always set, C is always clear. The result
is the same with the default CPU model.

## Root cause

The vendored qemu computes m68k flags lazily: `gen_logic_cc` only writes
`QREG_CC_N` and sets `cc_op=CC_OP_LOGIC` (`qemu/target/m68k/translate.c`, L690),
and the flags are derived from the `cc_op` state when they are read.

Unicorn's register read breaks that. In `qemu/target/m68k/unicorn.c` (L75) the
SR handler sets `env->cc_op = CC_OP_FLAGS;` before calling `cpu_m68k_get_sr`.
`COMPUTE_CCR` (`qemu/target/m68k/helper.c`, L777) then takes the `CC_OP_FLAGS`
branch and uses the stored `env->cc_z`, `env->cc_c` and `env->cc_v`, which the
`CC_OP_LOGIC`/`CC_OP_ADD`/`CC_OP_SUB` paths never wrote. In that representation
Z is `cc_z == 0`, so a never-written `cc_z` reads as Z set.

## Fix

Delete the single line `env->cc_op = CC_OP_FLAGS;` at
`qemu/target/m68k/unicorn.c` L75. Built from the 2.1.4 tag with
`-DUNICORN_ARCH=m68k`, the stock build gives the WRONG output above, and the
build with that one line removed gives:

```text
moveq #-19               err=0 PC=0x1002 D0=0xFFFFFFED SR=0x0008 CCR=0x08 (expected 0x08) OK
moveq #5                 err=0 PC=0x1002 D0=0x00000005 SR=0x0000 CCR=0x00 (expected 0x00) OK
moveq #-1; addi.l #1,d0  err=0 PC=0x1008 D0=0x00000000 SR=0x0015 CCR=0x15 (expected 0x15) OK
moveq #0;  subi.l #1,d0  err=0 PC=0x1008 D0=0xFFFFFFFF SR=0x0019 CCR=0x19 (expected 0x19) OK
```

## Correction (2026-12-18)

The first version of this note (2026-12-13) was wrong in its evidence, though
not in its conclusion:

- The repro mapped the code page with no permissions (`uc_mem_map(..., 0)`) and
  ignored the `uc_emu_start` result. Every case stopped with
  `UC_ERR_FETCH_PROT` (14) before the first instruction, and the
  `SR=0x0004` it printed four times was the reset value, not a flag result.
- The bytes labelled `addi.l #1` / `subi.l #1` (`06 C1` / `04 C1`) were not
  those instructions. The correct encodings for d0 are `06 80` / `04 80`.
- The note said a patched build had been checked with that repro. With a repro
  that never ran, that check could not have shown anything.

The repro now maps the page executable, uses the right encodings, compares only
the CCR bits, and reports `DID NOT RUN` (exit 1) when execution fails; that last
check was confirmed by re-running it with the page mapped without permissions.
The bug and the one-line fix were then re-verified as shown above.
