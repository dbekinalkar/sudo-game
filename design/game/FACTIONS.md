# SUDO faction data

Use the linked Law sections for Standard Setup, actions and card effects. Unless noted, position 1 is the leftmost position on a track. A draw value is the number of extra cards on that position alone. Visible draw bonuses add together.

## Standard Setup and card index

| Faction | Standard Setup | Faction cards and off-board data |
| --- | --- | --- |
| Microsoft | [§6.3](LAW.md#law-441) | [Service roles](#microsoft-services) and tracks below |
| IBM | [§7.3](LAW.md#law-182) | 4 [System Operators](LAW.md#law-400) and 2 Root System Jobs. The Operator sets the starting queues. |
| GNU | [§8.3](LAW.md#law-339) | Adoption and Distribution tracks below |
| Worm | [§9.3](LAW.md#law-215) | 15 [Subroutines](#worm-subroutines), 12 [Worm Profiles](LAW.md#law-100), and the Trust track below. |
| Virus | [§10.3](LAW.md#law-305) | Infected Hosts track below |
| AT&T | [§11.3](LAW.md#law-519) | Exchange and Services tracks below |
| AWS | [§12.3](LAW.md#law-562) | 9 Managed Services. Tiers and reveal costs below, effects in [§12.5.2](LAW.md#law-581). |
| Botnet | [§13.3](LAW.md#law-602) | 8 live Payloads, 2 per type. Effects in [§13.7](LAW.md#law-623). |
| AI Swarm | [§14.3](LAW.md#law-485) | 8 [Objectives](LAW.md#law-489). Command and Capacity in [§14.2](LAW.md#law-484). |
| Scale AI | [§15.3](LAW.md#law-652) | 3 Starter Tasks and Labeling Center sides below |
| SpaceX | [§16.3](LAW.md#law-1972) | 14 [Orbital cards](DECKS.md). StarLink Sync draw goes 1, 2, 3 or 4 cards for 0–1, 2–3, 4–7 or 8–12 StarLink stations. |
| CrowdStrike | [§17.3](LAW.md#law-2007) | Endpoint draw and Audit values below |
| Dancing Bears | [§18.3](LAW.md#law-2039) | 12 [Cell Profiles](LAW.md#law-2169). Four Persistence slots hold 2 tokens each. |

## Microsoft services

| Service | What it does |
| --- | --- |
| License Generator | Produces one license token per generator in [Init](LAW.md#law-442). [Issue License](LAW.md#law-2218) can place an extra token. |
| Deployment Server | Places one process per server when you take [Roll Out](LAW.md#law-453) during Run. |
| Build Server | Activate to [compile cards](LAW.md#law-439) during Run. |

## Tracks and prices

| Faction | Track | Values in order | How to read |
| --- | --- | --- | --- |
| Microsoft | Build cost | 0, 1, 2, 3, 3, 4 | Applies separately to each of the three service tracks in §6.5.4. Position 1 starts empty. |
| Microsoft | License Generator points | 0, 1, 2, 3, 4, 5 | Score the newly uncovered value. |
| Microsoft | Build Server points | 0, 2, 2, 3, 4, 5 | Score the newly uncovered value. |
| Microsoft | Deployment Server points | 0, 1, 2, 3, 3, 4 | Score the newly uncovered value. |
| Microsoft | Deployment Server draw | 0, 0, 1, 0, 1, 0 | Add visible bonuses in Sync. |
| IBM | Mainframes points | 0, 1, 2, 3, 4, 4, 5 | Sync score is the rightmost visible value. If no slot is empty, score zero. |
| IBM | Mainframes draw | 0, 0, 1, 0, 0, 1, 0 | Add visible bonuses in Sync. |
| GNU | Adoption Source cost | 1, 1, 1, 2, 2, 2, 3, 3, 3, 3 | Applies to Distribute. Add the Proprietary Lock-in surcharge when it applies. |
| GNU | Adoption points | 0, 1, 1, 1, 2, 2, 3, 4, 4, 4 | Score the newly uncovered value when placing a token. |
| GNU | Distribution draw | 1, 1, 1 | One slot per suit. Each visible slot adds one draw. |
| Worm | Aid steps | 1, 2, 3 | Aid actions required in one turn for each Trust promotion, starting at Neutral. |
| Worm | Trust points | 0, 1, 2, 2 | Score the new position on promotion. Already Allied earns 2 points per Aid. |
| Virus | Infected Host points | 0, 2, 2, 3, 4 | Identical in each suit. Score the rightmost uncovered position, subject to §10.5.3. |
| Virus | Infected Host draw | 0, 1, 0, 0, 0 | Identical in each suit. Add visible bonuses in Sync. |
| AT&T | Services prices | 1, 2, 3, 4 | Choose a price independently for Data, Transit and Lease. |
| AT&T | Exchange points | 2, 2, 2 | One three-position track per suit. |
| AWS | Data Center recruitment | 1, 2, 2 | Add visible icons to the one process always placed in the Private Cloud each Init. |
| AWS | Billing Center draw | 1, 1, 1 | Add visible bonuses in Sync. |
| AWS | Tier 1 Quota points | 1, 1, 1 | Score on enabling a Tier 1 service. |
| AWS | Tier 2 Quota points | 2, 2, 2 | Score on enabling a Tier 2 service. |
| AWS | Tier 3 Quota points | 3, 3, 3 | Score on enabling a Tier 3 service. |
| AI Swarm | Model Rack | 1, 2, 2, 3, 4 | Command and Capacity each use the value at 0, 1, 2, 3 or 4 installed modules. |
| Scale AI | Labeling Center draw | 1, 1, 1 | Add visible bonuses in Sync. |
| CrowdStrike | Endpoint draw | 0, 1, 0, 1, 0, 1 | Count visible icons in Compile or Draw. The last Sync step separately draws one. |
| CrowdStrike | Audit points | 0, 1, 2, 2, 3, 4, 4 | Indexed by 0–6 Prevention Endpoints satisfying Audit. |

## AWS Managed Services

| Card | Tier | Cards to reveal |
| --- | --- | --- |
| CloudFormation | 1 | 2 |
| Security | 1 | 2 |
| Transit Gateway | 1 | 2 |
| ECS | 2 | 3 |
| AWS Marketplace | 2 | 3 |
| Lambda | 2 | 3 |
| Direct Connect | 3 | 4 |
| AWS Billing | 3 | 4 |
| EC2 | 3 | 4 |

## Worm Subroutines

Make one card per row. Each card requires two separate modules, including when both have the same name. The opening market starts with three face-up cards. [Run Subroutine](LAW.md#law-470) covers the action and rewards.

| Card | Suit | First module | Second module |
| --- | --- | --- | --- |
| Dispatch a Job | Compute | CPU | Network Interface |
| Raise Credits | Compute | CPU | Data Cache |
| Broadcast a Message | Compute | Scanner | CPU |
| Deliver a Payload | Compute | Network Interface | RAM |
| Repair a Server | Compute | Scanner | Compiler |
| Escort a Transfer | Storage | Network Interface | Network Interface |
| Purge Intruders | Storage | Exploit | Exploit |
| Defend a Host | Storage | Scanner | Debugger |
| Guard a Node | Storage | Scanner | Exploit |
| Deliver a Payload | Storage | Network Interface | RAM |
| Dispatch a Job | Network | CPU | Network Interface |
| Purge Intruders | Network | Exploit | Exploit |
| Defend a Host | Network | Scanner | Debugger |
| Broadcast a Message | Network | Scanner | CPU |
| Guard a Node | Network | Scanner | Exploit |

## Scale AI Workflow

Each Starter Task has one copy. Put the three cards in the listed columns at setup. They count as Root when matching a node and count toward the ten-card Workflow limit. Schedule can shift them like other Workflow cards. If one is discarded, set it aside for the rest of the game. [Scale AI setup](LAW.md#law-664)

| Card | Starting column | Suit |
| --- | --- | --- |
| Assign Worker | Move | Root |
| Queue Extraction | Battle then Extract | Root |
| Schedule Review | Move or Curate | Root |

Use one two-sided Labeling Center each for Text / Image, Image / Audio and Audio / Text. The Training Sets area has four columns with one slot per type in each column.

See [Advanced Setup cards](ADVANCED_SETUP.md#advanced-setup-cards) for faction draft setup.
