# SoC development roadmap

This is a proposed backlog for future contributors and coding agents. The release numbers describe a suggested order. Unchecked items are planned work. Each item includes a way to verify the result. Ship small changes independently and keep the current rules available as the default preset.

## Start here

1. **Fix the overlapping turn panel** so players can see their resources at every supported window size.
2. **Make remote play easy** with a saved relay and a shareable invitation.
3. **Protect progress** with local autosaves and reliable rejoining.
4. **Make boards reproducible** so players can share layouts and developers can reproduce failures.
5. **Record match events** for post-game statistics, replay and AI evaluation.

The first fix can ship alone. Board generation and local saves can proceed independently of relay work. Start AI decision tests early. Run large tournaments once deterministic simulation is available.

## v0.2.0 — Layout and remote play

[Room controls, deployment and recovery](remote-play.md) · [Before](art/v0.2.0/before.png) · [After](art/v0.2.0/after.png)

The German play-phase captures use 1280×720 at automatic scale 0.882 with a full hand and an active notification. The observed collision was between Build and the trade buttons. Adjacent development stacks also obscured their count badges. The resource and turn panel rectangles already had a gap. The exact reported resource overlap did not reproduce.

Run `make layout-test` under a desktop or Xvfb for 1024×720, 1280×720, 1366×768, 1440×980, 1920×1080 and a resize sweep. Run `make remote-play-test` for direct and relay sessions, and `make tls-test` on Linux with Python 3 and the OpenSSL command-line tools for certificate checks.

### First task — Keep resources visible

- [x] Reproduce the reported overlap between the turn panel and resource cards. Capture the window size, UI scale, language and match phase. Start at 1280×720, 1366×768, 1440×980 and 1920×1080, then resize continuously.
- [x] In `src/renderer_ui_bounds.inc`, calculate a shared area for the turn controls and hand. Switch to a compact layout when their measured widths exceed the available space. Use the same rectangles for drawing and hit testing. Keep card counts legible.
- [x] Test the largest hand, long translated text, active notifications, trading and development cards. Add rectangle-intersection checks for the supported sizes. Attach before/after screenshots and confirm every visible control is clickable after resizing.

### Join a friend

Existing code supports direct connections, relay rooms, lobby seats, protocol negotiation and authoritative rejoin snapshots. Extend `main_menu.c`, `settings_store.c`, `netplay.c` and `match_session.c`.

- [x] **Host and join.** Remember the last successful relay endpoint. Generate a six-character room code on Host, retry collisions and accept pasted invitations on Join. Include the endpoint when players use a custom server. Keep manual LAN and relay settings available. Test two fresh clients, duplicate rooms, invalid codes and unreachable hosts.
- [x] **Lobby.** Add display names, color selection and explicit ready controls alongside existing seat and AI settings. Clear readiness on rule or seat changes. Show a useful version mismatch message. Verify two clients agree on seats and rules before starting.
- [x] **Transport.** Document a domain and TLS termination for the standalone relay. Prefer verified WSS for public rooms. Keep addresses configurable and exclude private server details from source. Test valid and invalid certificates and preserve explicit local connections.
- [x] **Recovery.** Display latency, last contact and retry status. Retry with increasing delays and reclaim the original seat using a private reconnect token. Resume from the latest authoritative state. Drop a client during discard, trade and robber selection. Verify no duplicate action, lost ownership or exposed hand.
- [x] **Seat changes.** Offer host-controlled AI takeover after a grace period. Return control at a safe action boundary. Treat host loss separately because the relay only forwards traffic. Explain how to recover from the last host save.
- [x] **Social play.** Add room chat, emoji, mute and spectator seats. Send spectators only public events and public board data. Inspect actual payloads for hidden hands, deck order and private choices. Add a rematch vote preserving names and seat preferences while resetting match state.

## v0.3.0 — Save games, fair boards and controls

