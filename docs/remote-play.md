# Private rooms in v0.3.0 development

Use the same game release on each machine. This release speaks protocol 6. Upgrade the standalone relay as well to enable room collision detection.

## Host and join

1. Set a display name in Settings. Open Multiplayer and choose Host. The game generates a six-character room code. Enter a relay hostname and port, then select Open Lobby. The next session remembers the last successful endpoint. For a direct game, clear the room code and select a listening port.
2. Copy the invitation **from the open lobby**. If the relay reports that a host already owns the code, the game tries up to four replacements. An invitation copied before opening could point to a different room.
3. On the other machine choose Join and Paste Invite, or press Ctrl+V. A relay invitation such as `soc://relay.example.com:443/ABC234` reveals the endpoint and room to its recipient. For LAN play, enter the host's LAN address and port and leave the room empty.
4. The host clicks a seat to change its role, or Shift-clicks a free color to move. Guests click a free color. Seat and AI difficulty changes clear ready votes. Fill every human slot or switch it to AI or Closed. Each human selects Ready. The host then selects Start Match.

The standalone relay supports one playing guest and an optional spectator. Direct hosts have three incoming connections shared between guests and spectators. For a relay spectator, the host presses F6 to open a second WebSocket pair. The viewer pastes the original invitation and toggles Player to Spectator before joining. F6 closes the spectator connection again.

## During play

| Control | Effect |
| --- | --- |
| F2 | Type a short chat message. Enter sends it and Escape cancels. The latest message appears in the room. |
| F3 | Mute or unmute incoming room chat and reactions locally. |
| F4 | Send a smile. |
| F5 | Give the first eligible offline seat to AI after 30 seconds. Repeat for more seats. |
| F7 | Save one host checkpoint. Finish any pending trade first. |
| F8 | Restore the manual host checkpoint in a new host lobby. |
| F10 | Restore the latest host autosave in a new host lobby. |
| Rematch | Vote on the victory screen. A unanimous human vote starts a fresh board with the same seats and names. |

Keep a disconnected guest's game running. It retries after 2.5, 5, 10 and then 20 seconds, up to 20 attempts. The original process holds a private random seat token. A fresh client with the invitation cannot claim that seat during play. The host cancels an interrupted offer and sends the current board including outstanding discard and robber decisions. The guest takes back an AI-controlled seat between actions. The game does not replay unacknowledged clicks. Automatic inactivity moves are disabled in network games.

If the host loses its relay connection, keep the host game running so it can reopen the same room. The relay forwards traffic and stores no game. If the host process exits, restart the same build under the same account, host on the original endpoint and room code, and press F10 in the lobby for the autosave or F8 for the manual checkpoint. Guests should keep their original clients open for automatic rejoining. Check that the host actually received the original code. A guest without its original token must wait for a new game or have the host use AI. Without a checkpoint, progress is lost when the host process exits.

The host saves committed changes beside the settings file in `.host.auto`. F7 writes a separate `.host` file. Wait for dice to settle and resolve trades before saving. A disconnected player must reclaim their old seat with the original token. Interrupted offers are canceled and must be proposed again. A new guest in the lobby with the wrong token blocks restoration, even if they chose the right color.

Keep host files private. They contain the board, hands, development deck, seat keys, board code and private dice and theft state. Use compatible builds on the same platform. Older v0.2.0 checkpoints lack the board code and private random stream, so F9 is unavailable and future random outcomes are generated afresh. Inactivity clocks and animations restart. See [local saves](local-saves.md) for hotseat and single-player recovery.

## Relay deployment

For a public room, use a domain you control and a trusted certificate. Point its DNS record at the TLS proxy. Run `PORT=24680 ./soc_relay` behind the proxy, keep the backend port private, and expose HTTPS on 443. For example, a Caddy site on the same host can forward WebSocket upgrades and the health check.

```caddyfile
relay.example.com {
    reverse_proxy 127.0.0.1:24680
}
```

Replace the example domain. Verify the deployment with `curl --fail https://relay.example.com/healthz` and two clients using the domain on port 443. The game verifies the certificate and hostname. Use plain WebSockets only on trusted local networks, for example `127.0.0.1` on port 24680. The menu uses the port to select TLS, so use 443 for public invitations.

The host checks each response against the offer ID, revision and both hands before completing a trade. Only invited players receive the offer. Each responder sees their own reply, and the proposer can compare all replies. The host processes all terms. Players share wish lists and the last eight completed deals. Declined and canceled offers stay out of history. Host checkpoints preserve the wish lists and history.

Invite trusted players. A room code controls discovery. It does not authenticate the host or encrypt traffic end to end. Playing peers receive the full simulation for local prediction and resynchronization. Spectators receive public board updates, lobby metadata, and room chat. Their connection never receives the match initializer, gameplay snapshots, trade proposals or action results.
