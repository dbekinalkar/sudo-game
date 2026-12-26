# SUDO C++ development

See the [game framework design](../design/game/FRAMEWORK.md) for state ownership, player views, replay, and undo/redo.
See the [SUDO implementation design](../design/game/SUDO_DESIGN.md) for how the tabletop rules map to software components and delivery milestones.
Track the current implementation order in the [development TODO](TODO.md).

Use a C++20 compiler, CMake 3.23 or newer, Ninja, and Conan 2 (verified with 2.36). Run the commands below from `game/`. Create a default Conan profile once with `conan profile detect`, or use your existing profile.

## Build and test locally

If you use direnv and uv, run `direnv allow` at the repository root. The environment creates a local Python 3.12 virtual environment in `.venv/` and sources the native Conan build environment once Conan generates it.

```sh
conan install . -of build/native -pr:b default -pr:h default -s:h build_type=Debug -s:h compiler.cppstd=20 --build=missing
cmake --preset native-debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build --preset native-debug
ctest --preset native-debug --output-on-failure --no-tests=error
```

The native executable is `build/native/build/Debug/sudo_game` (`sudo_game.exe` on Windows). Add portable game logic to `sudo_game_core` and Catch2 tests to `tests/`. Keep `.hpp` files alongside their corresponding `.cpp` files. Keep platform code in the application target so the same core builds for native and web.

Under `src/`, use `factions/` for faction rules and setup, `decks/` for card definitions and effects, `maps/` for topology and landmarks, and `match/` for turns, movement, and combat. `persistence/` contains the record format and native storage. `terminal/` and `network/` contain the native interfaces and connected play.

For a standalone build, run:

```sh
cmake -S . -B build -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build
```

This writes `build/compile_commands.json`. Use the Conan preset above to provide Catch2 and run the tests.

## Play in the terminal

See the [terminal interface specification](../design/tui/TUI-DESIGN.html) for Grove-style SUDO mockups and captures of the current TUI.

Run `sudo_game setup` to configure a local match in the TUI. Enter `players 2`, `players 3`, or `players 4` to use the default factions, or assign factions in seat order with a command such as `factions gnu microsoft ibm virus`. The screen shows Reach and the recommendation for that player count. Use `deck base`, `deck extensions`, or `deck automation` before entering `start` to shuffle and deal. Enter `seat N` to switch views locally.

Use `sudo_game serve-setup PORT` to configure a hosted match. Each connected player enters `ready` in the lobby. With `--record PATH`, the server restores the stored configuration and each player can reconnect using the same seat code.

Use `battle NODE DEFENDER_SEAT` when multiple opponents share a node. Use `target SEAT COMMAND` for actions such as IBM battle jobs, Virus Raid, Worm Aid, and targeted card effects. For example, `target 4 job 1 D2` sends IBM's battle job against seat 4.

Run `./build/native/build/Debug/sudo_game tui 42` for a standalone Standard match. The screen shows the Campus board, the current seat's recent log, hand, and available commands. Use `seat 1` and `seat 2` to change seats. Enter a command at the prompt or press Enter on an empty line to refresh. Use `view`, `log`, or `jobs` for the full details and press Enter again to return to the board.

For two players, start `sudo_game serve-standard 7777 42` on the same machine. In two other terminals, run `sudo_game connect-tui 7777`. Each terminal receives its own seat's view.

To replay the same seeded Standard victory across standalone and connected modes in both terminal interfaces, run `python3 tests/terminal_victory.py build/native/build/Debug/sudo_game` from `game/` after building with Conan.

## Line-based prototype CLI

The current two-seat rules deal three cards each from a seeded Base deck with Monopolies removed. On Campus, seat 1 starts with three processes and a Build Server at A1. Seat 2 starts with three processes and a Mainframe at D3. Each turn allows movement, battle, module compilation, one draw, and discards. End the turn with at most five cards in hand. Full faction setup and scoring actions are later milestones.

### Single terminal

```sh
./build/native/build/Debug/sudo_game local 42
```