- [x] **Local saves.** [Save format and recovery](local-saves.md) Audit `map_snapshot.c` for missing turn state, pending choices, randomness and configuration. Wrap the snapshot in a versioned save containing the missing fields. Write a temporary file, validate it, then replace the previous save atomically. Keep a backup. Load into temporary state before replacing a live match. Test interrupted writes, corrupt files and unsupported versions.
- [x] **Continue and recovery.** Show turn, date and players in the save picker. Autosave after committed actions. Reload during setup, discard, free roads and pending trades. Compare legal next actions and the next deterministic outcome. For remote games, restore from the host and require clients to reclaim seats. See [local recovery](local-saves.md) and [host recovery](remote-play.md).
- [x] **Board seeds.** Separate terrain and number generation in `map.c` from private deck, dice and theft randomness. Share only the layout seed, generator version and preset. Verify matching layouts across platforms without revealing future draws.
- [x] **Balanced preset.** [Distribution report](board-layouts.md) Preserve tile and token counts. Reject adjacent 6/8 tokens and score production spread across resources and legal opening intersections. Bound retries and report fallback. Compare 1,000 fixed seeds against unrestricted boards. Publish distributions before choosing tighter limits.
- [x] **Safe undo.** Start with a local placement preview and cancel option. Allow committed undo only before any new information or other player's response. Block undo across rolls, draws, steals and trades. Verify costs, pieces, awards and victory points after reversal.
- [x] **Faster turns.** Show building costs, missing resources and placement restrictions. Add configurable shortcuts, optional automatic rolls and dismissible end-turn reminders. Preserve the opportunity to play a pre-roll Knight. Suppress shortcuts during text entry.
- [x] **Camera and privacy.** Add cursor-centered zoom, pan and reset. Verify corner and edge picking at every zoom level. Cover private information at each hotseat handoff, including the log, tooltips and discard prompts.

### Trading improvements

- [x] Add quick presets, resource wish lists, open requests and port-rate comparisons. Preview the final hand before confirmation. Test bank shortages and every port rate.
- [x] Give offers stable IDs and revisions. Allow counteroffers and multiple responses. The initiator selects one, then the host rechecks ownership, transfers resources once and expires competing responses. Test simultaneous acceptance, stale replies, cancellation and reconnection in `tests/trade_validation.c` and remote tests.
- [x] Show completed exchanges in trade history. Respect visibility rules for rejected offers and private negotiations.

## v0.4.0 — Presentation and accessibility

- [x] Show wood, wheat, clay, sheep and ore icons beside the 2:1 port ratio. Keep generic ports labeled 3:1.
- [x] Animate production from tiles to the correct hand, construction, upgrades, dice, robber movement, awards and victory. Trigger effects from confirmed events. Skip or accelerate effects without changing action timing or repeating effects after resync.
- [x] Add terrain detail, coastal waves, cloud shadows and optional themes. Start with Classic and Medieval. Reuse the theme interface for Winter, Desert and Fantasy. Check number tokens, ports and robber visibility on every terrain.
- [x] Add a saved Reduce motion option for board setup, construction, development card reveals and dice. Preserve action timing.
- [x] Match player symbols on roads, settlements and cities to the player panels and hotseat handoff screen.
- [x] Add distinct player patterns, scalable text and a low-effects mode. Verify the board in grayscale and at the smallest supported window.
- [x] Add dice, building, card, trade, turn and victory sounds plus optional ocean, forest and music tracks. Save independent volume and mute settings. Verify play with audio disabled or missing. Record asset licenses and package the assets on each platform.

## v0.5.0 — Stronger, fairer AI

Work in `ai_controller.c`. Preserve the existing difficulty levels and use the current AI as a baseline. Change one decision policy at a time.

- [ ] **Baseline.** Add a proposed `make ai-test` target and a headless tournament runner. Separate simulation from Raylib presentation and wall-clock delays. Use fixed seeds, rotate seats and starting order, and provide deterministic node limits for tests. Record results, turn count, discards, roads per settlement, card use, nodes, timeouts and median and 95th-percentile decision time.
- [ ] **Fair information.** Replace direct opponent hand, hidden VP and development card evaluation with visible scores and estimates from public events. Keep exact information for the AI's own seat. With identical observations and random seed, swapping hidden opponent hands must leave the decision unchanged.
- [ ] **Search.** Check immediate wins first. Evaluate each plausible first move before deepening promising sequences. Return the best completed depth on timeout. Cache equivalent positions using remaining action budgets, phase and available information. Test a winning city late in move order with a tight budget.
- [ ] **Expansion.** Search legal paths to future settlements. Score expected production, resource diversity, port access, road cost and competition. Recompute after a block. Compare a dead end against a two-road route to a strong site. Check ties and interruptions when pursuing Longest Road.
- [ ] **Strategy.** Compare expansion, cities, Largest Army, Longest Road and port economies by expected turns to points. Reconsider after losses, blocked routes or changing production. Test that the AI saves for a city when another road has little value.
- [ ] **Threats and trade.** Estimate opponents' next-turn wins. Evaluate robber targets, defensive Knights, road interruptions and trades against that risk. Test declining a deal that clearly enables a leader to win and accepting a safe mutually beneficial offer.
- [ ] **Personalities.** Offer Architect, Expansionist, Commander, Merchant, Strategist and Saboteur as optional preferences independent of difficulty. Never suppress a guaranteed win. Compare build, trade and disruption frequencies across matched games.
- [ ] **Expert experiment.** Sample dice and plausible hidden hands for promising moves. Compare against deterministic search at equal elapsed time. Report paired win rates, uncertainty and latency. Add Expert only if the improvement is repeatable and turns remain responsive.

