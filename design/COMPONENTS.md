# SUDO components

[Law §C](LAW.md#law-2475) is the box inventory by pack. Use the tables below to pull pieces for a session and to represent states that matter at the table.

## Shared setup

| Piece | Quantity | Setup or state |
| --- | ---: | --- |
| Battle die | 2 | Fair D4s marked 0, 1, 2, 3. Independently roll both for battle. CrowdStrike Release rolls one. |
| Node suit marker | 12 | 4 Compute, 4 Storage, 4 Network. Cover the 12 ordinary nodes for variant setup. |
| Abandoned host | 4 in play | Use the R slots in Maps. Worm or AI Swarm setup stocks the hosts. Each set uses 1 RAM, 1 Network Interface, 1 Compiler, and 1 Exploit. Use two sets if both Worms play. |
| Module market | 12 | 2 Network Interface, 2 RAM, 1 Debugger, 1 Compiler, 2 Exploit, 2 CPU and 2 Data Cache. Keep the R and S modules separate from the market. |
| Score track and markers | 1 track, 1 marker per player | Number spaces 0 through 30. All players start at 0. |
| Closed link marker | 6 | Begin on the six listed Firewall links. Removing one permanently reopens that link. |
| Outage marker | 3 | Light green, dark green and brown. On the three mapped sites at 1–4 players only. |
| Hireling score marker | 3 | Mark score spaces 4, 8 and 12. Flip after awarding the associated hireling. |
| Hireling Control marker | 12 per supplied set | Put on hireling cards according to the Control roll. |
| Bot priority marker | 12 per bot box | Placement and priority order require the bot rules. |

## Faction pieces

| Faction | Processes | Other play pieces |
| --- | ---: | --- |
| Microsoft | 25 | HQ, 8 Windows licenses, 6 License Servers, 6 Build Servers, 6 Windows Update services |
| IBM | 20 | 7 Mainframes, 4 System Operators, 2 System Jobs |
| GNU | 10 | 10 Adoption tokens, three Distributions (one per ordinary suit) |
| Worm | 0 | Pawn, relationship markers, 15 Subroutines, a chosen Profile, and the modules called for by setup |
| Virus | 25 | 15 Infected Hosts (5 per ordinary suit), a Target / Exposed suit marker, Log and Samples areas |
| AT&T | 15 | 9 Exchanges (3 per ordinary suit), 3 service price markers, card stand |
| AWS | 20 | 3 Gateways, 3 Data Centers, 3 Billing Centers, 9 Quotas (3 per tier), Private Cloud board, 9 Managed Services |
| Botnet | 15 | 8 Payloads (2 each of DDoS, Blackmail, Phishing and Lockout), 8 spares outside the live supply |
| AI Swarm | 20 | Orchestrator, 6 GPU Clusters, 5 Overload tokens, 8 Objectives, Overload die |
| Scale AI | 15 | 3 Labeling Centers, 12 Data Samples, 3 Starter Tasks |
| SpaceX | 20 | 12 double-sided ground stations, 14 Orbital cards, Constellation placard |
| CrowdStrike | 20 | 6 double-sided Endpoints, Reserves area |
| Dancing Bears | 10 Operators | 3 chosen Cells, 12 available Cell Profiles, 8 Persistence tokens |

SpaceX, CrowdStrike and Dancing Bears total **50 processes**.

## Information shown on pieces

| Piece | States or faces |
| --- | --- |
| Virus Target Suit | Ordinary suit selected on the board. Target and Exposed are the two marker sides. |
| Botnet Payload | Facedown shared symbol and face-up type. Keep spares out of the game. |
| SpaceX ground station | StarLink adds Orbital. StarShield covers the printed suit with Orbital. |
| CrowdStrike Endpoint | Detection and Prevention. |
| Scale AI Data Sample | Public type on the concealed-value side. Four of each type with values 1, 2, 3, 3. |
| Scale AI Labeling Center | Text / Image, Image / Audio or Audio / Text. |
| Dancing Bears Persistence | Ready or activated for compilation. |
| Module managed by Worm or Dancing Bears | Face-up and face-down readiness. Worm damage also has a separate board area. R and S mark separate setup supplies. |

## Dice outcomes

| Die or substitute | 1 | 2 | 3 | 4 | 5 | 6 | Usage |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Open Source Crew fair D6 | Compute | Compute | Storage | Storage | Network | Network | Promoted Open Source Crew only. |
| Control fair D6, leader or tied leader | 1 | 1 | 1 | 2 | 2 | 2 | Place that many Control markers. |
| Control fair D6, other player | 2 | 2 | 2 | 3 | 3 | 4 | Place that many Control markers. |
| Overload fair D3 | Compute | Storage | Network | — | — | — | Used in Cascade and Throughput. Each suit has a one-third chance. |

The battle die is a separate D4 and has one face each of 0, 1, 2 and 3. Physical Control die pip pairings remain open for component design.