Use `seat 1` and `seat 2` to switch views, `view` to list your hand and public counts, and `log` to read your seat's transcript. Use `draw`, `discard CARD_ID`, and `end` to play. Use `undo` and `redo` to navigate the match history. The shared terminal keeps its scrollback, so use separate terminals for private play.

Use `board` to see node suits, open links, processes, and services. With seed `42`, seat 1 goes first and can enter `move A1 A2 1`. You must have more processes and services combined than the other seat at either endpoint before moving. Moves use ordinary links and appear in both seats' logs. The same commands work in connected clients.

Use `battle NODE` when you have a process at a node with enemy pieces. In one terminal, switch seats to answer each prompt. The defender always enters `pass` or `interrupt CARD_ID`. If they play an Interrupt, the attacker gets the same choice to counter or pass. Hits remove processes before services, and removing an enemy service awards one point. Undo a response and submit it again to reproduce the same dice and losses. Use `log` to see the rolls and casualties.

Use `market` to see shared module stock and both seats' compiled modules. With seed `74`, seat 1 can enter `compile 7 A1` to compile GCC. Compiling uses a ready service for each cost icon, consumes one module from the market, discards the card, and awards points. A Mainframe scores one point per module. Services refresh at the start of their owner's turn.

### Microsoft and IBM Standard Setup

1. Run `./build/native/build/Debug/sudo_game standard 42`.
2. As seat 1, enter `setup-microsoft A1 A2 A1 B1` to choose the HQ, License Generator, Build Server, and Deployment Server locations in that order.
3. Enter `seat 2`, then `setup-ibm D3 compiler` to place IBM's Mainframe and choose its Operator.

Use `board` to see the garrison and starting structures. `view` shows the process reserves and IBM's Root jobs. The seed determines setup order. The two-client equivalent is `serve-standard PORT [SEED]`.

In Standard play, `end` advances from Init to Run, from Run to Sync, or from Sync to the next seat's Init. Sync scores IBM's Mainframe track and draws cards automatically. Use `discard CARD_ID` during Sync if your hand exceeds five cards. Microsoft can `march FROM TO COUNT [FROM TO COUNT]` to take up to two moves as one Run action, or `admin CARD_ID` to spend a Root card for one more action.

Microsoft places licenses at Init. During Run, use `issue CARD_ID NODE` to spend a matching card at a License Generator or `roll-out [NODE ...]` to recruit through Deployment Servers. Use `build license|server|update NODE [PAYMENT ...]` to build a License Generator, Build Server, or Deployment Server, respectively. List the source node of each license spent. At a System Restore prompt, use `restore CARD_ID` to spend a matching card and return the removed processes to HQ, or enter `pass`. Both seats see the prompt regardless of Microsoft's hand.

If the license supply cannot cover every License Generator at Init, enter `licenses NODE [NODE ...]` to allocate the remaining licenses before entering Run. List a node once per license it receives.

If battle hits leave a choice after process losses, the seat taking hits uses `casualties PIECE [PIECE ...]`. Use the labels on the prompt, such as `slot1`, `license`, or `hq`. Losing HQ ends Microsoft's ability to use System Restore. Removed licenses return to supply.

IBM uses `submit CARD_ID recruit|move|battle|build` in Init. If Cold Start is required, use `cold-start NODE` at one of the listed nodes. After any Run compilation, enter `end` to start jobs. Use `jobs` to see the columns and `job INDEX NODE` for Recruit, Battle, or Build. For Move, use `job INDEX FROM TO COUNT`. Indices start at 1 in the current column. If a job has no legal target, `job INDEX` triggers System ABEND. Use `operator NAME` to replace the retired Operator and enter Sync.

Persistent Base effects appear in the public play area after compilation. Use `use CARD_ID [NODE]` for supported effects. Packet Sniffer adds the inspected cards only to the inspecting seat's log.

Data Synchronization, Cron Job, and Process Migration have phase-start prompts. Use `use CARD_ID` for Data Synchronization, `use CARD_ID NODE` for Cron Job, and `use CARD_ID FROM TO COUNT` for Process Migration. Enter `end` at the prompt to pass the effect before the phase continues.

