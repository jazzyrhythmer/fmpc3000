# FMPC3000

FMPC3000 (the fork was called FMPC-1 until 2026-12-08) is a fork of Hortator 1.0.1 (https://github.com/DeadActive/hortator, upstream commit 44c9ad4), the drum-machine firmware for the M-VAVE FM-1, being reduced to a sample-only firmware. The upstream remote is `upstream` and its full git history is kept in this repository. Like upstream, this project is licensed under GPL-3.0-only; the license text and the per-file SPDX/copyright headers are retained, and modifications stay under the same license.

## Target cost budget

`tests/target_budget.py` (budgets in `tests/target_budget.txt`) checks the cost of the render loops in the target build's disassembly, `build/felucca.dis`. It runs from `tests/run_tests.sh` after `./build.sh`, not from `tests/run_drum_tests.sh`. With the one-model table (Plan 1, Task 2) the removed models' render functions left its FUNCS list and its budget file; the remaining budgets were not re-recorded, so `fm1_alnk0_irq` (the ISR, which inlined some of those renders) may report a "note" below its budget until `BUDGET_UPDATE=1` is run on a target build.
