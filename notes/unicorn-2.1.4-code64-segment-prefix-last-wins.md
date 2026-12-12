# unicorn 2.1.4, x86-64: the last segment prefix wins instead of the segment priority order

Tracked upstream as [unicorn-engine/unicorn#1781](https://github.com/unicorn-engine/unicorn/issues/1781).
Verified on unicorn 2.1.4 Homebrew build, macOS arm64, 2026-12-13. Repro: [`repro/unicorn_1781_prefix_order.c`](../repro/unicorn_1781_prefix_order.c).

## Summary

In 64-bit code, stacked segment prefixes are applied in "last one wins" order
instead of the architectural `GS > FS > ES > DS > CS > SS` priority. A `2E`
(CS) prefix after `65` (GS) silently redirects a GS-based access to flat space.

## Reproduction

`RAX = GS_BASE = 0x17D4`. Page 0x2000 is mapped and covers `0x2FA8`, the
effective address of `gs:[rax]`. `0x17D4` itself is unmapped. `00 00` = `add byte ptr [seg:rax], al`.

```text
65 2e 00 00 (GS,CS) -> 6 (UC_ERR_READ_UNMAPPED)   # CS overrode GS, faults on 0x17D4
2e 65 00 00 (CS,GS) -> 0 (UC_ERR_OK)              # GS overrode CS, reads 0x2FA8
65 00 00    (GS)    -> 0 (UC_ERR_OK)
2e 00 00    (CS)    -> 6 (UC_ERR_READ_UNMAPPED)
```

The first pair is the bug: swapping the prefixes flips which address is
accessed, which should not happen in 64-bit mode.

## Root cause

The prefix loop in `qemu/target/i386/translate.c` (~L4876-4898) executes
`s->override = R_xx` for every segment prefix unconditionally, so the last
prefix parsed wins. Capstone disassembles these the same way (`add byte ptr
cs:[rax], al` for `65 2e 00 00`), which suggests the two projects share the misunderstanding
rather than this being a one-off decode error.

## Fix

Ignoring prefixes `0x26/0x2e/0x36/0x3e` in that loop when `CODE64(s)` is set
fixes it. After rebuilding with that change the same four sequences give OK /
OK / OK / READ_UNMAPPED, i.e. `gs:[rax]` always wins and plain CS faults on the
unmapped address as it should.