After the battle dice roll, use `effects CARD_ID [CARD_ID ...]` to activate the listed battle effects, or enter `pass`. If both seats qualify, the active seat first picks who responds using `effect-order 1` or `effect-order 2`.

Compute Failure, Data Corruption, and Network Outage remove enemy pieces from every node of the matching suit. If several System Restore responses are due, the active seat uses `restore-next NODE` to select the next affected node.

### GNU playtest

Use `tui-gnu 42` or `gnu 42` to start a Microsoft–GNU match. In connected play use `serve-gnu PORT [SEED]`. GNU enters `setup-gnu` to draw three Source cards into its Repo. During Init, use `distribute NODE SOURCE_ID ...` to spend matching Sources and place Adoption. During Run, use `commit CARD_ID` to move a card from hand to the Repo. The `view` command shows Source identities to GNU and the Repo count to Microsoft. Use `clean-install NODE SOURCE_ID SOURCE_ID` before Distribute in Init to establish a Distribution at an adopted node. During Run, use `train CARD_ID` to add a Maintainer and `compile CARD_ID NODE ...` to activate Adoption tokens. Each Maintainer enables one Sync action. Use `recruit NODE`, `organize NODE`, `move`, or `battle`, then enter `end` to draw. When Copyleft prompts, Microsoft enters `copyleft CARD_ID` or `copyleft reveal` if it has no matching card. GNU uses `trim-repo CARD_ID ...` when losing its last Distribution leaves more than five Source cards. Use `gnu-order` to select which simultaneous response goes first.

### Worm playtest

Use `tui-worm 42`, `worm 42`, or `serve-worm PORT [SEED]` to start with Microsoft and Worm. Worm enters `setup-worm thief|recycler|ranger F1..F7`. Use `hop NODE|REGION` during Init, then `worm-move NODE`, `scan`, or `subroutine INDEX score|draw` during Run. Use `view` for module indices and `market` for Subroutines. Enter `battle NODE` with a ready Exploit and use `worm-damage INDEX ...` when Worm takes hits. Use `aid INDEX CARD_ID [MODULE_ID]` to give a matching card and optionally take a compiled module. Thief uses `steal`, Recycler uses `discard-pile` and `salvage CARD_ID`, and Ranger uses `hideout [INDEX ...]`. Use `repair INDEX` to pay a Compiler to repair a module and `trim-worm INDEX ...` when the inventory exceeds capacity in Sync.

Choose `worm-pack base|att|worm|frontiers|all` in setup or pass `--worm-pack PACK` before a mode. Each expansion adds three profiles to the base choices. With `att` or `all`, enter `factions microsoft worm worm` to seat two Worms, or include `worm worm` in an Advanced draft pool. The draft calls the second card `worm-two`. Worms choose distinct profiles and share the Subroutine market and abandoned hosts. Only the acting player sees the module choices at a two-module host. Standard Setup keeps Dancing Bears and Worm mutually exclusive. AT&T permits both in an Advanced draft.

| Pack | Profile commands |
| --- | --- |
| AT&T | Vagrant uses `instigate ATTACKER DEFENDER`. Arbiter can be enlisted by the defender at the Protector prompt. Saboteur uses `brick`. |
| Worm | Adventurer uses `improvise SUBROUTINE score\|draw MODULE_INDEX COST_SLOT`. Jumper uses `jump NODE`. Ronin can choose Swift Strike after the roll. |
| Frontiers | Cheat uses `con SUBROUTINE score\|draw MODULE_INDEX MODULE_INDEX`. Gladiator uses `duel SEAT MODULE_INDEX`. Jailor uses `coerce CARD_ID MODULE_ID` before spending a matching card in place of a module. Enter `coerce` as a payment index for Aid or AT&T purchases. |

### Virus playtest

