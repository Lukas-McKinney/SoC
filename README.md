# SoC

Raylib-based Settlers of Catan prototype with procedural board rendering, playable match flow, hotseat support, and single-player AI opponents.

## v0.4.0

Open **Settings** from the main menu or **Esc → Settings** during a match. Under **Volume**, drag a slider or click **Muted** to turn a channel on. Changes save automatically.

Press **F1** during play for more controls. Choose a tab, then press **F1** or **Esc** to save and close.

- **Display** cycles through Classic, Medieval, Winter, Desert and Fantasy boards. Set game text to 100%, 110% or 120%. Long labels shrink to fit. **Low effects** removes weather, several shadows and action effects. **Reduce motion** keeps setup, construction, card reveals and dice still while preserving action timing.
- **Audio** controls volume and mute separately for game sounds, ocean, forest and music. Only game sounds are on by default. See [audio and licensing](docs/audio.md).
- **Turn controls** keeps the shortcut, automatic roll, reminder and Reduce motion settings.

Follow the resource icons from producing tiles to player hands or score panels. **Backspace** skips current action effects without advancing the turn. Dice stay blank until the normal reveal time when motion is suppressed.

Match road patterns and the symbols on roads, settlements and cities to the player panels and hotseat handoff screen. Red uses a dot, blue a triangle, green a plus and black two bars. Specialized ports show a resource icon beside **2:1**. Generic ports show **3:1**.

## v0.3.0

Press **F5** to save a local game. Choose **Continue game** or press **F6** on the main menu for manual saves, autosaves and backups. See [local saves and recovery](docs/local-saves.md).

Press **F1** during play to change the Build, player trade, water trade and roll shortcuts. Click a shortcut and press a letter. If the letter is already assigned, the two shortcuts swap. The alternate keys **1**, **2**, **3** and **Enter** stay available. Press F1 or Esc to save and close.

After rolling, open **Player Trade** with **T**. Choose **Everyone** or one player, set quantities with a preset and check your projected hand. Recipients can accept, decline or edit the terms to counter. The proposer picks one response or cancels. In hotseat play, pass the device to each invited player and then back to the proposer.

Select resources under **My wish list** to share what you need. **History** shows everyone's wishes and the last eight completed exchanges, including bank trades. **Water Trade** (**W**) compares the rates available at your ports and previews the resulting hand.

Automatic rolls are off by default. When enabled, they wait one second and leave the roll to you if you can play a Knight. End-turn reminders appear after 20 seconds of inactivity when you can end your turn. Click a reminder to dismiss it for that turn, or disable reminders in F1.

Hover over a Build card for missing resources and over an invalid site for placement restrictions.

Scroll over the board to zoom, drag with the middle mouse button to pan, and press **Home** to reset. Hotseat games cover the board at handoffs. Click or press **Space** to reveal your turn. The game clears the previous player’s log and notifications.

Hover over a legal build site to preview it. Right-click to cancel an optional build. In local play, **Ctrl+Z** or **Cmd+Z** reverses your last road, settlement or city while the decision is still yours. A turn change, trade response, roll, card draw, steal, win or reload ends the undo window. Required setup and free-road placements still need to be completed.

Use `./settlers --balanced` for separated 6 and 8 tokens. Press F9 during local or hosted play to copy the layout, then use `./settlers --board v1-balanced-123` with that code. See [board layouts and the 1,000-seed comparison](docs/board-layouts.md).

## Current Status

This is a playable prototype, not a complete rules-perfect Catan clone.

Implemented already:

- Main menu with:
  - `Start Game` popup
  - theme toggle
  - player color selection
  - AI difficulty selection
- Two game modes:
  - local hotseat
  - one human vs three AI opponents
  - private network multiplayer (host + remote peers)
- Randomized setup start player and randomized snake-order setup based on that start player
- Randomized board generation:
  - terrain layout
  - dice numbers
  - development card deck order
- Full placement rules for:
  - roads
  - settlements
  - cities
- Setup flow:
  - settlement then road placement
  - reverse second setup round
  - starting resource gain from the second settlement
- Core turn flow:
  - roll dice
  - distribute resources (with bank shortage enforcement)
  - end turn
  - win at 10 victory points
- Robber / thief flow:
  - rolling a `7`
  - discard half when required
  - move thief
  - steal a random resource
  - privacy handoff UI for shared-screen discard/steal steps
- Maritime trading, including port-based trade rates
- Player-to-player trading UI
- Development cards:
  - buying from a shuffled deck
  - hidden victory point cards
  - timing lock on newly bought cards
  - one non-VP development card per turn
  - Knight
  - Road Building
  - Year of Plenty
  - Monopoly
