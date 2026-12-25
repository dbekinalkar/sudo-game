# SUDO supplements

## Landmarks

Use [Advanced Setup §A.5](ADVANCED_SETUP.md#law-108) and [Landmark rules §L](LAW.md#law-102). Outage installs three Hubs at their marked nodes at 5+ players independently of the optional landmark draw.

| Landmark | Setup | Table effect | Status |
| --- | --- | --- | --- |
| Relay Tower | Firewall defaults to its Relay node. As an optional landmark, place in a node adjacent to at least three nodes. | Score one point if you rule the Relay Node at the end of your Sync. | Law effect, draft optional placement |
| Shuttle | Switchboard defaults to node 1. For optional play, choose a node on the backbone. | Use [Shuttle travel](#shuttle-travel) on any map where the Shuttle is present. | Ready |
| Compute Hub | On Outage at 5+ players use node 13. As an optional landmark, place in a node without a landmark. | Adds Compute to its node even if the printed suit is covered. For movement, treat the Hub and every other Compute node as linked in both directions. Observe the normal rule requirement. | Ready |
| Storage Hub | On Outage at 5+ players use node 6. As an optional landmark, place in a node without a landmark. | Adds Storage to its node even if the printed suit is covered. When processes are removed in battle at another Storage node, their owner may place those processes at the Hub. | Ready |
| Network Hub | On Outage at 5+ players use node 11. As an optional landmark, place in a node without a landmark. | Adds Network to its node even if the printed suit is covered. Once in Run, you may spend a Network card to place one process at the Hub for every other Network node with your faction pieces. Then you must battle at the Hub if able. | Ready |
| Black Market | Place in an edge node with no landmark. | Once in Run, if you have a faction piece here, you may spend two cards matching this node to draw two cards. | Ready |
| Backup Server | Place in an edge node with no landmark. | At the end of your Sync, if you rule this node and have one or zero cards in hand, draw one card. | Ready |
| Build Cluster | Place in a node with at least two expansion slots and no landmark. | Once per turn, when you compile a module using at least one compilation piece at this node, score one extra point. | Ready |
| Peering Hub | Place in a node with no landmark that is adjacent to at least three nodes. | Once in Run, if you rule this node, you may spend a card to place one process in an adjacent node matching that card. | Ready |

### Shuttle travel

Once per turn, when moving from the Shuttle's node, you may take the Shuttle with your moving pieces. On Switchboard, choose any other Switchboard node. On other maps, choose a node one backbone span away. Ignore ordinary link requirements for this move. You must rule the origin or destination even if an ability would normally let you ignore rule. After moving, each player whose faction pieces moved with the Shuttle draws one card.

## Hirelings

[Law §H](LAW.md#law-101) covers control, timing and interactions. Use the die tables in [Components](COMPONENTS.md#dice-outcomes). The hireling card set is pending. This section lists the available data and the remaining cards.

| Hireling or group | Pieces | Promoted data | Demoted data |
| --- | --- | --- | --- |
| Open Source Crew (GNU) | 4 processes | Setup, hiring, defense and Init procedure below | Open |
| Patrol (Microsoft) | 12 processes | Open | Open |
| Mainframe Crew (IBM) | 5 processes | Open | Open |
| Rogue Agent / Freelancer (Worm and Dancing Bears) | 1 pawn | Open | Open |
| AT&T hireling pack | Courier, Signal Agitators, Link Blockers | Open | Open |
| Infrastructure hireling pack | Expedition, Spies, Protector, 3 Footholds | Open | Open |
| Compute and Data hireling pack | Carriers, Custodians, Band, 6 Caches | Open | Open |
| Frontiers hireling pack | Orbital, Sentinels, Proxies, Resource Sites, Orbital Beacons | Open | Open |

### Open Source Crew

- **Setup.** Roll the Open Source Crew die twice. For each result, place one Crew process at a node of the rolled suit.
- **When hired.** If the Crew has no processes on the Net, roll once and place one at a matching node.
- **Defense.** To battle the Crew, the attacker must discard a card matching the battle node.
- **Start of Init.** The controller rolls once. In a matching node, either place one Crew process or remove one Crew process and all enemy pieces from that node. Apply the general hireling scoring rule.

## Bots

Bot play is pending. Bot boards, difficulty and trait cards, map priorities, and bot setup and turn rules are still in development. [Advanced Setup](ADVANCED_SETUP.md#law-106) treats bots as an optional module.