Use `tui-virus 42`, `virus 42`, or `serve-virus PORT [SEED]` for Microsoft and Virus. Use `setup-virus CORNER Compute|Storage|Network` to set the starting Target Suit. Discards and spent cards enter the public Virus Log until Virus's Init. Use `view` to inspect it. Virus spends Samples on `raid`, `convert`, or `replace` during Init. During Run, use `infect CARD_ID NODE`, `replicate CARD_ID NODE`, `virus-score CARD_ID`, or `store CARD_ID`. Revealed cards return at Sync. Compile with ready Infected Hosts that match the Target Suit before entering `end` to draw.

### AT&T playtest

In the `setup` or `serve-setup` lobby, choose `factions att aws` and `start`. Place four processes on backbone nodes, for example `setup-att B1 B1 B2 C1 1 2 3` on Campus. The final three numbers set the prices of Data, Transit, and Lease.

In Run, enter `att exchange NODE` to spend two Credits owned by the node's ruler. Other Run actions name the paying seat, for example `att move 1 B1 C1 1` or `att draw 2`. Use `att compile CARD_ID OWNER_SEAT:SUIT ...` to allocate Credits to uncovered spaces, such as `att compile 1 1:network`. Use `att sell` with the same payment to collect a process in Payments instead. Enter `att prices DATA TRANSIT LEASE` in Sync to change prices.

Customers can enter `buy-att data CARD_ID`, `buy-att transit`, or `buy-att lease` at the start of Init. Use `view` to see the public hand and Credit ownership. Enter `end` to close the offer early.

### AWS playtest

In interactive setup, use `factions aws virus` and `start`, then place AWS with `setup-aws CORNER`. The AWS turn shows Console, Managed Services, and Enable in order. Recruit with `aws-recruit`, deploy with `aws-connect CARD_ID NODE COUNT`, or build with `aws-build CARD_ID NODE data|billing`. Use `aws-transfer NODE COUNT in|out` to move through a Gateway.

Use `view` for the public Catalog. The commands panel lists enabled services and their arguments. For example, use `aws-service 1 build NODE CARD_ID data` for CloudFormation. Use `aws-enable SERVICE_INDEX CARD_ID ...` in Enable. In Sync, compile through Data and Billing Centers before entering `end` to draw.

### Botnet playtest

Choose `factions botnet aws` in the interactive lobby. Standard setup uses `setup-botnet COMPUTE_NODE STORAGE_NODE NETWORK_NODE`. In an Advanced draft, add `HOMELAND PAYLOAD` for the face-down starting token.

Use `botnet plant NODE ddos|lockout|blackmail|phishing` and `botnet swap NODE NODE` in Run. Advance through Init with `end` to compile, flip eligible Payloads with `botnet flip NODE`, and recruit with `botnet recruit CARD_ID`. For a Root payment, add the ordinary suit name. During Sync, enter `botnet overtime` to exchange the draw for one Run action. Other factions can use `probe NODE PAYLOAD CARD_ID` while they have pieces at a hidden Payload's node.

### AI Swarm playtest

Choose `factions swarm aws` in the interactive lobby. Place the Orchestrator and first GPU Cluster with `setup-swarm NODE`. In Init, the command panel lists the legal Objectives and any placement choices from Cascade. Enter `swarm objective INDEX` to select the turn's Objective.

Use `swarm compile keep|score CARD_ID NODE ...` to choose what happens to a compiled module. In Command, use `swarm build CARD_ID NODE`, `move`, or `swarm battle NODE [DEFENDER_SEAT]`. Use `swarm loot NODE [DEFENDER_SEAT]` when the defender has a compiled module, then `swarm take MODULE_INDEX` if you rule the site after battle. During Advance, `swarm advance NODE COUNT` moves the Orchestrator and the named number of ordinary processes. In Sync, use `swarm overload CARD_ID NODE` before ending the phase.

### Scale AI playtest

Choose `factions scale aws` in the interactive lobby and use `setup-scale HOME EDGE_NODE`. Use `view` to see Workflow columns, Starter Tasks, Sample IDs, Labeling Centers, and Training Sets. Sample types are visible from setup. Values appear when a sample is extracted or returned face up.