- Award cards:
  - Largest Army
  - Longest Road
- AI opponents:
  - `Easy`, `Medium`, and `Hard`
  - build / robber / discard / development-card behavior
  - AI trade acceptance / rejection for player offers
  - configurable AI speed in settings
- Win / loss handling:
  - game-over screen
  - restart from overlay
  - back-to-menu from overlay
- UI / feedback work:
  - animated board intro
  - UI fade-in
  - button hover / press animation
  - development-card hand and draw animation
  - top-bar opponent VP display
  - public change notifications
  - centered status messages
  - tile highlights for production and thief position
- Rule validation suite for placement, setup rewards, production, development-card timing, Largest Army, and Longest Road

## Important Prototype Differences

These are intentional shortcuts or current prototype settings:

- The board setup is randomized freely; it does not try to reproduce the official balanced spiral layout
- The app is tuned for shared-screen play and prototype iteration, not hidden-information multiplayer polish

## Still Missing Or Incomplete

- Full hidden-hand hotseat support is still incomplete
  - some handoff screens exist
  - true private local multiplayer flow is not complete
- AI now exhaustively searches bounded deterministic play lines
  - robber sub-choices use fast post-resolution scoring so thief turns stay responsive
  - long-horizon strategy is still guided by state evaluation rather than a full-game solve

## Development Roadmap

See the [development roadmap](docs/development-roadmap.md) for proposed features, implementation steps and acceptance checks.

## Source Layout

For a quick map of the codebase, see [docs/source-layout.md](docs/source-layout.md).

Notable entrypoints:

- `src/soc.c` drives the app loop
- `src/renderer.c` owns board interaction and render primitives
- `src/renderer_ui.c` owns HUD/modal rendering entrypoints
- `src/game_logic.c` owns core rule execution
- `src/match_session.c` owns authority and multiplayer/session flow

## Build

### Windows

The `Makefile` supports the current Windows setup with Raylib installed at:

- `C:/raylib/w64devkit/x86_64-w64-mingw32/include`
- `C:/raylib/w64devkit/x86_64-w64-mingw32/lib`

Build the game:

```bash
make
```

This produces:

```bash
settlers.exe
```

Build the headless console version (for rule-heavy testing without UI):

```bash
make console
```

This produces:

```bash
soc_console.exe
```

Run it:

```powershell
.\soc_console.exe
```

This console target is currently intended as an internal QA/testing harness.
Friend-ready package scripts ship only the main game binary by default.

Inside the console app, type `help` to list all commands. Core flow:

- setup: `place settlement <tile> <corner>` then `place road <tile> <side>`
- play: `roll`, `buy ...`, `place ...`, `play ...`, `maritime ...`, `trade ...`, `end`
- robber/discard: `discard ...`, `move_thief ...`, `steal ...`

Hidden-information testing helpers in console mode:

- `private on|off` toggles whether non-active hands are redacted in `status`
- `view <player|current>` selects which player hand/details are revealed while private mode is on
- `hands` shows only the currently revealed player in private mode
- `hands all` prints all hands (debug/testing override)

If your Raylib install lives somewhere else, override the paths when invoking `make`:

```bash
make RAYLIB_INCLUDE=... RAYLIB_LIB=...
```

### macOS

Install the Apple command-line toolchain once:

```bash
xcode-select --install
```

Install Raylib, OpenSSL, and `pkg-config` with Homebrew:

```bash
brew install raylib openssl pkg-config
```

Build the game:

```bash
make
```

This produces:

```bash
./settlers
```

Build the headless console version:

```bash
make console
```

This produces:

```bash
./soc_console
```

The macOS build path uses `pkg-config` to discover Raylib and OpenSSL automatically. If your installs are not exposed through `pkg-config`, pass the flags explicitly:

```bash
make RAYLIB_CFLAGS="..." RAYLIB_LIBS="..." OPENSSL_CFLAGS="..." OPENSSL_LIBS="..."
```

## Share a multiplayer invitation

1. In **Multiplayer → Host**, enter the relay hostname and port. Host generates a room code automatically. Clear it for a direct LAN game.
2. Select **Open Lobby**, then **Copy Invite**. Share the invitation privately. An occupied room can cause the host to generate a replacement code.
3. In **Multiplayer → Join**, choose **Paste Invite** or press Ctrl+V. Check the endpoint and room before joining. Each human selects **Ready**, then the host selects **Start Match**.

Use matching v0.4.0 clients. See the [private room guide](docs/remote-play.md) for verified WSS, spectators, chat, automatic rejoining and host checkpoints.

## Internet Relay

If your friends are not on the same LAN, you can run the bundled relay server on a public machine or VPS and connect both game clients to it.

Build the relay server:

