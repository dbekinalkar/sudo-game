# SUDO interface guidelines

SUDO should give players the equivalent of a board, a faction sheet, and the other players' visible pieces at the table. The web interface can go further by keeping the turn sequence in view, showing legal choices in place, and making each result easy to follow.

## Show the whole turn and the current step

Give each faction an ordered turn sheet with enough detail to plan ahead. Highlight the current phase, step, and any nested response. Show which steps are required, optional, conditional, or complete. For IBM, distinguish **Run → Compile** from **Run → Run Jobs → Battle → Defender responds**. Keep the active faction separate from the seat that must answer. Preview future rules while keeping future draws, dice, and private choices unknown.

Use wording that describes what the action does next. **Pass compile** advances IBM to its queue. **Finish Run** advances the turn to Sync. If a step has no legal action, show the reason the player is entitled to see and the control that advances play.

## Put explanations beside the choice

Show the effect, timing, cost, and target beside a card or action when they matter. Add optional flavor to establish identity. Put longer explanations behind an explicit info control that works with pointer and keyboard. Help should preserve the draft, stay out of the way until requested, and return focus when dismissed. At a choice such as IBM operator selection, show comparable fields together so a player can judge job assignments and abilities at a glance.

## Make the board readable as a game board

Give clearings enough space to show their suit, ruler, pieces, services, and landmark. Use a consistent symbol vocabulary with suit colors, distinct shapes, and readable names. Let the inspector expand the selected site. Its title, accent, and connection to the map should make the selection clear. Give focus, legal targets, and response sites their own cues.

Treat topology as a rule the picture must communicate. A visible line must lead to its actual endpoints, and a crossing must read as a crossing. Use curves, spacing, and route styles to preserve that distinction. Keep a keyboard-accessible node list with the same selections and actions.

## Make legal actions the path through the UI

Use the authoritative, revisioned view to supply the next choices in a draft. Let players pick a source, target, payment, and quantity from legal options and review their intended action. Recheck a draft after reconnect or a state change and keep selections that remain legal. Inspecting a rival, a card, or a help panel should leave the player's draft available.

## Show what changed

An accepted action should leave a visible result where it happened. Tie movement to its route, a build to its clearing, hits to the pieces removed, and points to the player who scored. Use motion briefly to direct attention. Pair it with a readable settled result and a log entry so players can recover the outcome after looking away. Offer the same information with reduced motion. On reconnect, restore current state and the unresolved step without animating old changes.

Sound is another way to notice the same result. Use short, distinct cues with comparable perceived loudness, a restrained default volume, and persistent mute and volume controls. Level-match the cues to a reference and listen to them together at a fixed volume. Check peak headroom separately, including when cues overlap. Keep every cue's meaning visible on screen.

## Keep public and private information distinct

Keep deployed pieces on the board. Give public information its own view for hand counts, visible abilities, faction tracks, and the module market. Keep the player's hand, private choices, and filtered log seat-scoped. Waiting states and visual effects must preserve the ambiguity of mandatory responses. Bystanders see who must act and where, with the same presentation whether the responder has an eligible Interrupt or only Pass.

## Review with an unfamiliar player

Use a complete desktop turn, a nested response, and a reconnect to review each change. Ask the player to point to what is happening, what comes next, which options are legal, and what changed after committing. Check the same flow with keyboard and reduced motion. Use a crowded map and observe it from several seats so clarity holds when board density and information access differ.