In Init, use `scale deploy NODE CENTER front|back`, `scale pack CENTER`, and `scale recruit NODE CARD_ID` in their respective steps. Enter `end` to advance between steps and Workflow columns. Workflow actions use the task's current index. For example, `scale extract 1 A2 4` resolves any required battle before extracting sample 4. Use `scale move TASK FROM TO COUNT [SAMPLE ...]` to carry samples, or `scale curate TASK NODE SAMPLE ...` to score matching samples.

Use `scale schedule CARD_ID COLUMN ...` to add cards or `scale shift FROM_COLUMN TASK TO_COLUMN` to move one card during Sync. The column names are `move`, `extract`, and `curate`. When an enemy removes a sample, use `scale bounty REGION` to return it off-grid.

### SpaceX playtest

Choose `factions spacex virus` in the interactive lobby. Use `setup-spacex NODE` at a backbone node. StarLink adds Orbital to the printed suit, and StarShield replaces it. In Init, compile at ground stations, then use `spacex reinforce` or `spacex reconnect [NODE ...]`.

In Run, choose `spacex deploy NODE`, move from eligible origins with `spacex move FROM COUNT`, then enter `spacex finish station|battle|pass`. Use `spacex escalate NODE` to place or flip a StarShield and reinforce all StarShield stations. In Sync, resolve the listed Retaliation battles, then optionally spend a matching card with `spacex uplink CARD_ID`.

Use `view` to inspect ground stations and the public Constellation. Enter `constellation` to take the next first draw from that pile if available, or `deck-draw` to use the deck. Other factions can submit `open-access NODE [CARD_ID]` to flip a StarShield where they have pieces.

### CrowdStrike playtest

Choose `factions crowdstrike spacex` in the interactive lobby. Use `setup-crowdstrike HOME POST` to place the two garrisons. In Init, reveal cards with `crowd move`, `crowd recruit`, `crowd battle`, and `crowd install`. The command panel gives the payment and target order.

In Sync, use `crowd review CARD_ID return` or choose the eligible Evict, Enforce, or Release action. Compile at Endpoints before Secure. Use `crowd secure [REMOVE_NODE ...]` to remove selected Endpoints and switch ruled Endpoints to Prevention. Audit and the final draw follow.

Other factions can use `exception NODE` to switch a Prevention Endpoint to Detection. CrowdStrike can answer with `crowd respond store`, `crowd respond COUNT`, or `crowd respond pass`. When CrowdStrike and Global Coverage both support a defense, the defender uses `support-losses CROWDSTRIKE_COUNT ORBITAL_COUNT` when prompted.

### Dancing Bears playtest

Choose `factions bears aws` in the interactive lobby. Place three different Cells with `setup-bears PROFILE REGION PROFILE REGION PROFILE REGION`. In Advanced Setup, choose three of the four dealt profiles shown in `view`.

Ready a Cell with `bears ready CELL_INDEX [REGION]`. Use `bears move NODE|REGION OPERATORS` to escort it, `bears battle [DEFENDER_SEAT]` to attack, or `bears compile CARD_ID NODE ...` to Acquire. Use `bears op ACTION ARSENAL_INDEX ...` to spend Arsenal modules. The commands panel shows choices for Capture, Disperse, and profile abilities when they occur.

After three Cells retire, Reset readies the profiles and modules. The eligible enemy can use `bears release NODE` to recover Assets from adjoining regions or `bears release pass`.

### Maps

Campus is the default. Prefix the play or server mode with `--map backbone` to use Backbone, for example `sudo_game --map backbone tui 42`. Enter numbered nodes on Backbone, such as `setup-microsoft 1 5 1 10` and `setup-ibm 3 compiler`. The seed fixes the four markers of each suit and the match record stores the map choice. Switchboard has a Shuttle. Use `shuttle FROM TO COUNT` to carry it on a move. On Firewall, use `open-link FROM TO CARD_ID` once during Run and score at Sync when you rule Relay. Partition keeps its Barrier and Bridge as separate movement links. For Outage, optionally select covered sites with `--map outage --outage 10 6 12`. The three choices are `10|11`, `6|8`, and `12|13`.

