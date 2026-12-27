# 68000 cycle harness

Runs 68000 routines on Moira, a cycle-exact 68000 core, and reports cycles per call. In Ascent
this settled every speed question before anything was built on disc: write the hot loop here,
feed it data exported from a JS prototype, check its output against the prototype, then count.

- `bash harness/build.sh` (WSL) builds Moira (pinned, MIT, fetched at build time), the
  `m68kcall` tool, and every `kernels/*.s` into `harness/build/<name>.bin` + `.sym`.
- `src/m68kcall.cpp` documents the input format at the top: one call per line, registers in
  hex, `@ADDR=HEXBYTES` to write memory, `--out ADDR:LEN` to read results, `--profile` to split
  cycles by code region, `--wait START:END:N` for wait states.
- Memory is a flat 512KB at 0, like the sub CPU's program RAM, with no wait states by default.
  That's an assumption; say so when quoting numbers.
- Sub CPU 12.5MHz, main CPU 7.67MHz (NTSC) / 7.60MHz (PAL) for converting cycles to time.

Ascent's harness (github.com/seanbouk/ascent, `harness/`) has full examples: exporters that
patch a JS prototype through playwright, checkers that compare 68000 output with a Python model,
and profiled whole-frame kernels.
