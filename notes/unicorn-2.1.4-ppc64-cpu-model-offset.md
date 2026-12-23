# unicorn 2.1.4, ppc64: uc_ctl_set_cpu_model selects a 32-bit 40x core

Tracked upstream as [unicorn-engine/unicorn#1779](https://github.com/unicorn-engine/unicorn/issues/1779).
Verified on unicorn 2.1.4 Homebrew build, macOS arm64, 2026-12-13; reproduction re-run 2026-12-18. Repro: [`repro/unicorn_1779_ppc64_cpu_model.c`](../repro/unicorn_1779_ppc64_cpu_model.c).

**Status, 2026-12-23:** still in the 2.1.4 release, already fixed on the `dev`
branch by [#2308](https://github.com/unicorn-engine/unicorn/pull/2308)
(Máté Kukri, merged 2026-07-14). It adds the same table offset and also sets
`MSR_HVB` at reset, which I had not found. On `dev` both `stwu` and `stdu` now
execute, with the default model and with the 970.

## Summary

`uc_ctl(uc, UC_CTL_CPU_MODEL, UC_CPU_PPC64_970_V2_2)` does not select the 970.
The user model is bounds-checked with an offset that is only then added for the
default model, but the table lookup itself drops the offset, so the enum value
indexes `ppc_cpus[]` from the top of the table and lands in the 32-bit 40x
entries. 64-bit-only instructions then decode as illegal.

## Reproduction

Run one instruction under two models, both on a mapped page:

```text
default  stwu(32-bit) -> 21 (UC_ERR_EXCEPTION)   # default POWER10 path is broken too
default  stdu(64-bit) -> 21 (UC_ERR_EXCEPTION)
set(970) stwu(32-bit) -> 7  (UC_ERR_WRITE_UNMAPPED)  # decoded and executed (r1=0 -> store fault)
set(970) stdu(64-bit) -> 21 (UC_ERR_EXCEPTION)       # 64-bit-only: decodes as illegal
```

`stdu r1,-32(r1)` is encoded as `F8 21 FF E1` (DS-form, opcode 62, XO=1).
The `set(970)` pair is the proof: a 32-bit store that a 403 core knows executes
far enough to fault on the unmapped destination, while `stdu`, which is
64-bit-only, dies at decode. So the "970" here behaves exactly like a 40x core.

## Root cause

In `qemu/target/ppc/translate_init.inc.c`, `cpu_ppc_init` adds the table offset
for the default model only:

```c
uc->cpu_model = UC_CPU_PPC64_POWER10_V1_0 + UC_CPU_PPC32_7457A_V1_2 + 1;
```

A model passed by the caller is bounds-checked against that offset but the
lookup right below is `ppc_cpus[uc->cpu_model]` without it, so user-supplied
64-bit enum values land in the 32-bit entries. I dumped what it actually picks
for seven models at the time of writing, on master:

```text
UC_CPU_PPC64_970_V2_2     (2)  -> 401b2
UC_CPU_PPC64_970FX_V3_1   (7)  -> 401g2
UC_CPU_PPC64_970MP_V1_1   (9)  -> cobra
UC_CPU_PPC64_POWER5_V2_1  (10) -> 403ga
UC_CPU_PPC64_POWER7_V2_3  (11) -> 403gb
UC_CPU_PPC64_POWER8E_V2_1 (13) -> 403gcx
UC_CPU_PPC64_POWER10_V1_0 (18) -> 405crc
```

All 32-bit 40x cores. stw/lwz work because a 403 knows them, anything
64-bit-only decodes as illegal.

## Fix and its limits

Adding the offset for user models too selects the right entry and the 64-bit
opcodes reach the translator. I could not get a full run working on top of that: e5500 hangs on the first
fetch. The offset fix alone just makes the model selection honest; ppc64
clearly has more problems beyond it. The model table dump and the offset fix
above are from 2026-12-13 and were not re-run for the 2026-12-18 correction.

## Correction (2026-12-18)

The first version of the repro used `F8 21 FF E0` for `stdu`. With XO=0 that
is `std r1,-32(r1)`, not `stdu`. The repro now uses the real `stdu` encoding
`F8 21 FF E1`. Re-run on stock 2.1.4 it gives exactly the four results shown
above, so the conclusion does not change.