### Advanced Setup

Use `sudo_game --advanced tui 42` to draw five cards per seat with Standard faction placement. For an Advanced draft, enter `draft 2`, `draft 3`, or `draft 4` from interactive setup. A two-seat draft needs three eligible militants. An undersized two-seat pool falls back to Standard Setup. Optionally list the eligible factions, for example `draft 3 microsoft ibm gnu virus`. The draft proceeds in reverse turn order. Use `draft FACTION` to pick an unlocked card, then complete its placement before the next seat chooses.

After placement, each seat enters `keep CARD_ID CARD_ID CARD_ID`. The two returned cards stay private and are shuffled into the deck after every seat has chosen.

Use `--landmarks 1` or `--landmarks 2` to add optional landmarks before faction setup. On Firewall or Switchboard, add `--relocate-landmark` to include the printed Relay or Shuttle in that draw. In interactive setup, use `relocate-landmark yes`. The assigned seat uses `place-landmark NODE` before the first cards are dealt. Use `board` for landmark locations. Run actions include `black-market CARD_ID CARD_ID`, `network-hub CARD_ID`, and `peering-hub CARD_ID NODE`. At a Storage Hub prompt, enter `storage-hub` to place the offered processes or `pass`. If both seats have losses, the active seat first enters `storage-order 1` or `storage-order 2`.

Use `--deck extensions` or `--deck automation` before the mode, or choose the deck during interactive setup. For Zero-Day Exploit, Interrupt Handler, and Data Broker, enter `effect-cards EFFECT_ID CARD_ID ...` at the prompt. Peer-to-Peer Exchange uses `use CARD_ID` followed by `gift CARD_ID`.

Use `use CARD_ID FROM TO COUNT` for Remote Code Execution and Virtual LAN. Use `init-order CARD_ID` when several effects trigger at the start of Init. Select Speculative Execution from the public `effects` prompt during battle.

For Process Fork use `compile CARD_ID NODE NODE at DESTINATION`. For Package Theft use `compile CARD_ID NODE trade GIFT_ID TAKE_ID`. Find the opponent’s compiled card IDs with `view`.

Access Control List adds your tokens to node control. With Process Hijacking compiled, use `hijack EFFECT_ID PAYMENT_ID NODE` during Run to spend a matching card and replace an opposing process.

Use `worker EFFECT_ID PAYMENT_ID move FROM TO COUNT` or `worker EFFECT_ID PAYMENT_ID battle NODE` once per Worker in Run. Use the Worker’s ID for both IDs to spend the Worker itself.

At a Build Automation prompt, use `compile CARD_ID` without compilation nodes. For Process Fork and Package Theft, include the `at` or `trade` choice. If nothing can be compiled, enter `end` to reveal the hand and continue Init.

When Aggressive Execution prompts after a roll, use `aggressive return` or `aggressive PAYMENT_ID`. Append any other after-roll effect IDs to resolve them too.

If several effects trigger before the roll, the active seat enters `pre-roll CARD_ID`. Resolve Watchdog with `watchdog return` or `watchdog PAYMENT_ID`. Resolve Rapid Deployment with `deploy FROM TO COUNT` into the battle node, or enter `pass`.

As defender with Exception Handler compiled, enter `exception spend` to spend the effect or `exception PAYMENT_ID` to keep it by spending a matching hand card. The attacker can counter the one-hit interrupt.

Use `link-module EFFECT_ID MODULE_INDEX move FROM TO COUNT` or `link-module EFFECT_ID MODULE_INDEX battle NODE` once per Run. Find module indices and exhausted copies in `market`. Exhaustion persists at the end of the turn.

With three or four seats, use `take-monopoly CARD_ID PAYMENT_ID` during Run to take an available card, and `activate-monopoly CARD_ID` when eligible. In a four-seat match, Worm uses `activate-monopoly CARD_ID COALITION_SEAT` to share a victory with an eligible lowest-scoring seat. Use `claim-monopoly CARD_ID [activate]` when Privilege Claim prompts at the end of Sync. Two-seat setup removes the four Monopoly cards.

