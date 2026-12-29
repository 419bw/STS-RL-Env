# STS-RL-Env Conventions

- **Drive Tests Through Real Flows:** Set up and advance scenarios via public entry points (`src/test/TestHelpers.h`, `RunFlow`, `CombatFlow`, `ActionManager`, `PlayerActions`, `RunActions`) rather than mutating internal state or bypassing lifecycle transitions.
- **Scenario Tests for Non-Trivial Content:** When adding or changing content with branching, ordering, stacking, or cross-system interaction, add a black-box scenario `TEST_CASE` with `SECTION`s (skip trivial single-line effects).
- **Organize by Domain:** Group tests by domain/batch with Catch2 `[tag]`s instead of one file per asset, and keep `CMakeLists.txt`'s `TEST_SOURCES` updated.
- **Data as Single Source of Truth:** Edit `data/*.json` and regenerate with `python3 tools/gen_data.py` (verify with `--check`); never edit `src/generated/` directly.
