# Saving a local game

During hotseat or single-player play, press **F5** to save. Wait for rolling dice to settle first. The game also autosaves after gameplay changes, starting with the first move. Starting a new game leaves the last autosave available until you make a move.

From the main menu, choose **Continue game** or press **F6**. Click a row or press its number. The picker shows the save date in local time, setup step or turn, current player, and human and AI counts.

| Key | Slot |
| --- | --- |
| 1 | Manual save |
| 2 | Autosave |
| 3 | Previous manual save |
| 4 | Previous autosave |

If a file is damaged, try its backup. F5 replaces the manual slot. Loading a backup leaves the other slots alone until you save or commit a move.

## What resumes

The save restores the current board, seat controls and difficulty, remaining deck, dice and theft random state, and Build menu preference. Setup roads, mandatory discards, thief choices and free roads resume where play stopped. A manual save also keeps a partial discard selection and the open player trade draft. Reveal the discard hand again before continuing. Autosaves capture committed game changes, so use F5 for edits to a draft.

The inactivity timer, elapsed match clock, game log, animations and AI planning restart. AI choices can differ when a search is repeated. The next dice or theft outcome is reproducible given the same state and actions. Local saves are private and contain hidden cards. Use the [host checkpoint procedure](remote-play.md) for network matches.

## Files and compatibility

The game appends `.save` and `.auto` to the settings file path, normally `~/.soc_settings.cfg` or `%APPDATA%\SoC.settings.cfg` on Windows. Backups add `.bak`. Keep files from trusted sources only. Version 2 saves wish lists, the last eight completed trades and pending hotseat offers with submitted responses. Compatible version 1 saves load with an empty trade history. The file embeds a native map snapshot and is intended for compatible builds on the same platform. The checksum detects accidental damage.

The network snapshot already stores the board, players, development deck, current phase, setup position, discard obligations, thief decisions, free roads and turn flags. It clears the local inactivity timestamp. The local wrapper adds the private random stream, turn number, timestamp, board generator settings, local seat and relevant UI choices. None of those additions change the multiplayer wire format.

The writer validates a temporary file before replacing a slot. Only readable, validated previous saves become backups. Loading checks the file size, version, checksum and state before modifying the session. Run `make save-test` on Linux to exercise recovery, failed replacement, truncated data, incompatible versions and the next random outcome.
