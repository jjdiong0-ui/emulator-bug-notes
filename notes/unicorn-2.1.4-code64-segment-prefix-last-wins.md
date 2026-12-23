# unicorn 2.1.4, x86-64: a CS/DS/ES/SS prefix cancels an earlier GS override

Tracked upstream as [unicorn-engine/unicorn#1781](https://github.com/unicorn-engine/unicorn/issues/1781).
Verified on unicorn 2.1.4 (Homebrew build and a source build of the 2.1.4 tag), macOS arm64, 2026-12-18.
Repro: [`repro/unicorn_1781_prefix_order.c`](../repro/unicorn_1781_prefix_order.c).

**Status, 2026-12-23:** open. Present in 2.1.4 and on `dev` at `8317c393`. No
pull request that I could find names this issue.

## Summary

In 64-bit code, unicorn lets the last segment prefix win, including the
CS/DS/ES/SS prefixes that have no effect in 64-bit mode. A `2E` (CS) prefix
after `65` (GS) silently turns a GS-based access into a flat one.

AMD's manual says that in 64-bit mode the CS, DS, ES and SS segment-override
prefixes have no effect, that only FS and GS remain segment overrides, and that
the four ignored prefixes are not treated as segment overrides for the
multiple-prefix rules
([AMD64 APM Vol. 3](https://kib.kiev.ua/x86docs/AMD/AMD64/24594_APM_v3-r3.37.pdf),
[Vol. 2](https://docs.amd.com/api/khub/documents/LNBl5evreogi0r25VIFF2g/content)).
By that rule `gs:[rax]` should be used whichever order the two prefixes come
in.

## Reproduction

`RAX = GS_BASE = 0x17D4`. Page 0x2000 is mapped and covers `0x2FA8`, the
effective address of `gs:[rax]`. `0x17D4` itself is unmapped. `00 00` = `add byte ptr [seg:rax], al`.

```text
65 2e 00 00 (GS,CS) -> 6 (UC_ERR_READ_UNMAPPED)   # CS cancelled GS, faults on 0x17D4
2e 65 00 00 (CS,GS) -> 0 (UC_ERR_OK)              # GS used, reads 0x2FA8
65 00 00    (GS)    -> 0 (UC_ERR_OK)
2e 00 00    (CS)    -> 6 (UC_ERR_READ_UNMAPPED)   # CS has no base in 64-bit mode
```

The first pair is the bug: swapping the prefixes changes which address is
accessed, although the CS prefix should have no effect.

## Real hardware

[`repro/x86_hw_check.c`](../repro/x86_hw_check.c) runs the same four byte
sequences directly on the processor. On an Intel Xeon @ 2.30GHz (Linux VM,
2026-12-23):

```text
65 2e 00 00 (GS,CS) -> used GS
2e 65 00 00 (CS,GS) -> used GS
65 00 00    (GS)    -> used GS
2e 00 00    (CS)    -> fault
```

The order makes no difference, as the manual says.

## Root cause

The prefix loop in `qemu/target/i386/translate.c` (L4876-4898) executes
`s->override = R_xx` for every segment prefix, whatever the mode, so the last
prefix parsed wins. Capstone disassembles `65 2e 00 00` the same way
(`add byte ptr cs:[rax], al`).

## Fix

Only set `s->override` for `0x2e/0x36/0x3e/0x26` when `!CODE64(s)`. Built from
the 2.1.4 tag with `-DUNICORN_ARCH=x86`, the stock build gives the output
above, and the patched build gives:

```text
65 2e 00 00 (GS,CS) -> 0 (UC_ERR_OK)
2e 65 00 00 (CS,GS) -> 0 (UC_ERR_OK)
65 00 00    (GS)    -> 0 (UC_ERR_OK)
2e 00 00    (CS)    -> 6 (UC_ERR_READ_UNMAPPED)
```

`gs:[rax]` is used in both orders, and plain CS still faults on the unmapped
flat address.

The change is in
[`patches/unicorn-2.1.4-issue-1781.patch`](../patches/unicorn-2.1.4-issue-1781.patch).
Upstream QEMU has the same `if (!CODE64(s))` guard in
`target/i386/tcg/decode-new.c.inc` (checked at `096b068`, 2026-12-22).

## Correction (2026-12-18)

The first version of this note said the expected behaviour was an
"architectural `GS > FS > ES > DS > CS > SS` priority" and that capstone
"shares the misunderstanding". The AMD manual defines no such priority, and I
have no source for it. The expected behaviour is now stated from the AMD manual, as
above. The repro and its output were unchanged and were re-run, and the fix
was re-verified on a source build.
