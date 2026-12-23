# Rosetta 2: CMPXCHG differs from x86 processors in three ways

Measured on Apple M4, macOS 27.3 (26C5047e), system Rosetta 2, 2026-12-17/18.
Repro: [`repro/rosetta2_cmpxchg.c`](../repro/rosetta2_cmpxchg.c).

## Summary

`cmpxchg dest, src` compares the accumulator (RAX) with `dest`. If they are
equal it stores `src` in `dest`; if not it loads `dest` into the accumulator.

| | Case | x86 processors | Rosetta 2 |
|---|---|---|---|
| 1 | Flags, every width, register or memory, with or without LOCK | `accumulator - dest` | `dest - accumulator` |
| 2 | 32-bit, values equal | RAX not written | EAX written, RAX bits 63:32 cleared |
| 3 | 32-bit register destination, values differ | destination not written | written back, bits 63:32 cleared |

ZF is the same in both directions, so code that only asks "did the swap
succeed" is not affected. That is almost all code. What can be affected is code
that reads CF, SF or OF after CMPXCHG, code that keeps data in the upper half of
a register across a 32-bit CMPXCHG, and emulators or decompilers that use
Rosetta as their reference.

## Evidence

```text
                                           Rosetta 2          x86
1  cmpxchg rbx,rcx    rax=1 rbx=2          CF=0 SF=0          CF=1 SF=1
1  lock cmpxchg [m],rcx  rax=1 m=2         CF=0 SF=0          CF=1 SF=1
2  cmpxchg ebx,ecx    equal, RAX           0000000000000005   aaaaaaaa00000005
3  cmpxchg ebx,ecx    not equal, RBX       0000000000000002   2222222200000002
```

- **x86 side:** identical results on AMD EPYC 7763, 9V45 and 9V74, Intel Xeon
  6973P-C and Intel Core i7-8700B (2026-12-18), and on an Intel Xeon @ 2.30GHz
  (2026-12-23). Most of these are virtual machines; the instructions still
  execute on the processor.
- **Rosetta side:** 62 instruction forms with 2000 random inputs each, compared
  with a hand-written model of the manual. 54 forms matched on every defined
  bit. The 8 that did not are all CMPXCHG, and the three rules above account for
  all 16,000 recorded CMPXCHG cases.
- **Other implementations:** Bochs, KVM and QEMU agree with the processors on 1
  and 2. On 3 KVM writes the destination back; Bochs and QEMU do not, and the
  processors agree with Bochs and QEMU.

## Prior reports

Case 2 was described earlier in
[BareMetalVI#978](https://github.com/BareMetalVI/BareMetalVI/issues/978)
(2026-12-03). The flag difference in case 1 had also been noticed in another
project, whose issue page is no longer available. I have not found an earlier
description of case 3.

Not reported to Apple at the time of writing.