```bash
make relay-server
```

Run the relay server on the default port:

```bash
./soc_relay
```

### Render

Render can host the relay server as a free web service.

The repo now includes a `render.yaml` Blueprint that configures:

- a public `web` service
- `make relay-server` as the build command
- `./soc_relay` as the start command
- `/healthz` as the HTTP health check path

If you use the Blueprint flow in Render, those settings are applied automatically.

Use these settings:

- Build command: `make relay-server`
- Start command: `./soc_relay`

If you deploy Render as a Docker service instead, Render will build the repository `Dockerfile` and you should not also configure separate build/start commands for the relay.

Render will provide a `PORT` environment variable automatically, and the relay server uses it when present.

The Render endpoint is exposed over `wss://`, so the game client should use the relay mode against the Render hostname on port `443`.

Non-Windows builds use OpenSSL for secure relay transport. Make sure the game is built with the OpenSSL dependency available via `pkg-config` or explicit `OPENSSL_CFLAGS` / `OPENSSL_LIBS` overrides.

If you want to run multiple rooms, you only need one Render instance; each room is identified by its room code.

Launch the host through the relay:

```bash
./settlers --relay-host <relay-address> --room <code> --player red --remote-player blue --port 443
```

Launch the joiner through the same relay and room:

```bash
./settlers --relay-join <relay-address> --room <code> --player blue --remote-player red --port 443
```

Use the same room code on both sides. The relay server just forwards traffic; it does not need the game installed.

In the in-app `Multiplayer` popup, entering a room code enables relay mode. Both `Host` and `Join` can then use the `Relay Address` field for the Render hostname, and pasted `ws://` / `wss://` URLs are normalized automatically. The UI also defaults relay mode to port `443` unless you override it.

## Validation

Run the headless rules suite:

```bash
make rules-test
```

Run the test binary:

- Windows PowerShell: `.\rules_test.exe`
- macOS / Linux shell: `./rules_test`

The current suite covers:

- setup settlement distance rule
- road connectivity
- road blocking by opponent settlements
- second-setup starting resources
- dice payout and thief blocking
- development-card timing
- Largest Army threshold / transfer
- Longest Road threshold / tie retention / transfer / blocking
- city upgrade validation
- bank shortage enforcement for roll payout / maritime trade / Year of Plenty
- turn-state legality for buy/trade actions (post-roll and no pending thief/discard)
- robber steal weighting by card counts

Run `make layout-test` with a graphical display to check the HUD, theme contrast, grayscale player marks and input. Run `./layout_test preview` to capture screenshots. On Linux, `make save-test` also verifies the display and audio preferences in a temporary home directory.

## Share Build With Friends (Windows + macOS)

Release packages include Raylib.

### Linux package

Download the Linux x86-64 archive and checksum from [Releases](https://github.com/Lukas-McKinney/SoC/releases). Use a desktop with X11 or XWayland, OpenGL 3.3 and OpenSSL 3. For v0.4.0, run these commands from your downloads folder.

```bash
sha256sum -c SoC-v0.4.0-linux-x86_64.sha256.txt
tar -xzf SoC-v0.4.0-linux-x86_64.tar.gz
cd SoC-v0.4.0-linux-x86_64
./settlers
```

To build a package on Ubuntu, install `build-essential pkg-config libssl-dev curl` and run `make package-linux VERSION=dev`. The script downloads and verifies Raylib 5.5 and writes the archive and checksum to `dist/`.

### Windows package

Build and package:

```bash
make
make package-windows
```

Or run directly:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package_windows.ps1 -Version 0.1.0
```

Output:

- `dist/SoC-<version>-windows-x64.zip`
- `dist/SoC-<version>-windows-x64.sha256.txt`

### macOS package

Build and package (on macOS):

```bash
make
make package-macos
```

Or run directly:

```bash
bash scripts/package_macos.sh 0.1.0
```

Output:

- `dist/SoC-<version>-macos-<arch>.zip`
- `dist/SoC-<version>-macos-<arch>.sha256.txt`

The macOS packager bundles non-system `.dylib` dependencies (such as raylib) and rewrites loader paths so the zip is portable to machines without raylib installed.
The macOS zip now contains a signed `SoC.app` bundle with embedded frameworks to reduce repeated security prompts for individual dylibs.

### What your friend runs

Each zip includes:

- game executable (`settlers.exe` on Windows, `SoC.app` on macOS)
- quick-start script for host
- quick-start script for join
- `QUICKSTART.txt`

Notes:

- Use host LAN IP for remote machine joins, not `127.0.0.1`.
- Default port is `24680`.
- macOS first-run may require removing quarantine:
  - `xattr -dr com.apple.quarantine <folder>`
