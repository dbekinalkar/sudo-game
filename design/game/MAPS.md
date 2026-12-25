# SUDO maps

**Map status:** All six layouts are specified. Map mechanics are in [Law §M](LAW.md#law-99).

### Diagram key

- **Nodes** are circles with their ID and suit. C means Compute, S means Storage, N means Network, and a question mark means to assign a suit at setup. Double rings mark corners. Squares mark Hubs in the Outage 5+ diagram.
- **Movement links** are solid dark lines. Follow them from node to node. Each diagram calls out special links.
- **Backbones** are dashed purple lines. A dark outline around a dashed span marks a pair with both a link and a backbone.
- **Off-grid regions** are shaded and labeled. Each region touches the nodes on its listed boundary and normally adjoins regions that share a boundary link.

The tables give expansion slots, host positions, and exact adjacency. Grid y increases down the page. Keep a score track from 0 to 30 beside the board.

Every node lists its total expansion slots including any R slot. For Advanced Setup on a variant map, shuffle 12 markers onto the 12 ordinary nodes. For Outage, skip covered sites at 1–4 players or Hub sites at 5+ players. Use each map’s host markings and Outage’s player-count table.

## Campus

Campus uses standard setup. It has 12 nodes, 18 ordinary links, and a separate four-span backbone. The backbone runs B1–B2–C1–C2–A3. It passes through off-grid regions without dividing them.

Opposite corners: A1–D3, D1–A3.

![Campus topology showing 12 nodes, irregular movement links, seven off-grid regions, and the backbone from B1 to A3](map-diagrams/campus.svg)

A1 has ordinary links to A2, B1 and B2. B1 and B2 share a backbone span. The four abandoned hosts go at B2, B3, C1 and D2.

### Nodes

| Node | X | Y | Printed suit | Slots | Host | Tags |
| --- | --- | --- | --- | --- | --- | --- |
| A1 | 0 | 0 | Compute | 1 | — | Edge, Corner |
| A2 | -1 | 3 | Storage | 2 | — | Edge |
| A3 | 0 | 6 | Network | 1 | — | Edge, Corner |
| B1 | 4 | 0 | Network | 2 | — | Edge |
| B2 | 4 | 2 | Network | 2 | R | — |
| B3 | 2 | 4 | Compute | 2 | R | — |
| B4 | 3 | 7 | Compute | 2 | — | Edge |
| C1 | 6 | 4 | Storage | 3 | R | — |
| C2 | 5 | 7 | Storage | 2 | — | Edge |
| D1 | 8 | 0 | Storage | 2 | — | Edge, Corner |
| D2 | 9 | 3 | Compute | 2 | R | Edge |
| D3 | 8 | 6 | Network | 1 | — | Edge, Corner |

### Links

| Pair | Initial state |
| --- | --- |
| A1–A2 | Open |
| A1–B1 | Open |
| A1–B2 | Open |
| A2–A3 | Open |
| A2–B3 | Open |
| A3–B3 | Open |
| A3–B4 | Open |
| B1–D1 | Open |
| B2–B3 | Open |
| B2–D1 | Open |
| B3–C1 | Open |
| B3–C2 | Open |
| B4–C2 | Open |
| C1–D2 | Open |
| C1–D3 | Open |
| C2–D3 | Open |
| D1–D2 | Open |
| D2–D3 | Open |

### Backbones

| Pair | Divides regions |
| --- | --- |
| B1–B2 | No |
| B2–C1 | No |
| C1–C2 | No |
| A3–C2 | No |

### Off-grid regions

| Region | Boundary in order |
| --- | --- |
| F1 | A1, B1, D1, B2 |
| F2 | A1, B2, B3, A2 |
| F3 | A2, B3, A3 |
| F4 | A3, B3, C2, B4 |
| F5 | B2, D1, D2, C1, B3 |
| F6 | B3, C1, D3, C2 |
| F7 | C1, D2, D3 |

## Backbone

Use [variant setup](ADVANCED_SETUP.md#law-104) to assign four markers of each suit to the 12 nodes. The four abandoned hosts go at 8, 9, 11 and 12.

Opposite corners: 1–3, 2–4.

![Backbone topology showing 12 numbered nodes with randomized suits, the ordinary movement links, and the continuous dividing backbone from 10 to 7](map-diagrams/backbone.svg)

Nodes **1, 10 and 4** run down the left edge. The purple backbone runs **10 → 11 → 12 → 7**. It divides off-grid regions into two sides. Each node marked with a question mark receives a shuffled suit marker. The solid link from 1 to 11 is included from node 11’s adjacency list.

### Nodes

| Node | X | Y | Printed suit | Slots | Host | Tags |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 0 | 0 | Randomized | 1 | — | Edge, Corner |
| 2 | 9 | 0 | Randomized | 1 | — | Edge, Corner |
| 3 | 9 | 8 | Randomized | 2 | — | Edge, Corner |
| 4 | 0 | 8 | Randomized | 2 | — | Edge, Corner |
| 5 | 3 | -1 | Randomized | 2 | — | Edge |
| 6 | 6 | -1 | Randomized | 2 | — | Edge |
| 7 | 9 | 4 | Randomized | 1 | — | Edge |
| 8 | 6 | 9 | Randomized | 2 | R | Edge |
| 9 | 3 | 9 | Randomized | 2 | R | Edge |
| 10 | 0 | 4 | Randomized | 1 | — | Edge |
| 11 | 3 | 5 | Randomized | 3 | R | — |
| 12 | 6 | 4 | Randomized | 3 | R | — |

### Links

| Pair | Initial state |
| --- | --- |
| 1–5 | Open |
| 1–10 | Open |
| 1–11 | Open |
| 2–6 | Open |
| 2–7 | Open |
| 2–12 | Open |
| 3–7 | Open |
| 3–8 | Open |
| 3–12 | Open |
| 4–9 | Open |
| 4–10 | Open |
| 4–11 | Open |
| 5–6 | Open |
| 8–9 | Open |
| 8–12 | Open |
| 9–11 | Open |

### Backbones

| Pair | Divides regions |
| --- | --- |
| 10–11 | Yes |
| 11–12 | Yes |
| 7–12 | Yes |

### Off-grid regions

| Region | Boundary in order |
| --- | --- |
| F1 | 1, 10, 11 |
| F2 | 10, 4, 11 |
| F3 | 4, 9, 11 |
| F4 | 11, 9, 8, 12 |
| F5 | 12, 8, 3 |
| F6 | 12, 3, 7 |
| F7 | 12, 7, 2 |
| F8 | 1, 11, 12, 2, 6, 5 |

## Switchboard

Set up the Shuttle at node 1. Nodes 10, 11, 1 and 12 touch the Switchboard. They share backbones, and only the shoreline spans bound off-grid regions.

Switchboard perimeter: 10, 11, 1, 12.

Opposite corners: 1–2, 3–4.

![SUDO Switchboard topology](map-diagrams/switchboard.svg)

### Nodes

| Node | X | Y | Printed suit | Slots | Host | Tags |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 8 | 9 | Randomized | 2 | — | Edge, Corner, Switchboard, Shuttle |
| 2 | 0 | 0 | Randomized | 1 | — | Edge, Corner |
| 3 | 0 | 8 | Randomized | 1 | — | Edge, Corner |
| 4 | 9 | 0 | Randomized | 1 | — | Edge, Corner |
| 5 | 10 | 4 | Randomized | 3 | R | Edge |
| 6 | 6 | 1 | Randomized | 2 | — | Edge |
| 7 | 3 | 0 | Randomized | 1 | — | Edge |
| 8 | -1 | 4 | Randomized | 1 | — | Edge |
| 9 | 5 | 10 | Randomized | 1 | — | Edge |
| 10 | 2 | 2 | Randomized | 3 | R | Switchboard |
| 11 | 6 | 4 | Randomized | 3 | R | Switchboard |
| 12 | 3 | 7 | Randomized | 3 | R | Switchboard |

### Links

| Pair | Initial state |
| --- | --- |
| 1–5 | Open |
| 1–9 | Open |
| 2–7 | Open |
| 2–8 | Open |
| 2–10 | Open |
| 3–8 | Open |
| 3–9 | Open |
| 3–12 | Open |
| 4–5 | Open |
| 4–6 | Open |
| 5–11 | Open |
| 6–7 | Open |
| 6–11 | Open |
| 7–10 | Open |
| 7–11 | Open |
| 8–10 | Open |
| 9–12 | Open |

### Backbones

| Pair | Divides regions |
| --- | --- |
| 1–10 | No |
| 1–11 | Yes |
| 1–12 | Yes |
| 10–11 | Yes |
| 10–12 | Yes |
| 11–12 | No |

### Off-grid regions

| Region | Boundary in order |
| --- | --- |
| F1 | 5, 1, 11 |
| F2 | 1, 9, 12 |
| F3 | 2, 7, 10 |
| F4 | 8, 2, 10 |
| F5 | 3, 8, 10, 12 |
| F6 | 9, 3, 12 |
| F7 | 4, 5, 11, 6 |
| F8 | 7, 6, 11 |
| F9 | 10, 7, 11 |

The shoreline regions are **F9 → F1 → F2 → F5 → F9** in cyclic order. Each is adjacent to its two neighbors in that cycle.

## Firewall

Put the Relay Tower at node 10. Mark all six links marked Closed. Use those links to bound regions. Open a marked link using [§M.4](LAW.md#law-248).

Opposite corners: 1–3, 2–4.

![SUDO Firewall topology](map-diagrams/firewall.svg)

### Nodes

| Node | X | Y | Printed suit | Slots | Host | Tags |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 0 | 0 | Randomized | 2 | — | Edge, Corner |
| 2 | 9 | 0 | Randomized | 2 | — | Edge, Corner |
| 3 | 9 | 10 | Randomized | 2 | — | Edge, Corner |
| 4 | 0 | 10 | Randomized | 2 | — | Edge, Corner |
| 5 | 6 | 0 | Randomized | 1 | — | Edge |
| 6 | 10 | 5 | Randomized | 1 | — | Edge |
| 7 | 5 | 11 | Randomized | 1 | — | Edge |
| 8 | -1 | 5 | Randomized | 1 | — | Edge |
| 9 | 3 | 3 | Randomized | 3 | R | Edge |
| 10 | 5 | 4 | Randomized | 2 | R | Relay |
| 11 | 7 | 7 | Randomized | 3 | R | — |
| 12 | 3 | 7 | Randomized | 3 | R | Edge |

### Links

| Pair | Initial state |
| --- | --- |
| 1–8 | Open |
| 1–9 | Open |
| 2–6 | Open |
| 2–11 | Open |
| 3–6 | Open |
| 3–11 | Open |
| 4–8 | Open |
| 4–12 | Open |
| 5–10 | Open |
| 5–11 | Open |
| 7–12 | Open |
| 9–10 | Open |
| 9–12 | Open |
| 10–11 | Open |
| 10–12 | Open |
| 2–5 | Closed |
| 3–7 | Closed |
| 5–9 | Closed |
| 6–11 | Closed |
| 8–9 | Closed |
| 11–12 | Closed |

### Backbones

| Pair | Divides regions |
| --- | --- |
| 2–10 | No |
| 4–10 | No |

### Off-grid regions

| Region | Boundary in order |
| --- | --- |
| F1 | 8, 1, 9 |
| F2 | 2, 6, 11 |
| F3 | 2, 11, 5 |
| F4 | 6, 3, 11 |
| F5 | 11, 3, 7, 12 |
| F6 | 4, 8, 9, 12 |
| F7 | 5, 10, 9 |
| F8 | 10, 5, 11 |
| F9 | 9, 10, 12 |
| F10 | 10, 11, 12 |

## Outage

At 1–4 players, choose one site per overlay color. A covered site becomes a junction. In the diagram, teal segments show the open arms and gray dashes show disabled arms. To determine movement, follow the open arms through covered sites until reaching an uncovered node. Disabled arms still bound off-grid regions. Covered sites cannot hold pieces or act as backbone endpoints.

At 5+ players, place Storage Hub at 6, Compute Hub at 13, and Network Hub at 11. All fifteen nodes and their ordinary links are in play. At either player count use the four abandoned-host slots from the setup table below.

Diagram example: 10, 6, 12.

Opposite corners: 1–3, 2–4.

**1–4 players, example with 10, 6 and 12 covered**

![Outage example showing three covered junctions and a disabled segment](map-diagrams/outage-covered.svg)

**5+ players**

![Outage showing all 15 nodes and the three Hubs](map-diagrams/outage-hubs.svg)

### Nodes

| Node | X | Y | Printed suit | Slots | Host | Tags |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 0 | 0 | Randomized | 1 | — | Edge, Corner |
| 2 | 9 | 0 | Randomized | 2 | — | Edge, Corner |
| 3 | 9 | 10 | Randomized | 1 | — | Edge, Corner |
| 4 | 0 | 10 | Randomized | 2 | — | Edge, Corner |
| 5 | 3 | 0 | Randomized | 1 | — | Edge |
| 6 | 6 | 0 | Hub or randomized | 2 | R3 | Edge, Storage Hub |
| 7 | 10 | 5 | Randomized | 1 | — | Edge |
| 8 | 6 | 10 | Randomized | 2 | R4 | Edge |
| 9 | 3 | 10 | Randomized | 2 | — | Edge |
| 10 | -1 | 5 | Randomized | 1 | — | Edge |
| 11 | 2 | 3 | Hub or randomized | 1 | — | Network Hub |
| 12 | 7 | 3 | Randomized | 2 | R1 | — |
| 13 | 7 | 6 | Hub or randomized | 2 | R2 | Compute Hub |
| 14 | 3 | 6 | Randomized | 3 | R | — |
| 15 | 4 | 3 | Randomized | 3 | R | — |

### Links

| Pair | Initial state |
| --- | --- |
| 1–5 | Open |
| 1–10 | Open |
| 1–11 | Open |
| 2–6 | Open |
| 2–7 | Open |
| 2–12 | Open |
| 3–7 | Open |
| 3–8 | Open |
| 3–13 | Open |
| 4–9 | Open |
| 4–10 | Open |
| 5–6 | Open |
| 5–15 | Open |
| 8–9 | Open |
| 9–14 | Open |
| 10–14 | Open |
| 11–14 | Open |
| 11–15 | Open |
| 12–13 | Open |
| 12–15 | Open |
| 13–14 | Open |

### Backbones

| Pair | Divides regions |
| --- | --- |
| 4–14 | No |
| 6–15 | No |
| 8–14 | No |
| 14–15 | No |

### Off-grid regions

| Region | Boundary in order |
| --- | --- |
| F1 | 1, 5, 15, 11 |
| F2 | 10, 1, 11, 14 |
| F3 | 6, 2, 12, 15, 5 |
| F4 | 2, 7, 3, 13, 12 |
| F5 | 3, 8, 9, 14, 13 |
| F6 | 9, 4, 10, 14 |
| F7 | 14, 11, 15, 12, 13 |

### Overlay sites

| Overlay | Covered node | Open arms lead to | Disabled arm leads to | New adjacent pairs |
| --- | --- | --- | --- | --- |
| Brown square | 10 | 1, 4 | 14 | 1–4 |
| Brown square | 11 | 1, 14 | 15 | 1–14 |
| Dark green circle | 6 | 2, 5 | — | 2–5 |
| Dark green circle | 8 | 3, 9 | — | 3–9 |
| Light green triangle | 12 | 2, 13, 15 | — | 2–13, 2–15, 13–15 |
| Light green triangle | 13 | 3, 12, 14 | — | 3–12, 3–14, 12–14 |

### Abandoned-host setup

The brown marker leaves numbered R slots visible.

| Dark green covered | Light green covered | Place hosts at |
| --- | --- | --- |
| 6 | 12 | 14, 15, 13 (R2), 8 (R4) |
| 6 | 13 | 14, 15, 12 (R1), 8 (R4) |
| 8 | 12 | 14, 15, 13 (R2), 6 (R3) |
| 8 | 13 | 14, 15, 12 (R1), 6 (R3) |
| None (5+) | None (5+) | 14, 15, 12 (R1), 13 (R2) |

## Partition

Both crossings are movement links. The Barrier (6–10) divides regions beneath it. The Bridge Link (7–9) leaves them joined. The path 11–12 passes under the Barrier. Paths 8–12 and 3–12 pass under the Bridge Link. The crossing points preserve the separate routes.

Barrier boundary: 6–10.

Opposite corners: 1–3, 2–4.

![SUDO Partition topology](map-diagrams/partition.svg)

### Nodes

| Node | X | Y | Printed suit | Slots | Host | Tags |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 0 | 0 | Randomized | 1 | — | Edge, Corner |
| 2 | 8 | 0 | Randomized | 2 | — | Edge, Corner |
| 3 | 8 | 10 | Randomized | 1 | — | Edge, Corner |
| 4 | 0 | 10 | Randomized | 1 | — | Edge, Corner |
| 5 | 4 | 0 | Randomized | 1 | — | Edge |
| 6 | 9 | 4 | Randomized | 2 | R | Edge |
| 7 | 9 | 7 | Randomized | 2 | — | Edge |
| 8 | 4 | 10 | Randomized | 2 | — | Edge |
| 9 | -1 | 7 | Randomized | 2 | R | Edge |
| 10 | -1 | 4 | Randomized | 2 | — | Edge |
| 11 | 4 | 2 | Randomized | 3 | R | — |
| 12 | 4 | 6 | Randomized | 3 | R | — |

### Links

| Pair | Initial state |
| --- | --- |
| 1–5 | Open |
| 1–10 | Open |
| 1–11 | Open |
| 2–5 | Open |
| 2–6 | Open |
| 3–7 | Open |
| 3–8 | Open |
| 3–12 | Open |
| 4–8 | Open |
| 4–9 | Open |
| 5–6 | Open |
| 5–11 | Open |
| 6–7 | Open |
| 8–9 | Open |
| 8–12 | Open |
| 9–10 | Open |
| 11–12 | Open |
| 6–10 | Barrier |
| 7–9 | Bridge |

### Backbones

| Pair | Divides regions |
| --- | --- |
| 2–11 | No |
| 8–11 | No |
| 10–11 | No |

### Off-grid regions

| Region | Boundary in order |
| --- | --- |
| F1 | 1, 5, 11 |
| F2 | 10, 1, 11, X |
| F3 | 5, 2, 6 |
| F4 | 7, 3, 12, X, 6 |
| F5 | 3, 8, 12 |
| F6 | 8, 4, 9 |
| F7 | 5, 6, X, 11 |
| F8 | 8, 9, 10, X, 12 |

### Boundary points

| Point | X | Y | Meaning |
| --- | --- | --- | --- |
| X | 4 | 4 | Regional intersection under the Barrier. Movement uses the separate links in the link table. |
