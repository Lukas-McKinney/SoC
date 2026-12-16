# Board codes in v0.3.0 development

Press F9 during a local game or as host to copy a code such as `v1-balanced-123`. Start another game with `./settlers --board v1-balanced-123` to recreate that terrain and those numbers. Codes contain the generator version, preset and a decimal seed from 0 to 4294967295. The host chooses the board. Guests receive the layout automatically.

With no layout option, new games and rematches use fresh classic boards. Use `--balanced` for fresh boards with separated 6 and 8 tokens. An explicit `--board` repeats that layout on restart and rematch. F9 is unavailable after restoring a v0.2.0 host checkpoint because it lacks the original seed.

The generator uses a separate 32-bit shuffle state. Generating terrain and token candidates never reads or reseeds the private gameplay PRNG. A code excludes the deck, starting player, dice and theft outcomes. It cannot replay an entire game.

## Comparison

Run `make board-test` to compare seeds 0 through 999. Both presets keep the desert in the center and use identical terrain at a given seed. Balanced retries number placements up to 128 times, then moves red tokens to four separated outer tiles if needed. The game logs that fallback.

| Metric across 1,000 boards | Classic | Balanced |
| --- | ---: | ---: |
| Boards with adjacent red tokens | 839 | 0 |
| Fallbacks | 0 | 0 |
| Resource production spread, p10 / p50 / p90 | 4 / 7 / 10 | 4 / 7 / 11 |
| Strongest opening intersection, p10 / p50 / p90 | 12 / 13 / 14 | 12 / 13 / 13 |
| Layout fingerprint | `85f21c3b` | `85538e5d` |

Each production point is one way out of 36 to roll a tile number with two dice. Resource spread is the highest resource total minus the lowest. The opening score sums adjacent tile points at each vertex on the empty board and takes the maximum. Percentiles use nearest ranks. Separation lowered the upper end of opening production in this sample. It did not improve median resource spread. No resource or opening thresholds are enforced.

[Linux, macOS and Windows validation](https://github.com/Lukas-McKinney/SoC/actions/runs/49869794178) confirmed both fingerprints across all three platforms.