Crash Dumps holds removed processes from either seat that would otherwise return to supply. At the start of the card owner's Init, it scores one point per five held processes and releases all held processes.

At a Remote Orchestration prompt, use `orchestrate PAYMENT_ID NODE 1|2` to choose the attacker. The card returns to hand after the battle and its responses finish.

At the end of Init, Batch Processing uses `batch FROM TO COUNT`, `batch shuttle FROM TO COUNT`, or `batch worm NODE`. The battle at the destination resolves before Run. Batch Processing discards if either action is unavailable.

When Retry Attack prompts after a battle, enter `retry-attack` to return the card to hand and battle again at the same node, or enter `pass`.

After a move, enter `follow-up CARD_ID` to battle at the destination or `pipeline CARD_ID FROM TO COUNT` for an extra move to or from that destination. Worm uses `pipeline CARD_ID worm NODE`. Enter `pass` to skip the offered effects. The rest of a compound action resumes after the effects and their responses, provided the remaining action is still legal.

With an Abstraction compiled, prefix an eligible spend or reveal with `abstract EFFECT_ID CARD_ID SUIT COMMAND`. Use `Compute`, `Storage`, `Network`, or `Root` for the temporary suit. For example, `abstract 120 104 Storage interrupt 104` lets Compute Abstraction use a Compute Interrupt as Storage.

With `sudo` compiled, prefix an action with `sudo EFFECT_ID PAYMENT_ID NODE COMMAND` to treat a matching node with your pieces as ruled for that action. Enter the effect ID again as the payment to spend `sudo` itself. For example, `sudo 138 138 C1 move C1 D2 1` spends the effect to treat C1 as ruled for the move.

### Server and two clients

Use the native Conan build, which supplies Asio. Start the server in one terminal:

```sh
./build/native/build/Debug/sudo_game serve 7777 42
```

Run this in each of two other terminals:

```sh
./build/native/build/Debug/sudo_game connect 7777
```

The server listens on IPv4 loopback. The first two connections claim seats for the lifetime of the match. Each client receives only its own hand and log projection, and seat 1 has the history controls. Use `view` or `log` to refresh after the other seat acts. Restart the server for a new match or after a seat disconnects in this mode.

### Saved matches and reconnecting

Prefix a standalone or server command with `--record PATH`. Reuse the path to resume that match, including its seed, configuration, revision, and pending choices. Standalone matches keep undo and redo across restarts.

A recorded server prints two private seat codes. Enter your code when `connect` or `connect-tui` prompts. Keep the codes file beside the match record to preserve the seats across server restarts. Recorded servers disable connected undo and redo so a player cannot rewind the match after seeing a private result. Servers started without `--record` keep the original first-connection seats and host-seat undo policy. The server listens on loopback in either mode.

Run `python3 tests/persistent_match.py build/native/build/Debug/sudo_game` from `game/` to check local resume, reconnect, and server restart. Omitting the seed in either local or server mode chooses one automatically.

## Editor and formatting

The repository's `.clang-format` defines the style used by clangd and the standalone formatter. The native configure command above generates a compile database that includes the tests.

Before committing, run `clang-format -i` on every changed `.cpp` and `.hpp` file. For example, from `game/`:

```sh
clang-format -i src/decks/cards.cpp src/decks/cards.hpp
```

Verify formatting before staging the files.

```sh
find src tests -type f \( -name '*.cpp' -o -name '*.hpp' \) -exec clang-format --dry-run --Werror {} +
```

## Build for the browser

The WASM profile uses Conan to supply Emscripten. Have Python 3 on your path for the SDK and the local web server. Catch2 runs in the native build.

```sh
conan install . -of build/wasm -pr:b default -pr:h ./profiles/wasm --build=missing
cmake --preset wasm-release
cmake --build --preset wasm-release
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/wasm/build/Release
```

Open `http://127.0.0.1:8000/sudo_game.html`. The page loads the generated JavaScript and WebAssembly and prints `SUDO`.