## v0.6.0 — Statistics, replay and achievements

- [ ] **Event history.** Extend the game log with ordered, versioned events for accepted actions and random outcomes. Deduplicate after reconnect. Separate private state from public history. Replay from initial state and compare hashes at checkpoints. Keep private replays local by default.
- [ ] **Match report.** Graph dice frequencies and victory points by turn. Show production, theft, discards, completed and rejected trades, cards bought and played, road length, award transfers, turn times and duration. Allow returning to the final board. Verify totals against a scripted match.
- [ ] **Luck analysis.** Before each roll, weight eligible production by dice probability, accounting for cities and the robber. Report bank shortages separately. Compare expected and actual income per resource. Explain that this measures production variance, not player skill.
- [ ] **Local profiles.** Track completed games, wins, streaks, average points, colors, AI difficulty and head-to-head results. Use stable IDs and count each match once across reloads. Support reset and exclude sandbox results.
- [ ] **Achievements.** Track a 12-edge continuous road, a win without playing Knights, a five-point comeback, ten completed trades, four simultaneous cities, five consecutive wins and defeating three Hard opponents. Test exact thresholds and duplicate events.

## v0.7.0 — Optional rules and modes

Store a versioned rules preset in the lobby, saves and replay header. Show changed rules before players ready up. Validate compatibility on the host. Test the default rules after each addition.

| Mode | Proposed behavior and key test |
| --- | --- |
| Quick / Marathon | Target 7 or 15 points. Check hidden points and award transfers at the threshold. |
| Blitz | Give each player 30 seconds. Define automatic legal choices for mandatory prompts and test disconnects. |
| Friendly Robber | Protect low-score players using visible points. Define a fallback when all targets are protected. |
| Balanced Dice | Shuffle 36 ordered dice pairs. Verify totals and preserve the remaining deck across saves. |
| Rich Island | Increase production. Test simultaneous claims when the bank runs short. |
| Fog of War | Reveal tiles through exploration. Check that clients receive only revealed data. |
| Teams | Support two teams of two. Specify shared victory, trading and award ownership before implementation. |
| Chaos | Use a seeded event deck. Record outcomes so replay reproduces each event. |
| Sandbox | Allow unlimited building resources. Keep placement validation and exclude competitive records. |

## v0.8.0 — Larger maps and exploration

- [ ] Audit fixed tile, edge and corner limits in generation, topology, rendering, AI, snapshots and network messages. Introduce a board descriptor and test the original map before adding one larger layout.
- [ ] Prototype exploration with the fog rules. Check that revealed tiles reconnect to the same roads after save/load and resync. Measure rendering and AI latency on the largest supported layout before adding more mechanics.

## v1.0.0 — Distribution and reliability

- [ ] Add a Linux build and test job to `.github/workflows/release-packages.yml`. The current Ubuntu publishing job collects Windows and macOS artifacts. Produce a Linux archive first, then an AppImage and checksums. Launch on a clean Linux installation without build dependencies.
- [ ] Add optional update notifications with release notes and a download link. Verify offline startup and dismissed versions.
- [ ] Automate host/client matches including a dropped connection, stale action, resync, rematch and incompatible protocol. Test Windows, macOS and Linux combinations. Include save migration, accessibility, packaging and crash recovery in the release checklist.

## Verification for each change

See the [source layout](source-layout.md) for module responsibilities. Rebuild cleanly after header or included-file changes. Run the suites affected by the change.

```sh
make clean && make
make rules-test && ./rules_test
make trade-test && ./trade_test
make remote-play-test
```

Record commands, results, unresolved failures and reproducible seeds in the pull request. Include screenshots for visual changes and host/client steps for network changes. Mark an item complete only after its checks pass and document any remaining limitations.
