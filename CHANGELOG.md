# Changelog

This changelog summarizes user-visible changes from `v0.1.5` to the current `HEAD`.

## v0.4.0

- Choose Classic, Medieval, Winter, Desert or Fantasy terrain with coastal waves and cloud shadows.
- Identify players by symbols and road patterns. Specialized ports show the resource they accept.
- Follow production, construction, city upgrades, robber movement, awards and victory. Press Backspace to skip current action effects.
- Open F1 for larger gameplay text, reduced motion and low effects. The scoreboard now leaves room for F1 at 1024×720.
- Adjust or mute game sounds, ocean, forest and music independently. All audio is synthesized locally and play continues without an audio device.

## v0.3.0

- Offer trades to one player or everyone, compare counteroffers and choose one response. Multiplayer now requires protocol 6.
- Use quantity presets, share resource wish lists, preview your hand and review the last eight completed exchanges.
- Press F1 to rebind shortcuts, enable automatic rolls or turn off end-turn reminders. Automatic rolls wait when a Knight is playable.
- Hover over Build cards and board sites to see missing resources and placement restrictions.
- Zoom at the cursor with the mouse wheel, middle-drag to pan and press Home to reset.
- Cover the screen between hotseat players, including discard decisions. Click or press Space when ready.
- Right-click to cancel an optional build preview. Press Ctrl+Z or Cmd+Z to undo the last eligible local placement.
- Save local games with F5. Resume manual saves, autosaves or backups with F6 from the main menu.
- Restore a hosted game with F10 for the autosave or F8 for the manual F7 checkpoint. Returning players reclaim their seats with their original tokens.
- Keep coastal trades visible above development cards and Build. Show card stacks as labeled rows when space is tight.
- Keep the Build menu anchored as it opens and leave it open through turn changes and build selections.
- Copy a board code with F9 as host or in local play. Use `--board` to recreate the layout without sharing private draws.
- Use `--balanced` to separate 6 and 8 tokens. See the [board comparison](docs/board-layouts.md).
- Fixed macOS checksum paths so the checksum and archive can be verified in the same folder.

## v0.2.0

- Kept build, trade and hand controls separate after resizing. Fixed water-trade amount clicks and exposed each development stack's count.
- Added saved relay endpoints, automatic collision retries, lobby names, color changes and ready votes. Multiplayer requires protocol 5 on both clients.
- Added link status, token-based rejoining, optional AI takeover and a manual host checkpoint.
- Added room chat, a smile reaction, mute, public-board spectators and unanimous rematches. See the [room guide](docs/remote-play.md).

## v0.1.10

- Added Linux x86-64 releases alongside Windows and macOS.
- Added six-character room codes and copy/paste invitations for relay games.
- Fixed premature lobby starts and Linux relay crashes on disconnect.
- Updated terrain, pieces and ports. Moved board messages into the sidebar and improved small-window layouts.

## Earlier changes since v0.1.6

### Changed

- Simplified the main menu by removing the redundant `Start vs AI` button, leaving a single `Start Game` entry that opens the unified local match seat picker.

- Rebalanced AI build heuristics so stronger road scoring no longer crowds out settlement expansion; AIs should place settlements more reliably instead of overbuying roads and cities.
- Added a Render Blueprint (`render.yaml`) for the relay web service so build/start commands and `/healthz` checks are configured consistently.

### Fixed

- Fixed relay WebSocket forwarding for Render-style deployments by relaying game traffic as binary frames and replying to ping frames with pong instead of dropping the connection.


## v0.1.6 (since v0.1.5)

### Added

- Added relay-based internet multiplayer with room codes, so matches can be hosted through a standalone relay server instead of LAN-only direct connections.
- Added WebSocket and secure relay transport support, including Render-friendly `wss://` deployment guidance and command-line relay launch options.
- Added a standalone `soc_relay` server target, Docker build support, and a WebSocket test client script for relay validation.
- Added a dedicated `trade-test` suite plus extra rules coverage for settlement placement edge cases, closed seats, thief blocking, development card timing, and rejoin recovery.

### Changed

- Reworked the multiplayer menu so both host and join flows support relay addresses and room codes, normalize `ws://` and `wss://` inputs, and default relay connections to port `443`.
- Updated lobby seat handling to support `Human`, `AI`, and `Closed` states, allowing proper two-player setups and correct setup and turn-order skipping for disabled seats.
- Improved AI decision quality with stronger settlement and road evaluation, smarter trade selectivity, better road placement fallback behavior, and broader rules-aware planning.
- Moved long AI play-phase planning off the main thread so the UI stays responsive while harder AI searches are running.
- Updated build and packaging flow with relay-specific make targets, cleanup rules, pthread linkage, and relay server packaging support.

### Fixed

- Fixed trade-decline handling so declining a pending trade no longer grants resources to the sender, and added automatic resync requests when decline state hashes do not match.
- Fixed multiplayer rejoin flow so authoritative snapshots restore local discard control, stale started-state is cleared correctly, and UI state resets cleanly after match reinitialization.
- Fixed German localization for development card names and descriptions.
- Fixed build panel hitboxes by exposing explicit bounds for the panel header and build cards.
- Fixed AI interaction issues around dice reveal and road placement flow, reducing cases where the game appeared blocked while AI turns were resolving.
- Fixed multiplayer host validation for public Render relay addresses to catch common misconfiguration earlier.
