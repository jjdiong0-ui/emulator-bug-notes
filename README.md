# emulator-bug-notes

[![License: CC BY 4.0](https://img.shields.io/badge/License-CC%20BY%204.0-lightgrey.svg)](LICENSE)

Bugs in emulators and binary translators: what goes wrong, why, and a small
program that shows it. Each note says what was run, where and when.

## Notes

Status checked 2026-12-23 against Unicorn 2.1.4 and its `dev` branch (`8317c393`).

| Note | Upstream | Status | One line |
|---|---|---|---|
| [x86-64: last segment prefix wins](notes/unicorn-2.1.4-code64-segment-prefix-last-wins.md) | [#1781](https://github.com/unicorn-engine/unicorn/issues/1781) | **Open**, patch here | A CS prefix cancels GS in 64-bit code. Checked on a real processor; upstream QEMU has the same guard |
| [Exceptions are never delivered](notes/unicorn-2.1.4-hooks-replace-exception-delivery.md) | [#1778](https://github.com/unicorn-engine/unicorn/issues/1778), [#1732](https://github.com/unicorn-engine/unicorn/issues/1732) | **Open** | One cause for two bugs: TF stays set on x86, `ESR_ELx` stays 0 on aarch64 |
| [Rosetta 2: CMPXCHG](notes/rosetta2-cmpxchg.md) | – | **Present** on macOS 27.3 | Flags computed the wrong way round, and two 32-bit cases clear the upper half of a register |
| [m68k: SR returns stale flags](notes/unicorn-2.1.4-m68k-sr-stale-flags.md) | [#1733](https://github.com/unicorn-engine/unicorn/issues/1733) | Fixed on `dev` by others | Reading SR replaces the lazy flag state with old values |
| [ppc64: wrong CPU model](notes/unicorn-2.1.4-ppc64-cpu-model-offset.md) | [#1779](https://github.com/unicorn-engine/unicorn/issues/1779) | Fixed on `dev` by others | Asking for a 970 selects a 32-bit 40x core |

## Run it yourself

```sh
./check.sh                    # the installed Unicorn
./check.sh SRC_DIR LIB_DIR    # any other build, e.g. the dev branch
```

It builds every Unicorn repro and prints `PRESENT` or `not present`:

```text
                                2.1.4         dev 8317c393
unicorn_1732_arm64_esr          PRESENT       PRESENT
unicorn_1733_m68k_sr_flags      PRESENT       not present
unicorn_1778_x86_tf_after_db    PRESENT       PRESENT
unicorn_1779_ppc64_cpu_model    PRESENT       not present
unicorn_1781_prefix_order       PRESENT       PRESENT
```

`repro/x86_hw_check.c` and `repro/rosetta2_cmpxchg.c` need no emulator; the
build command is at the top of each file.

## Corrections

- **2026-12-23:** the m68k and ppc64 bugs were already fixed on Unicorn's `dev`
  branch when I wrote about them. I had only checked the release and `master`.
  `check.sh` now covers that step.
- **2026-12-18:** the first m68k repro never executed, and two other notes had an
  encoding or wording error. Details are at the end of each note.

## License

Notes and reproduction sources: [CC BY 4.0](LICENSE) — reuse and quote with attribution.
