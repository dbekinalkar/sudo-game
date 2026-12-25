# Game Framework Design

## State and object ownership

The C++ core runs one authoritative simulation per match. Each player gets an owned, read-only projection of that simulation. The same core can run in a native process or compile to WebAssembly.

| Object | Owns or does |
| --- | --- |
| `MatchConfig` | Immutable setup inputs, including seats, scenario, rules and content versions, and the authority's seed and random stream version. |
| `MatchSession` | Owns the configuration and history. Serializes commands and history navigation, exposes player views, and tracks a revision that increases after every successful change. |
| `History` | Owns an initial frame, one frame per accepted command, and a cursor indicating the current frame. Each frame contains a complete `GameState` and the random generator position. Action frames also contain the accepted command and its resolved events. |
| `GameState` | Holds mutable domain facts such as turn and phase, board, player resources, ordered decks, hands, and pending decisions. Stores any revealed information the rules allow a player to consult later. |
| `Rules` | Creates the initial state, validates and resolves typed commands, and projects a state and its events for an authorized viewer. SUDO-specific state, command payloads, and visibility rules live together here. |
| `RandomStream` | Provides versioned, deterministic random draws to setup and command resolution. Its serializable position travels with each frame. |
| `PlayerView` | Contains only visible values, such as the public board, the viewer's own hand, opponents' hand sizes, and choices the viewer is allowed to make. It can be copied or serialized independently. |
| Game log | Resolves authoritative events from the current history prefix into a seat-specific transcript. A draw is public, its card face is private to the drawing seat, and a public discard shows the face to every seat. |
| `MatchRecord` | Versioned, authority-only save data containing setup inputs, accepted commands in order, and the history cursor. |

Use value types and stable IDs for game objects. Keep rendering, input, networking, and storage adapters outside `sudo_game_core`. Add framework headers and implementations side by side in `game/src/`. Start with concrete C++ types and extract shared interfaces when another ruleset needs them.

## Commands and history

The host derives the acting player from the current seat or authenticated session. Each request carries a typed command and the revision of the view it came from. The session rejects stale revisions, checks the actor against the current phase or pending decision, and runs the rules against a candidate frame. A rejected command leaves the state, random stream, cursor, and revision untouched.

The host uses `submit(actor, expected_revision, command)` for gameplay, `undo(expected_revision)` and `redo(expected_revision)` for history, and `view_for(viewer)` to read the current projection and revision. These operations run in order on the match's single writer.

An accepted command commits one frame containing its complete effect. For example, drawing the last card and reshuffling a discard pile if the rules require it occur in one frame. When the rules need a player choice partway through an action, the committed frame contains the pending decision. An answer is a separate command and receives its own frame.

| Operation | Result |
| --- | --- |
| **Undo** | Move the cursor back one frame and restore that frame's state and random position. The initial frame is the lower bound. |
| **Redo** | Move forward to the stored frame, preserving the original outcome. The latest frame is the upper bound. |
| **Act after undo** | Resolve against the restored state and random stream. Submitting the same command from the same frame produces the same outcome. On success, replace the redo tail with the new frame. A rejected command preserves the redo tail. |

Each successful undo or redo increments the session revision, so a request from an old view stays stale even if the cursor returns to the same frame. All accepted gameplay commands use this history path. In local play, the host controls history navigation. A future multiplayer host can apply a consent policy, since restoring an earlier state cannot erase information a player already saw.

`log_for(viewer)` projects the events from setup through the current cursor. Undo hides events after that cursor, redo restores them, and a successful new branch drops the old redo events. Rejected requests leave the transcript unchanged. Clients request their assigned seat's transcript from the host.

When the rules offer a response from a private hand, open the response window regardless of eligibility. Public views show the responding seat and window. That seat explicitly plays a legal card or passes. Repeating a compound action from the same frame with the same responses reproduces its results.

## Deterministic setup and replay

- **Treat the seed as one input.** Identical setup inputs, seed, rules and content version, and accepted commands must produce identical states. Player choices belong in the command list.
- **Specify the random stream.** Use a fixed-width generator with a versioned seed format, bounded sampling, and shuffle algorithm. Route every die roll, shuffle, and randomized setup choice through it. Give rule processing a stable order when it iterates over collections or assigns IDs.
- **Restore by replay.** Load the matching rules and content version, run setup from the seed, replay all accepted commands including the redo tail, then restore the saved cursor. Reject unsupported versions or invalid records before returning a session. In-memory snapshots make ordinary undo and redo independent of replay.

## Player views and the WebAssembly boundary

Project each response for its authorized viewer on the authority side. A draw updates the public hand count for everyone and reveals the card only to players entitled to see it. Build outgoing views, events, choices, and errors from explicitly allowed fields. Keep the full state, seed, private command payloads, and replay records in the authoritative process.

For local browser play, the WebAssembly instance can host the authority and return views for the active seat. For remote multiplayer with hidden information, run the authority on a trusted host and send each browser only its own projection. A player who controls the browser can inspect the memory of a local WebAssembly instance.

## First implementation and tests

1. Add the session, history, and random stream with a minimal card-draw ruleset. Verify identical setup and command sequences across native and WASM with fixed test vectors.
2. Add two player views and a draw command. Test that both see the hand count, only the owner sees the card, and projected events preserve the same visibility.
3. Test undo and redo across a random action and a pending decision. Verify that rejected or stale requests change nothing, redo restores the exact outcome, and a new accepted command after undo clears redo.
4. Round-trip a saved match with the cursor in the middle of its history. Verify the current views and redo outcomes after loading.
