# unicorn 2.1.4: exceptions are never delivered, so TF and ESR_ELx stay wrong

Two issues with one cause:
[unicorn-engine/unicorn#1778](https://github.com/unicorn-engine/unicorn/issues/1778) (x86) and
[unicorn-engine/unicorn#1732](https://github.com/unicorn-engine/unicorn/issues/1732) (aarch64).
Verified on the 2.1.4 release (macOS arm64 and Linux x86-64) and on `dev` at `8317c393`.
Repros: [`repro/unicorn_1778_x86_tf_after_db.c`](../repro/unicorn_1778_x86_tf_after_db.c),
[`repro/unicorn_1732_arm64_esr.c`](../repro/unicorn_1732_arm64_esr.c).

**Status, 2026-12-23**

- #1778: open. Pull request [#2527](https://github.com/unicorn-engine/unicorn/pull/2527)
  (2026-12-19) clears TF in `cpu_handle_exception` before the hooks run, the
  change I suggested in the issue on 2026-12-04. I have not run that branch.
- #1732: open. No pull request that I could find names this issue.

## What happens

```text
x86      TF set, one nop:   RFLAGS = 0x0102 afterwards, TF still set
aarch64  svc #0:            ESR_EL1 = 0x00000000, expected 0x56000000
aarch32  svc #0 (control):  ESR     = 0x46000000
```

## Root cause

A processor does more than jump to a handler when it takes an exception. It also
updates state: x86 clears TF, aarch64 writes the syndrome to `ESR_ELx`. In QEMU
that work is done by the target's `do_interrupt`.

Unicorn does not call it. `cpu_handle_exception` (`qemu/accel/tcg/cpu-exec.c`)
runs the `UC_HOOK_INTR` callbacks instead, or stops with `UC_ERR_EXCEPTION` if
there are none. Whatever `do_interrupt` would have changed stays unchanged:

| Guest | State that is skipped | Where QEMU does it |
|---|---|---|
| x86 | `eflags &= ~TF_MASK` | `do_interrupt_protected/64/real`, `target/i386/seg_helper.c` |
| aarch64 | `cp15.esr_el[] = exception.syndrome` | `arm_cpu_do_interrupt`, `target/arm/helper.c` |

aarch32 looks right only because `UC_ARM_REG_ESR` reads
`env->exception.syndrome` directly.

## What a fix needs

- x86: clear TF for `#DB` before the hooks run.
- aarch64: commit the syndrome to `ESR_ELx` before the hooks run, or read it
  from `env->exception.syndrome` as aarch32 does. Not implemented here.

Until then a hook has to do this work itself.
