# emulator-bug-notes

[![License: CC BY 4.0](https://img.shields.io/badge/License-CC%20BY%204.0-lightgrey.svg)](LICENSE)

Write-ups of emulator bugs I ran into while using Unicorn as an instrumentation
target, verified locally on unicorn 2.1.4 (Homebrew, macOS arm64). Each note
states what was run and when; reproduction sources are in `repro/`.

**Correction, 2026-12-18:** the first m68k repro never executed (its code page
had no execute permission), and two other notes had an encoding or wording
error. All three repros have been fixed and re-run, and the m68k and x86 fixes
re-verified on source builds of 2.1.4. The bugs themselves stand. Details are
at the end of each note.

| Note | Bug | One line |
|---|---|---|
| [m68k: SR returns stale flags](notes/unicorn-2.1.4-m68k-sr-stale-flags.md) | unicorn-engine/unicorn#1733 | Any `UC_M68K_REG_SR` read forces `CC_OP_FLAGS` and computes from stale `cc_z/cc_c/cc_v`, so SR is wrong after nearly every flag-setting instruction |
| [x86-64: last segment prefix wins](notes/unicorn-2.1.4-code64-segment-prefix-last-wins.md) | unicorn-engine/unicorn#1781 | In 64-bit code `GS 2E` and `2E 65` behave oppositely; the prefix loop keeps overwriting `s->override`, and capstone disassembles the same way |
| [ppc64: set_cpu_model selects the wrong core](notes/unicorn-2.1.4-ppc64-cpu-model-offset.md) | unicorn-engine/unicorn#1779 | The user-supplied model is bounds-checked with the default model's table offset but indexed without it, so `UC_CPU_PPC64_970` lands in 32-bit 40x entries |

Related notes planned: TB-cache vs `until` ordering (needs a cleaner repro before I publish it).

## License

Notes and reproduction sources: [CC BY 4.0](LICENSE) — reuse and quote with attribution.
