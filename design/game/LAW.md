<a id="contents"></a>

# Law of SUDO

Use the companion tables for [deck lists](DECKS.md), [map layouts](MAPS.md), [faction tracks and cards](FACTIONS.md), [component states and dice](COMPONENTS.md), and [optional modules](SUPPLEMENTS.md).

## Contents

- [1. Golden Rules](#law-91)
- [2. Key Concepts](#law-92)
- [3. Victory](#law-93)
- [4. Key Actions](#law-94)
- [5. Setup](#law-95)
- [6. Microsoft](#law-436)
- [7. IBM](#law-177)
- [8. GNU](#law-1232)
- [9. Worm](#law-210)
- [10. Virus](#law-300)
- [11. AT&T](#law-514)
- [12. AWS](#law-557)
- [13. Botnet](#law-597)
- [14. AI Swarm](#law-1233)
- [15. Scale AI](#law-648)
- [16. SpaceX](#law-1967)
- [17. CrowdStrike](#law-2002)
- [18. Dancing Bears](#law-2034)
- [A. Advanced Setup](ADVANCED_SETUP.md#law-97)
- [C. Components](#law-2475)
- [G. Glossary](#law-2534)
- [H. Hirelings](#law-101)
- [K. Dancing Bears Cell Profiles](#law-2169)
- [L. Landmarks](#law-102)
- [M. Maps](#law-99)
- [V. Worm Profiles](#law-100)

<a id="law-91"></a>

## 1. Golden Rules

This chapter gives answers to technical, detailed questions. You do not need to read it when first learning.

<a id="law-14"></a>

### 1.1 RULES CONFLICTS

<a id="law-77"></a>

1.1.1 **Precedence.**

If a card conflicts with the Law, follow the card. If the Learning to Play guide conflicts with the Law, follow the Law. If you can follow both a general rule and a faction or hireling rule, follow both; if you cannot, follow the faction or hireling rule.

<a id="law-78"></a>

1.1.2 **Use of CANNOT.**

The term CANNOT is absolute. It cannot be overridden unless explicitly instructed.

<a id="law-79"></a>

1.1.3 **Unclear Resolutions and Choices.**

Whenever it is unclear what order simultaneous effects should resolve in, or which player should make a decision, the player taking their turn chooses.

<a id="law-15"></a>

### 1.2 PUBLIC AND PRIVATE INFORMATION

<a id="law-80"></a>

1.2.1 **Hands.**

Players may only show or reveal cards in their hand if explicitly instructed, but the number of cards in their hand is public information. [AT&T](#law-514)

<a id="law-81"></a>

1.2.2 **Piles and the Deck.**

Face-up piles such as the Discard pile can be searched and inspected. The Deck cannot.

<a id="law-16"></a>

### 1.3 NEGOTIATION, DEALS, AND CONSENT

<a id="law-82"></a>

1.3.1 **Agreements.**

Players may discuss the game and make agreements, but they are non-binding.

<a id="law-83"></a>

1.3.2 **Cards.**

Players may only give cards to each other if explicitly instructed.

<a id="law-1958"></a>

1.3.3 **Consent.**

Actions never require consent.

<a id="law-17"></a>

### 1.4 GAME STRUCTURE

<a id="law-84"></a>

1.4.1 **Turn Structure.**

Each player's turn has three phases: Init, Run, and Sync. Anything that says "at start of" a phase happens before everything else in the phase, and anything that says "at end of" happens after everything else in the phase but before the start of the next phase, if any. After a player ends Sync, the next clockwise player begins their turn. Play continues until one player has won the game (3.1).
([3.1 - How to Win](#law-24))

<a id="law-85"></a>

1.4.2 **Interrupts.**

You cannot interrupt an action *(including a compound action such as Microsoft’s March)*, ability *(such as Botnet’s Probe)*, or persistent effect *(such as the Batch Processing card)* with another effect unless it explicitly allows it. *(For example, the Firewall card says it is used "In battle...")*.

<a id="law-1959"></a>

1.4.3 **End of Turn.**

Once a player begins the last step of their turn, they cannot take actions except those that specify "end of Sync" or "end of turn," such as hirelings (H).
([H - Hirelings](#law-101))

<a id="law-18"></a>

### 1.5 PIECES

<a id="law-86"></a>

1.5.1 **Limits.**

Pieces are limited by the contents of the game. Do not use proxy pieces if you run out.

<a id="law-87"></a>

1.5.2 **Starting Faction.**

Each player owns the faction they choose in setup (5) and the pieces listed on the back of its faction board except for modules. Generically, these are called FACTION PIECES or similar. Specifically, these are called [FACTION NAME] PIECES. *(For example, "your faction processes" and "processes of your faction" and "Microsoft processes" all refer to the orange Microsoft process pieces.)*
([5 - Setup](#law-95))

<a id="law-88"></a>

1.5.3 **Piece Ownership.**

The ownership of faction pieces cannot change. *(For example, Microsoft cannot use System Restore on leased AT&T processes or hirelings, since these are not Microsoft processes.)*

<a id="law-89"></a>

1.5.4 **Piece Manipulation.**

Pieces are placed and removed as defined in the Glossary (G.20, G.24). If you are prompted to place, take, or remove pieces but you cannot do so fully, you must place, take, or remove the maximum number possible. *(This does not let you avoid costs or prerequisites. You just cannot do less than the most you can.)* If multiple pieces are removed simultaneously and that would trigger effects, remove all pieces before triggering effects.
([G.20 - Place](#law-2554))
([G.24 - Remove](#law-2558))

<a id="law-90"></a>

1.5.5 **Use of FORCE.**

Some effects let you FORCE a player or their pieces to act. Resolve this exactly as if that player were choosing to do this, as limited by the effect. *(For example, if you force IBM to move processes, it benefits from Mainframe Priority.)*

<a id="law-1960"></a>

I

**Battle.**

When a player is forced to battle, they make all decisions within the battle itself.



<a id="law-92"></a>

## 2. Key Concepts

Terms are defined strictly in the Glossary (G).
([G - Glossary](#law-2534))

<a id="law-19"></a>

### 2.1 CARDS

Draw cards from the top of the shared Deck and discard them to the shared Discard pile. If the Deck is ever empty, shuffle the Discard pile immediately to form a new Deck. Each card has a SUIT: Root, Compute, Network, or Storage. Most cards also have an effect you can compile (4.1). [Virus](#law-300) [SpaceX](#law-1967)
([4.1 - compile](#law-47))

<a id="law-35"></a>

2.1.1 **Root Cards Are Wild.**

You can treat any Root card as a card of another suit, even if you must spend, take, or give multiple cards of the same suit. [Virus](#law-300) [CrowdStrike](#law-2002)

<a id="law-36"></a>

I

**Forced Effects.**

If you are prompted to discard or give cards of non-Root suits, you must treat your Root cards as a prompted suit.

<a id="law-37"></a>

II

**Reverse Substitution.**

If you are prompted to spend, discard, take, or give a Root card, you cannot substitute a card of another suit.

<a id="law-38"></a>

2.1.2 **Interrupt Cards.**

There are five INTERRUPT CARDS in the shared Deck: one Storage, one Network, one Compute, and two Root cards. They cannot be compiled. At the start of battle, only the defender may play one to deal immediate hits. The attacker may play one only to counter the defender's Interrupt (4.3.1). [SpaceX](#law-1967)
([4.3.1 - Step 1: Defender May Play an Interrupt.](#law-65))

<a id="law-39"></a>

2.1.3 **monopoly cards.**

There are four MONOPOLY CARDS matching the four suits. They cannot be compiled. You may play one to permanently change your victory condition (3.3). [SpaceX](#law-1967)
([3.3 - monopoly cards](#law-26))

<a id="law-1961"></a>

2.1.4 **Your Play Area.**

When you activate a monopoly card (3.3.1), compile persistent effects (4.1), or reveal cards (G.25), place these cards in your PLAY AREA near you. They are not in your hand and can only be spent, discarded, or otherwise used if explicitly instructed.
([3.3.1 - Activating.](#law-29))
([4.1 - compile](#law-47))
([G.25 - Reveal](#law-2559))

<a id="law-20"></a>

### 2.2 NODES AND LINKS

The map is called the Net. It consists of nodes connected by links.

<a id="law-40"></a>

2.2.1 **Adjacency.**

A node is adjacent to all other nodes linked to it by a link. [AWS](#law-557)

<a id="law-41"></a>

2.2.2 **Suit.**

Each node has a SUIT: Storage, Network, or Compute. [AWS](#law-557) [SpaceX](#law-1967)

If setup assigns a node a suit marker, treat that marker as its printed suit. A landmark or faction effect may add or cover a suit during play.

<a id="law-42"></a>

2.2.3 **Slots.**

Each node has a number of EXPANSION SLOTS *(white boxes)*. Whenever you place a service, it fills an open slot. You cannot place a service in a node with no open slots.

<a id="law-43"></a>

2.2.4 **abandoned hosts.**

Slots marked with a small "R" begin the game filled with ABANDONED HOSTS. abandoned hosts cannot be removed unless explicitly instructed *(such as by the Worm’s Scan action, 9.5.3)*.
([9.5.3 - Scan.](#law-468))

<a id="law-21"></a>

### 2.3 BACKBONES

Many nodes are linked by BACKBONES. *(backbones are not links, but can be treated as links if explicitly instructed. backbones do not divide nodes or off-grid regions.)* [AT&T](#law-514) [SpaceX](#law-1967)

<a id="law-22"></a>

### 2.4 OFF-GRID REGIONS

Areas on the map enclosed by printed links and nodes are called OFF-GRID REGIONS.

<a id="law-44"></a>

2.4.1 **Adjacency.**

An off-grid region is adjacent to all nodes that touch it without crossing a printed link, and it is adjacent to all off-grid regions that are separated by only one printed link.

<a id="law-23"></a>

### 2.5 RULE

A player RULES a node if they have more total processes and services in it than each other player. *(Tokens and pawns do not contribute to rule.)* If there is a tie between players in a node, no one rules it. [IBM](#law-177) [Worm](#law-210) [Virus](#law-300)



<a id="law-93"></a>

## 3. Victory

<a id="law-24"></a>

### 3.1 HOW TO WIN

The first player to reach 30 points immediately wins the game.

<a id="law-1962"></a>

3.1.1 **Ties.**

If multiple players reach 30 points simultaneously, the tied player closest in clockwise order to the current player wins. *(This includes the current player.)*

<a id="law-25"></a>

### 3.2 SCORING POINTS

Each faction has a unique way to score points, but any faction can score points as follows.

<a id="law-27"></a>

3.2.1 **Removing services and Tokens.**

Whenever you remove an enemy's service or token, you score one point.

<a id="law-28"></a>

3.2.2 **compilation modules.**

Whenever you compile a module (4.1), score the points listed on the card. [IBM](#law-177) [AI Swarm](#law-1233)
([4.1 - compile](#law-47))

<a id="law-26"></a>

### 3.3 MONOPOLY CARDS

The Deck has four monopoly cards, which let you win the game without scoring 30 points.

<a id="law-29"></a>

3.3.1 **Activating.**

During your Run, if you have at least 10 points, you may ACTIVATE a monopoly card in your hand by placing it in your play area. Remove your score marker from the score track. You can no longer score points. [Worm](#law-210)

<a id="law-30"></a>

I

**Storage, Network, or Compute monopoly.**

You win the game immediately if you rule three nodes of the suit matching the activated monopoly card at the start of your Init.

<a id="law-31"></a>

II

**Root monopoly.**

You win the game immediately if you rule two nodes in opposite corners at the start of your Init.

<a id="law-32"></a>

3.3.2 **Activated Cards.**

An activated monopoly card cannot be removed from your play area or replaced with a different one.

<a id="law-33"></a>

3.3.3 **Using monopoly cards.**

A monopoly card can be spent for its suit. Anytime a monopoly card would be placed in the Discard pile, instead place it near the map to show it is AVAILABLE to be taken. [Virus](#law-300)

<a id="law-34"></a>

3.3.4 **Taking Available Cards.**

During your Run, you can take an available monopoly card into your hand by spending a matching card. You cannot treat an available Root monopoly card as a non-Root suit.



<a id="law-94"></a>

## 4. Key Actions

<a id="law-47"></a>

### 4.1 COMPILE

You can COMPILE most cards from your hand to gain an immediate or persistent effect.

<a id="law-48"></a>

4.1.1 **Cost.**

To compile a card, you must ACTIVATE compilation pieces of the suits listed in the card's bottom-left corner. *(A faction's compilation piece is listed in its compilation section.)* A compilation piece's suit matches its node. Each compilation piece may be activated only once per turn. A three-color question mark means a compilation piece of any suit *(even Orbital)*. [Worm](#law-210) [AT&T](#law-514) [Virus](#law-300)

<a id="law-59"></a>

4.1.2 **Immediate Effects.**

When you compile an immediate effect *(paper box)*, resolve its effect and then discard the card. If it shows a module, take the corresponding module from the module supply on the map and place it in the compiled modules box on your faction board. If the card lists a module not in the module supply, the card cannot be compiled. [IBM](#law-177) [Worm](#law-210) [AI Swarm](#law-1233) [Dancing Bears](#law-2034)

<a id="law-60"></a>

4.1.3 **Persistent Effects.**

When you compile a persistent effect *(stone box)*, place it in your play area. You now have the effect described on the card.

<a id="law-61"></a>

4.1.4 **No Duplicates.**

You cannot compile a persistent effect if you have an identical one in your play area.

<a id="law-58"></a>

### 4.2 MOVE

When you MOVE, choose any number *(more than zero)* of your processes and pawns from one node and move them on a linking link (2.2) to one adjacent node.
([2.2 - nodes and links](#law-20))

<a id="law-62"></a>

4.2.1 **You Must Rule.**

To take a move, you must rule the origin node, destination node, or both. [Worm](#law-210) [AT&T](#law-514) [Botnet](#law-597) [SpaceX](#law-1967) [Dancing Bears](#law-2034)

<a id="law-63"></a>

4.2.2 **No Movement Limits.**

A given piece can be moved any number of times per turn. If you are prompted to take multiple moves, you may move the same or separate groups of processes.

<a id="law-64"></a>

### 4.3 BATTLE

When you BATTLE, choose a node with any number of your processes and pawns as the NODE OF BATTLE. You are the ATTACKER. Choose an enemy in the node of battle to be the DEFENDER.

<a id="law-65"></a>

4.3.1 **Step 1: Defender May Play an Interrupt.**

The defender may play one interrupt card matching the node of battle. If so, resolve 4.3.1.I and 4.3.1.II in order.
([4.3.1.I - Counter the Interrupt.](#law-67))
([4.3.1.II - Resolve the Interrupt.](#law-68))

<a id="law-67"></a>

I

**Counter the Interrupt.**

The attacker may counter the defender's Interrupt by playing one Interrupt card matching the battle node. If they do, both players discard their Interrupt cards and skip 4.3.1.II.
([4.3.1.II - Resolve the Interrupt.](#law-68))

<a id="law-68"></a>

II

**Resolve the Interrupt.**

The defender deals two hits immediately (4.3.6). Then, the defender discards the interrupt card. If no attacking processes or pawns remain, end the battle immediately.
([4.3.6 - Step 6: Deal Hits.](#law-73))

<a id="law-1963"></a>

4.3.2 **Step 2: Use Before-Roll Effects.**

Players may use effects that happen "before rolling" in battle. *(Attacker chooses order if both players have them.)*

<a id="law-66"></a>

4.3.3 **Step 3: Roll Dice.**

Roll both battle dice. Each is a four-sided die numbered 0, 1, 2, and 3. The attacker will deal hits equal to the higher roll, and the defender will deal hits equal to the lower roll. If the rolls are equal, attacker and defender will deal the same number of hits. *(The use of "will" here reflects that hits are counted and dealt later.)* [GNU](#law-1232)

<a id="law-69"></a>

I

**Maximum Rolled Hits.**

The maximum hits you can deal from rolling equals the number of your processes in the node of battle, whether you are the attacker or defender. [Worm](#law-210)

<a id="law-1964"></a>

4.3.4 **Step 4: Use After-Roll Battle Effects.**

Players may use effects that affect battle and do not specify "before rolling." *(Attacker chooses order if both players have them.)*

<a id="law-70"></a>

4.3.5 **Step 5: Count Hits.**

The attacker and defender count up the hits they each deal from their rolled hits (4.3.3) and battle effects (4.3.2, 4.3.4).
([4.3.2 - Step 2: Use Before-Roll Effects.](#law-1963))
([4.3.3 - Step 3: Roll Dice.](#law-66))
([4.3.4 - Step 4: Use After-Roll Battle Effects.](#law-1964))

<a id="law-71"></a>

I

**Extra Hits.**

Some effects deal EXTRA HITS, which are not limited by the number of processes in the node of battle.

<a id="law-72"></a>

II

**Defenseless.**

If the defender has no processes in the node of battle, the attacker deals an extra hit. [Worm](#law-210)

<a id="law-1965"></a>

III

**Ignored Hits.**

Some effects IGNORE hits, which subtracts them from the total count.

<a id="law-73"></a>

4.3.6 **Step 6: Deal Hits.**

Each hit that a side deals removes one piece of the other side from the node of battle. *(You score one point per enemy service or token removed.)* The side taking hits chooses the order in which their own pieces are removed, but all of their processes there must be removed before any of their services or tokens there can be removed; they also choose the order of any effects triggered by their pieces being removed.



<a id="law-95"></a>

## 5. Setup

If any players are new to the game, use the Standard Setup (5.1). If everyone has played and you want more variety, use the Advanced Setup (A). If you want to play with five or more factions that would start in corner nodes, you must use the Advanced Setup.
([5.1 - Standard Setup](#law-49))
([A - Advanced Setup](ADVANCED_SETUP.md#law-97))

<a id="law-49"></a>

### 5.1 STANDARD SETUP

<a id="law-50"></a>

5.1.1 **Step 1: Assign Factions and Starting Player.**

Assign one available faction to each player in any way. Determine the starting player and seating order randomly. Each player takes their chosen faction board and the pieces listed on its back. See the [faction list](FACTIONS.md) for availability.

<a id="law-51"></a>

5.1.2 **Step 2: Place Score Markers.**

Each player places their score marker on "0" on the score track.

<a id="law-52"></a>

5.1.3 **Step 3: Draw Starting Hands.**

If you are playing with two players, remove all four monopoly cards from the Deck. Shuffle the Deck. Each player draws three cards.

<a id="law-53"></a>

5.1.4 **Step 4: Place abandoned hosts.**

Place an abandoned host in each slot on the map marked with an "R" *(four in total)*.

<a id="law-54"></a>

5.1.5 **Step 5: Form module supply.**

Place these modules on the corresponding spaces of the module supply near the top of the map: 2 [Network Interface], 2 [RAM], 1 [Debugger], 1 [Compiler], 2 [Exploit], 2 [CPU], 2 [Data Cache].

<a id="law-55"></a>

5.1.6 **Step 6: Gather Other Pieces.**

Hand out the 16 faction overview cards as desired, and place the two battle dice near the map.

<a id="law-56"></a>

5.1.7 **Step 7: Set Up Factions.**

In setup order (A, B, C, etc.), each player follows their faction's setup instructions, listed in their rules section and on the back of their faction board.

<a id="law-setup-host-modules"></a>

**Stocking Abandoned Hosts.**

When a faction’s setup calls for stocking abandoned hosts, shuffle the four modules marked "R" and put one face down under each host. Each "R" set has one [RAM], one [Network Interface], one [Compiler], and one [Exploit]. In Standard Setup with two Worms, use both sets and put two under each host. If the hosts are already stocked, leave them as they are, except when adding the second set during the [Advanced Setup draft](ADVANCED_SETUP.md#law-advanced-host-modules).

<a id="law-57"></a>

### 5.2 REACH

To set up an interesting game, choose factions whose reach values add up to at least the total reach recommended for your player count. *(Adventurous players are welcome to use any faction mix with 17+ Reach.)*

<a id="law-2219"></a>

5.2.1 **Viable Reach Sums.**

| Players | Viable Reach |
| --- | --- |
| 2 | 17+ |
| 3 | 18+ |
| 4 | 21+ |
| 5 | 25+ |
| 6 | 28+ |

<a id="law-2220"></a>

5.2.2 **Faction Reach Values.**

| Faction | Reach |
| --- | --- |
| Microsoft | 10 |
| AI Swarm | 9 |
| Scale AI | 8 |
| AWS | 8 |
| SpaceX | 7 |
| IBM | 7 |
| Worm (first/second) | 5/2 |
| AT&T | 5 |
| Dancing Bears | 4 |
| CrowdStrike | 4 |
| GNU | 3 |
| Botnet | 3 |
| Virus | 2 |



<a id="law-436"></a>

## 6. Microsoft

<a id="law-437"></a>

### 6.1 OVERVIEW

Microsoft starts with a presence across most of the Net and expands its Windows platform by building services. License Generators produce Windows license tokens during Init. Deployment Servers recruit processes when Microsoft takes the Roll Out action during Run. Build Servers compile cards during Run. Microsoft reinvests its licensing revenue by spending licenses from connected nodes it rules. Each new service scores the points printed on its track.

<a id="law-438"></a>

### 6.2 FACTION RULES AND ABILITIES

<a id="law-439"></a>

6.2.1 **compilation.**

Microsoft compiles during Run by activating Build Servers.

<a id="law-445"></a>

6.2.2 **Microsoft HQ.**

Microsoft can place pieces in the node with the Microsoft HQ token, and other players cannot. *(Pieces may be moved into it. If the Microsoft HQ is removed, there is no way to place it on the map again.)*

<a id="law-446"></a>

6.2.3 **System Restore.**

Whenever any number of Microsoft processes are removed from a node, Microsoft may spend a card matching that node to place those processes in the node with the Microsoft HQ token instead of Microsoft’s supply.

<a id="law-440"></a>

### 6.3 FACTION SETUP

<a id="law-441"></a>

6.3.1 **Step 1: Gather processes and licenses.**

Form supplies of 25 processes and 8 license tokens.

<a id="law-447"></a>

6.3.2 **Step 2: Place Microsoft HQ.**

Place the Microsoft HQ token in any corner node. This is your starting node.

<a id="law-448"></a>

6.3.3 **Step 3: Garrison.**

Place a process in each node except the node in the diagonally opposite corner from the node with the Microsoft HQ token.

<a id="law-449"></a>

6.3.4 **Step 4: Place Starting services.**

Place 1 License Generator, 1 Build Server, and 1 Deployment Server. You may place them among the node with the Microsoft HQ token and any adjacent nodes, in any combination.

<a id="law-450"></a>

6.3.5 **Step 5: Fill services Tracks.**

Place your remaining 5 License Generators, 5 Build Servers, and 5 Deployment Servers on the respective services tracks from right to left. *(Leave the leftmost space of each track empty.)*

<a id="law-442"></a>

### 6.4 INIT

Place license tokens in each node with any number of License Generators, one license per License Generator there.

<a id="law-443"></a>

### 6.5 RUN

First, you may activate Build Servers to compile cards from your hand. Then, you may take up to three actions, plus one action per Root card you spend *(outside an action)*, in any order and number. Spending Root cards this way is called **Run as Administrator**.

<a id="law-451"></a>

6.5.1 **Battle.**

Initiate a battle.

<a id="law-452"></a>

6.5.2 **March.**

Take up to two moves.

<a id="law-453"></a>

6.5.3 **Roll Out.**

Place one process at each Deployment Server. You may take this action only once per turn.

<a id="law-454"></a>

6.5.4 **Build.**

Place a service.

<a id="law-455"></a>

I

**Choose node and service.**

Choose a node you rule. Choose whether you want to place a License Generator, Build Server, or Deployment Server. You will place the leftmost service of its type from your faction board. You must be able to pay its cost (6.5.4.II) and place it (6.5.4.III).
([6.5.4.II - Pay Cost.](#law-456))
([6.5.4.III - Place service and Score.](#law-457))

<a id="law-456"></a>

II

**Pay Cost.**

Find the chosen service's cost at the top of its column. Remove license tokens equal in number to the cost from the chosen node, any adjacent nodes you rule, or any nodes connected to the chosen node you rule through any number of nodes you rule.

<a id="law-457"></a>

III

**Place service and Score.**

Place the chosen service in the chosen node, and score the points listed on the space uncovered on your faction board.

<a id="law-2218"></a>

6.5.5 **Issue License.**

Spend a card matching the node of a License Generator to place a license token there.

<a id="law-444"></a>

### 6.6 SYNC

Draw one card, plus one card per uncovered draw bonus. Then, if you have more than five cards in your hand, discard cards of your choice until you have five.



<a id="law-177"></a>

## 7. IBM

<a id="law-178"></a>

### 7.1 OVERVIEW

IBM expands by keeping an increasingly demanding batch schedule running. Mainframes compile technologies and determine how many points IBM scores during Sync. IBM submits jobs during Init, then executes the queue during Run. The Job Queue is labeled JCL on the faction board. A single blocked job triggers System ABEND, cutting the Run short and forcing IBM to change System Operators.

<a id="law-179"></a>

### 7.2 FACTION RULES AND ABILITIES

<a id="law-180"></a>

7.2.1 **compilation.**

Before running its Job Queue during Run, IBM compiles by activating mainframes.

<a id="law-186"></a>

7.2.2 **Mainframe Priority.**

IBM rules a node when tied for most combined processes and services there, provided IBM has at least one piece there. [Virus](#law-300)

<a id="law-187"></a>

7.2.3 **Legacy Overhead.**

Whenever IBM compiles a module, it ignores the listed points and instead scores only one point. *(IBM can still score extra compilation points from effects such as Optimizing Compiler and [Build Cluster](SUPPLEMENTS.md#landmarks).)*

<a id="law-181"></a>

### 7.3 FACTION SETUP

<a id="law-182"></a>

7.3.1 **Step 1: Gather processes.**

Form a supply of 20 processes.

<a id="law-374"></a>

7.3.2 **Step 2: Place mainframe and Starting processes.**

Place 1 mainframe and 6 processes in a corner node that is not the starting corner node of another player and, if possible, is diagonally opposite from a starting corner node. This is your starting node.

<a id="law-375"></a>

7.3.3 **Step 3: Choose System Operator.**

Choose 1 of the 4 IBM System Operator cards and place it in your System Operator slot. Gather the remaining System Operators face up near you.

<a id="law-376"></a>

7.3.4 **Step 4: Tuck System Jobs.**

Tuck your 2 System Job cards, showing their suit, into the Job Queue columns above your faction board as listed on your System Operator.

<a id="law-377"></a>

7.3.5 **Step 5: Fill Mainframes Track.**

Place your 6 remaining mainframes on your Mainframes track from right to left.

<a id="law-183"></a>

### 7.4 INIT

Your Init has three steps in the following order.

<a id="law-378"></a>

7.4.1 **Request Job.**

If you have no cards in your hand, draw one card.

<a id="law-379"></a>

7.4.2 **Submit Jobs.**

You must add one or two cards to the Job Queue, revealing them from your hand and tucking them, but only one card added may be a Root card. You may add each card to any column, and each column can hold any number of cards.

<a id="law-380"></a>

7.4.3 **Cold Start.**

If you have no mainframes on the map, place a mainframe and three processes in a node with the fewest processes where all those pieces can be placed.

<a id="law-184"></a>

### 7.5 RUN

Your Run has two steps in the following order.

<a id="law-381"></a>

7.5.1 **compile.**

You may activate mainframes to compile cards from your hand.

<a id="law-382"></a>

7.5.2 **Run Jobs.**

You must run the jobs in the Job Queue, starting with the leftmost column and moving right. In each column, you must resolve all of its cards, but in any order. For each card, you must take the action listed for its column, as follows. If you cannot fully take an action, you immediately trigger System ABEND (7.7).
([7.7 - System ABEND](#law-383))

<a id="law-389"></a>

I

**Recruit.**

Place a process in any node with a mainframe whose suit matches the card suit.

<a id="law-390"></a>

II

**Move.**

Move from any node whose suit matches the card suit. *(You must move at least one process.)*

<a id="law-391"></a>

III

**Battle.**

Initiate a battle in any node whose suit matches the card suit.

<a id="law-392"></a>

IV

**Build.**

Place a mainframe in any node you rule whose suit matches the card suit and which has no mainframe.

<a id="law-185"></a>

### 7.6 SYNC

Your Sync has two steps in the following order.

<a id="law-393"></a>

7.6.1 **Score Points.**

Score the points listed on the rightmost empty space of your Mainframes track.

<a id="law-394"></a>

7.6.2 **Draw and Discard.**

Draw one card, plus one card per uncovered draw bonus. Then, if you have more than five cards in your hand, discard cards of your choice until you have five.

<a id="law-383"></a>

### 7.7 SYSTEM ABEND

If you cannot fully take an action in the Job Queue (7.5.2) for any reason, trigger System ABEND. You must complete the following steps in order.
([7.5.2 - Run Jobs.](#law-382))

<a id="law-395"></a>

7.7.1 **Step 1: Lose Points.**

Lose one point per Root card *(including System Jobs)* on the Job Queue.

<a id="law-396"></a>

7.7.2 **Step 2: Clear Queue.**

Discard all of the cards on the Job Queue except your System Jobs.

<a id="law-397"></a>

7.7.3 **Step 3: Change Operator.**

Flip your current System Operator face down and set it aside, choose a new System Operator from those face up, and place it on your faction board. Tuck your System Jobs into the Job Queue spaces listed on your new System Operator.

<a id="law-398"></a>

I

**Reset Operator Pool.**

If you must choose a new System Operator but none are face up, flip them all face up.

<a id="law-399"></a>

7.7.4 **Step 4: End Run.**

End Run and begin Sync.

<a id="law-400"></a>

### 7.8 System OperatorS REFERENCE

IBM has four System Operator cards.

<a id="law-403"></a>

7.8.1 **Compiler Operator.**

System Jobs begin on Recruit and Move. Whenever you compile, you ignore your Legacy Overhead special ability (7.2.3).
([7.2.3 - Legacy Overhead.](#law-187))

<a id="law-404"></a>

7.8.2 **Provisioning Operator.**

System Jobs begin on Recruit and Battle. Whenever you take a Recruit action, you must place two processes instead of one.

<a id="law-405"></a>

7.8.3 **Strike Operator.**

System Jobs begin on Move and Battle. In battle as attacker, you deal an extra hit.

<a id="law-406"></a>

7.8.4 **Salvage Operator.**

System Jobs begin on Move and Build. Whenever you remove at least one enemy service or token in battle, you score one extra point *(two in total, 3.2.1)*.
([3.2.1 - Removing services and Tokens.](#law-27))



<a id="law-1232"></a>

## 8. GNU

<a id="law-337"></a>

### 8.1 OVERVIEW

GNU spreads free software across the Net. Adoption tokens mark nodes running its AGPL-licensed software and can earn points when placed. GNU spends Source cards from its Repo to take the Distribute or Clean Install action. Clean Install establishes a Distribution. Distributions let GNU train Maintainers, who increase the number of actions it can take during Sync.

<a id="law-338"></a>

### 8.2 FACTION RULES AND ABILITIES

<a id="law-349"></a>

8.2.1 **compilation.**

The GNU compiles during Run by activating Adoption tokens.

<a id="law-350"></a>

8.2.2 **Community Defense.**

As defender in battle, the GNU will deal hits equal to the higher roll, and the attacker will deal hits equal to the lower roll.

<a id="law-351"></a>

8.2.3 **Repo.**

To take certain actions, GNU spends Source cards, which are the cards in its Repo. Source cards can only be spent for their suit and do not count against GNU's hand size. Source cards are face down, but GNU may inspect them at any time.

<a id="law-352"></a>

I

**Capacity.**

If the GNU has no distributions on the map, the Repo can only hold up to five cards. If the GNU would gain a Source card but the Repo cannot hold it, that card is discarded. If any distributions are on the map, the Repo can hold unlimited cards.

<a id="law-353"></a>

8.2.4 **Removing Distributions.**

Whenever a distribution is removed, the GNU must discard all Source cards matching the node of the distribution *(including root cards)* and remove half of their maintainers, rounded up. If the GNU has no more distributions on the map and has more than five Source cards, they must discard down to five Source cards.

<a id="law-354"></a>

8.2.5 **Adoption tokens.**

The GNU has 10 Adoption tokens.

<a id="law-355"></a>

I

**Placement Limits.**

A node can hold only one Adoption token.

<a id="law-356"></a>

II

**Terms.**

An ADOPTED NODE is one with an Adoption token. A NODE WITHOUT AN ADOPTION TOKEN is any other node.

<a id="law-357"></a>

8.2.6 **Copyleft.**

Whenever another player removes an Adoption token or moves any processes into an adopted node, they must add one card matching the affected node from their hand to the Repo. If they have no matching cards *(including no root cards)*, they must show their hand to the GNU, and then the GNU draws a card from the Deck and adds it to the Repo.

<a id="law-339"></a>

### 8.3 FACTION SETUP

<a id="law-358"></a>

8.3.1 **Step 1: Gather processes.**

Form a supply of 10 processes.

<a id="law-359"></a>

8.3.2 **Step 2: Place Distributions.**

Place 3 distributions on the respective spaces in your Distributions box.

<a id="law-360"></a>

8.3.3 **Step 3: Fill Adoption Track.**

Place 10 Adoption tokens on your Adoption track.

<a id="law-361"></a>

8.3.4 **Step 4: Gain Source cards.**

Draw 3 cards and place them face down in your Repo.

<a id="law-340"></a>

### 8.4 INIT

Your Init has two steps in the following order.

<a id="law-362"></a>

8.4.1 **Clean Install.**

Any number of times, you may take the Clean Install action, as follows.

<a id="law-363"></a>

I

**Step 1: Choose node.**

Choose an adopted node without a distribution that matches a distribution on your faction board.

<a id="law-364"></a>

II

**Step 2: Spend Source cards.**

Spend two Source cards matching the suit of the chosen node.

<a id="law-365"></a>

III

**Step 3: Resolve Effect.**

Remove all enemy pieces from the chosen node. Then, place the matching distribution there, and place processes there equal to the number of adopted nodes matching the distribution's printed suit. Finally, place one process in the Maintainers box. This process is now an MAINTAINER. *(Remember to score one point per token and service removed.)*

<a id="law-366"></a>

8.4.2 **Distribute.**

Any number of times, you may take the Distribute action, as follows.

<a id="law-367"></a>

I

**Step 1: Choose node.**

Choose a node without an Adoption token adjacent to an adopted node. If there are no adopted nodes, you may choose any node.

<a id="law-368"></a>

II

**Step 2: Spend Source cards.**

Spend Source cards matching the suit of the chosen node. The number of Source cards that must be spent is listed above the Adoption token.

<a id="law-369"></a>

a

**Proprietary Lock-in.**

You must spend another matching Source card if the target node has at least 3 processes of another player, including processes they are treating as their own for rule *(leased AT&T processes, hirelings, etc.)*.

<a id="law-370"></a>

III

**Step 3: Place and Score.**

Place an Adoption token in the chosen node. Score the points on the space uncovered on your faction board.

<a id="law-341"></a>

### 8.5 RUN

You may take the following actions in any order and number.

<a id="law-371"></a>

8.5.1 **compile.**

You may activate Adoption tokens to compile a card from your hand.

<a id="law-372"></a>

8.5.2 **Commit Code.**

Add a card from your hand to the Repo.

<a id="law-373"></a>

8.5.3 **Train.**

Spend a card whose suit matches the node of a distribution on the map to place a process in the Maintainers box. This process is now an MAINTAINER.

<a id="law-342"></a>

### 8.6 SYNC

Your Sync has two steps in the following order.

<a id="law-343"></a>

8.6.1 **Actions.**

You may take actions, as follows, up to your number of maintainers, in any order and number.

<a id="law-344"></a>

I

**Move.**

Take one move.

<a id="law-345"></a>

II

**Battle.**

Initiate a battle.

<a id="law-346"></a>

III

**Recruit.**

Place a process in any node with a distribution.

<a id="law-347"></a>

IV

**Organize.**

Remove one GNU process from a node without an Adoption token to place an Adoption token there, then score the points listed on the space uncovered on your faction board.

<a id="law-348"></a>

8.6.2 **Draw and Discard.**

Draw one card, plus one card per uncovered draw bonus. Then, if you have more than five cards in your hand, discard cards of your choice until you have five.



<a id="law-210"></a>

## 9. Worm

<a id="law-211"></a>

### 9.1 OVERVIEW

The Worm plays all sides of the conflict while going on subroutines to increase his renown throughout the Net. Each time the Worm improves his RELATIONSHIP with another faction, or removes a process belonging to a faction hostile toward him, he scores points. He can also complete SUBROUTINES to score points. To move and act effectively the Worm must manage his pack of MODULES, expanding his selection by scanning abandoned hosts and providing aid to other factions.

<a id="law-212"></a>

### 9.2 FACTION RULES AND ABILITIES

<a id="law-213"></a>

9.2.1 **compilation.**

The Worm can exhaust [Compiler] to activate its pawn as a compilation piece, ignoring the once-per-turn limit (4.1.1). If the Worm compiles a module, he may immediately take it, face up.
([4.1.1 - Cost.](#law-48))

<a id="law-219"></a>

9.2.2 **Lone Wanderer.**

The Worm pawn is not a process *(so he cannot rule a node or stop another player from ruling one)*. The Worm pawn cannot be removed from the map.

<a id="law-221"></a>

I

**Full Removal.**

Whenever an enemy player uses an effect that says it removes all enemy pieces from a node *(such as GNU’s Clean Install, Data Corruption, Botnet DDoS)* with the Worm, the Worm damages three modules.

<a id="law-220"></a>

9.2.3 **Nimble.**

The Worm can move regardless of who rules his origin or destination node (4.2.1).
([4.2.1 - You Must Rule.](#law-62))

<a id="law-222"></a>

9.2.4 **Defenseless.**

As defender in battle, the Worm is defenseless (4.3.5.II) if he has no undamaged [Exploit].
([4.3.5.II - Defenseless.](#law-72))

<a id="law-223"></a>

9.2.5 **modules.**

The Worm's capabilities depend on the modules he acquires. Instead of a compiled modules box, he has a module inventory and various module tracks. modules on the Worm's faction board can be face up or face down. The Worm EXHAUSTS face-up undamaged modules, flipping them face down, to take many actions.

<a id="law-224"></a>

I

**module Tracks.**

Whenever a [CPU], [Data Cache], or [RAM] is face up in your module inventory, place it in an empty matching track space if able. If a [CPU], [Data Cache], or [RAM] on a track is flipped face down, place it in your module inventory. Each track can only hold 3 modules of its type.

<a id="law-225"></a>

II

**The module inventory.**

When gained, [Network Interface], [Exploit], [Debugger], [Scanner], and [Compiler] are placed face up in the Worm's module inventory.

<a id="law-227"></a>

9.2.6 **Maximum Rolled Hits.**

In battle, the Worm's maximum rolled hits (4.3.3.I) equals his undamaged [Exploit], face up or face down, in his module inventory.
([4.3.3.I - Maximum Rolled Hits.](#law-69))

<a id="law-228"></a>

9.2.7 **Taking Hits.**

Whenever the Worm takes a hit (4.3.6), he must damage one undamaged module, moving it to his corrupted modules box. These modules are damaged. If no undamaged modules remain to damage, the Worm ignores any remaining hits.
([4.3.6 - Step 6: Deal Hits.](#law-73))

<a id="law-229"></a>

9.2.8 **monopoly cards and Coalitions.**

The Worm cannot activate a monopoly card for its normal victory condition (3.3.1). Instead, in games with four or more players, the Worm can activate a monopoly card to form a coalition with another player, placing his score marker on that player's faction board. *(The Worm no longer scores points.)* That player must have fewer points than each other player except the Worm forming the coalition, and that player cannot be in a coalition. If there is a tie for fewest points, he chooses one tied player. If the coalitioned player wins the game, the Worm also wins.
([3.3.1 - Activating.](#law-29))

<a id="law-230"></a>

9.2.9 **Trust.**

Your faction board shows a Trust chart, which has four spaces on the Allied track and one Hostile box. It holds a relationship marker for each non-Worm faction.

<a id="law-231"></a>

I

**Improving Trust.**

You can improve a relationship with a non-Hostile faction by taking the Aid action.

<a id="law-232"></a>

a

**Cost.**

Aid a non-Hostile faction the number of times listed between their current Allied space and their next Allied space during the same turn. *(A given Aid action counts toward only one improvement in relationship.)*

<a id="law-233"></a>

b

**Effect.**

Advance that faction's relationship marker one space right on the track. Score the points listed in the new space.

<a id="law-234"></a>

II

**Allied Status.**

If a relationship marker reaches the final space on the Allied track, you are now ALLIED with the faction shown by that relationship marker. *(Their processes trust you!)*

<a id="law-235"></a>

a

**Aiding Ally.**

Each time you Aid an Allied faction, score two points.

<a id="law-236"></a>

b

**Moving with Ally.**

When you move, you may force processes of one Allied faction to move along with your Worm pawn to your destination node. *(When you move alone, such as with the Jumper’s Jump action, you cannot move Allied processes.)*

<a id="law-237"></a>

c

**Attacking with Ally.**

At the start of battle as the attacker, you may treat the processes of one Allied faction in the node of battle as your own. The maximum hits you can roll equals the number of their processes there plus your total undamaged [Exploit]. You cannot treat Allied processes as your own when attacking the same Allied faction.

<a id="law-238"></a>

d

**Taking Hits with Ally.**

In a battle where you treat Allied processes as your own, you can take hits by removing them. However, if you take more hits by removing Allied processes than by damaging modules during the same battle, that Allied faction becomes Hostile (9.2.9.III) at the end of the battle. This rule overrides the condition for becoming Hostile in 9.2.9.III.
([9.2.9.III - Hostile Status.](#law-239))

<a id="law-239"></a>

III

**Hostile Status.**

If you remove a process of a non-Hostile faction, move their relationship marker to the Hostile box. This faction is now HOSTILE. Then, if this happened in battle during your turn, check for Notoriety scoring (9.2.9.IIIa).
([9.2.9.IIIa - Notoriety.](#law-240))

<a id="law-240"></a>

a

**Notoriety.**

Score one extra point for each piece of a Hostile faction you remove in battle during your turn, except the process that made the faction Hostile. *(Add this to points scored for enemy services and tokens.)*

<a id="law-241"></a>

b

**Moving into Hostile nodes.**

You must exhaust an extra [Network Interface] to move *(even if forced)* into a node with any processes of any Hostile faction.

<a id="law-242"></a>

c

**Aiding Hostile Factions.**

You cannot move a relationship marker out of the Hostile box by using Aid, but you can still Aid a Hostile faction to take compiled modules.

<a id="law-243"></a>

d

**Coalition with Hostile Faction.**

You can form a coalition (9.2.8) with a Hostile faction. If you do, move their relationship marker to the Neutral space.
([9.2.8 - monopoly cards and Coalitions.](#law-229))

<a id="law-1966"></a>

9.2.10 **Off-grid Movement.**

The Hop action (9.4.2) allows you to move in and out of off-grid regions. Other Move actions only let you move out of an off-grid region into an adjacent node, not into an off-grid region.
([9.4.2 - Hop.](#law-465))

<a id="law-214"></a>

### 9.3 FACTION SETUP

<a id="law-215"></a>

9.3.1 **Step 1: Choose Profile.**

Choose a profile and place it in your profile slot.

<a id="law-459"></a>

9.3.2 **Step 2: Place Pawn.**

Place your Worm pawn in any off-grid region.

<a id="law-460"></a>

9.3.3 **Step 3: Get subroutines.**

If the shared Subroutine market has not been set up, shuffle the 15 [Subroutine cards](FACTIONS.md#worm-subroutines) and deal three face up near the map. Both Worms use the same market if two are in play (9.7.2).

<a id="law-461"></a>

9.3.4 **Step 4: Populate abandoned hosts.**

Stock the abandoned hosts now if they are empty. See [Stocking Abandoned Hosts](#law-setup-host-modules).

<a id="law-462"></a>

9.3.5 **Step 5: Take Starting modules.**

Take the modules marked with an "S" listed on your profile. Place any listed [CPU], [Data Cache], and [RAM] modules face up on the respective tracks of your faction board. Place all other listed modules face up in your module inventory. Return any remaining "S" modules to the box.

<a id="law-463"></a>

9.3.6 **Step 6: Set Trust.**

Take a relationship marker for each non-Worm faction and place them all on the Neutral space of your Trust chart.

<a id="law-216"></a>

### 9.4 INIT

Your Init has two steps in the following order.

<a id="law-464"></a>

9.4.1 **Refresh.**

Flip two exhausted modules face up for each [CPU] face up on the Refresh track, not counting [CPU] that you flip face up in this step. Then flip up three more exhausted modules.

<a id="law-465"></a>

9.4.2 **Hop.**

You may move into an adjacent node or off-grid region without exhausting any [Network Interface], even for moving into a Hostile node (9.2.9.IIIb). This move ignores all effects that prevent movement out of a node *(such as Botnet’s Lockout)*.
([9.2.9.IIIb - Moving into Hostile nodes.](#law-241))

<a id="law-217"></a>

### 9.5 RUN

You can exhaust modules to take the following actions, in any order and number. *(If you exhaust a [Data Cache], [CPU], or [RAM] on a track, move it to the module inventory.)*

<a id="law-466"></a>

9.5.1 **Move.**

Exhaust one [Network Interface] to move *(plus [Network Interface] if the destination has Hostile processes)*. *(You cannot move into an off-grid region. If in an off-grid region, you may only move into an adjacent node.)*

<a id="law-467"></a>

9.5.2 **Battle.**

Exhaust one [Exploit] to initiate a battle. *(Check your relationship with the defender.)*

<a id="law-468"></a>

9.5.3 **Scan.**

Exhaust one [Scanner] to take one module under an abandoned host in your node, reveal it, and place it face up in your module inventory or on its respective track. If you take a module, score one point. If you remove the last module from an abandoned host, remove the abandoned host.

<a id="law-469"></a>

9.5.4 **Aid.**

Exhaust any one module and give a card matching your node to a player with faction pieces there *(even Hostile)*. If you do, you may take one module, if any, from their compiled modules box, and place it face up in your module inventory or on its matching track. *(Check your relationship with their faction.)*

<a id="law-470"></a>

9.5.5 **Run Subroutine.**

Choose a face-up Subroutine whose suit matches your node and exhaust its two listed modules. Place the card in your play area as a completed Subroutine. Then, you may either score one point per completed Subroutine of the same suit in your play area *(including this one)* or draw two cards from the Deck. Finally, if the Subroutine deck has cards left, draw one and place it face up in the market.

<a id="law-471"></a>

9.5.6 **Terminate.**

Exhaust one [Debugger] to remove an enemy process from your node. If that enemy has no processes there, you may instead remove one of their other faction pieces there. *(Check your relationship with that player's faction.)*

<a id="law-472"></a>

9.5.7 **Repair.**

Exhaust one [Compiler] to move one damaged module to the module inventory, keeping the module on its current side. *(Face-up [Data Cache], [CPU], and [RAM] immediately move to their tracks.)*

<a id="law-473"></a>

9.5.8 **compile.**

compile a card by exhausting one [Compiler] per compilation icon it has. Your node must match all of the card's compilation icons. If you compile a module, place it in your module inventory or its respective track (9.2.5).
([9.2.5 - modules.](#law-223))

<a id="law-474"></a>

9.5.9 **Special Action.**

Take the action listed on your profile by exhausting any modules it lists.

<a id="law-218"></a>

### 9.6 SYNC

Your Sync has four steps, as follows.

<a id="law-475"></a>

9.6.1 **Reboot.**

If you are in an off-grid region, move all damaged modules to your module inventory and flip them face up. *(Face-up [Data Cache], [CPU], and [RAM] immediately move to their tracks.)*

<a id="law-476"></a>

9.6.2 **Draw Cards.**

Draw one card, plus one card per [Data Cache] face up on the respective track.

<a id="law-477"></a>

9.6.3 **Discard Cards.**

If you have more than five cards in your hand, discard cards of your choice until you have five.

<a id="law-478"></a>

9.6.4 **Check module Capacity.**

If you have more modules total in your module inventory and corrupted modules box than your module limit—six plus two per [RAM] face up on the respective track—remove modules from your module inventory and corrupted modules box until you have modules equal to your module limit, and remove them from the game permanently.

<a id="law-479"></a>

### 9.7 PLAYING WITH TWO WORMS

If you have *The AT&T Expansion*, you can play a game with two Worms by following these rules.

<a id="law-480"></a>

9.7.1 **Setup.**

In Standard Setup, randomly determine which Worm sets up first. Stock the hosts with both sets of "R" modules during faction setup. During the Advanced Setup draft, update the host contents when the second Worm is chosen [§A.8.3.IV](ADVANCED_SETUP.md#law-advanced-host-modules).
([5.1 - Standard Setup](#law-49))

<a id="law-481"></a>

9.7.2 **Share subroutines.**

Either Worm may complete any of the three face-up subroutines. Do not add extra subroutine cards during setup.

<a id="law-482"></a>

9.7.3 **Taking modules from abandoned hosts.**

When a Worm scans an abandoned host with two modules, or AI Swarm resolves Cascade at an abandoned host (14.4.1) with two modules, that player may look at those modules and take one of their choice. *(By taking two Scan actions, the Worm could take both modules from one abandoned host.)* A player cannot take an "R" module if they have the same type of "R" module on their faction board. *(If the Worm scans but does not take a module, he does not score a point, but the [Scanner] is still exhausted.)*
([14.4.1 - Cascade.](#law-507))



<a id="law-300"></a>

## 10. Virus

<a id="law-301"></a>

### 10.1 OVERVIEW

Virus tracks what players spend and discard in the Log to determine its Target Suit. During Init, Virus can spend Samples to act in nodes matching that suit. It collects Samples when its processes are removed while defending in battle and can also store a Sample by revealing a Root card. During Run, Virus reveals cards to build its presence and score points from Infected Hosts. Infect places a host. Replicate places a process.

<a id="law-302"></a>

### 10.2 FACTION RULES AND ABILITIES

<a id="law-303"></a>

10.2.1 **compilation.**

The Virus compiles during Sync by activating infected hosts whose printed suit matches the Target Suit (10.4.1). Each activated host fulfills one compilation icon matching its node's current suit, regardless of the host's printed suit. This includes suits added by [Landmarks](SUPPLEMENTS.md#landmarks) or [SpaceX](#law-1967). [AT&T](#law-514)
([10.4.1 - Determine Target Suit.](#law-317))

<a id="law-309"></a>

10.2.2 **Root Cards.**

Root cards are not wild for Virus actions in 10.5.

<a id="law-310"></a>

10.2.3 **Collect Samples.**

Whenever a Virus process is removed while defending in battle, it is placed in the Samples box instead of the Virus's supply.

<a id="law-311"></a>

10.2.4 **System Lock.**

The Virus rules any nodes where they have any infected hosts. This overrides IBM’s Mainframe Priority (7.2.2).
([7.2.2 - Mainframe Priority.](#law-186))

<a id="law-312"></a>

10.2.5 **Host Loss.**

Whenever an infected host is removed, the Virus must discard a random card.

<a id="law-313"></a>

10.2.6 **Log.**

Whenever any card is spent or discarded *(even a monopoly card)*, place it in the Log instead of the Discard pile. [SpaceX](#law-1967)

<a id="law-304"></a>

### 10.3 FACTION SETUP

<a id="law-305"></a>

10.3.1 **Step 1: Gather processes.**

Form a supply of 25 processes.

<a id="law-314"></a>

10.3.2 **Step 2: Place processes.**

Place 4 processes and 1 infected host of matching printed suit in a corner node that is not the starting corner node of another player and, if possible, is diagonally opposite from a starting corner node. This is your starting node. Then place 1 process in each adjacent node.

<a id="law-315"></a>

10.3.3 **Step 3: Choose Target Suit.**

Place the Target Suit marker on any suit space in the Target Suit box. The suit of that space is the Target Suit.

<a id="law-316"></a>

10.3.4 **Step 4: Fill Infected Hosts Tracks.**

Place your 14 remaining infected hosts on the matching spaces of your Infected Hosts tracks from right to left.

<a id="law-306"></a>

### 10.4 INIT

Your Init has three steps in the following order.

<a id="law-317"></a>

10.4.1 **Determine Target Suit.**

Look at the cards in the Log, ignoring Root cards. If one suit has the most cards and it differs from the current Target Suit, move the marker to that suit with its Target side up. If the current Target Suit has the most cards or no suit has the most cards on its own, keep the marker on its current suit and show its Exposed side.

<a id="law-318"></a>

10.4.2 **Empty Log.**

Discard all of the cards in the Log to the Discard pile. *(monopoly cards become available to take.)*

<a id="law-319"></a>

10.4.3 **Spend Samples.**

You can spend Samples, returning them to your supply, to take the following actions in nodes matching the Target Suit, in any order and number. If the Target Suit is Exposed, each action costs one fewer Sample.

<a id="law-320"></a>

I

**Raid.**

Spend two Samples to initiate a battle in a node matching the Target Suit or to move *(at least one process)* from a node matching the Target Suit and then, if you wish, initiate a battle in the destination node.

<a id="law-321"></a>

II

**Convert.**

Spend two Samples to replace an enemy process from a node matching the Target Suit with a Virus process. *(To replace a piece, you must be able to remove the old piece and place the new piece.)*

<a id="law-322"></a>

III

**Replace.**

Spend three Samples to replace an enemy service from a node matching the Target Suit with an infected host of the Target Suit.

<a id="law-307"></a>

### 10.5 RUN

You may reveal any number of cards and perform one of the following actions per card revealed, in any order and number. *(Reveal cards from your hand into your play area. They cannot be used for any other purposes during Run.)*

<a id="law-323"></a>

10.5.1 **Infect.**

In a node you rule matching the revealed card, place an infected host whose printed suit matches the node suit.

<a id="law-324"></a>

10.5.2 **Replicate.**

In a node matching the revealed card, place a process.

<a id="law-325"></a>

10.5.3 **Score.**

Spend the same card you reveal *(placing it in the Log)* to score the points listed above the rightmost empty Infected Hosts space of the suit matching the revealed card. You cannot Score if no infected hosts of that suit are on the map. You may perform this only once per turn per suit.

<a id="law-326"></a>

10.5.4 **Store.**

Place a process in the Samples box. To take this action, you must reveal a Root card.

<a id="law-308"></a>

### 10.6 SYNC

Your Sync has three steps in the following order.

<a id="law-327"></a>

10.6.1 **Return Revealed Cards.**

Return all cards you revealed this turn to your hand.

<a id="law-328"></a>

10.6.2 **compile.**

You may compile by activating infected hosts whose printed suit matches the Target Suit.

<a id="law-329"></a>

10.6.3 **Draw and Discard.**

Draw one card, plus one card per uncovered draw bonus. Then, if you have more than five cards in your hand, discard cards of your choice until you have five.



<a id="law-514"></a>

## 11. AT&T

<a id="law-515"></a>

### 11.1 OVERVIEW

AT&T sells Data, Transit, and Lease to other factions. Their Payments become Credits when AT&T collects them into its Balance. AT&T scores by opening Exchanges, which let customers with faction pieces at those nodes buy more services. With an Exchange on the map, AT&T scores for the Credits already in its Balance before collecting new Payments.

<a id="law-516"></a>

### 11.2 FACTION RULES AND ABILITIES

<a id="law-517"></a>

11.2.1 **compilation.**

AT&T compiles during Run by committing Credits to empty spaces on the Exchanges tracks. *(AT&T has no compilation pieces.)*

<a id="law-526"></a>

11.2.2 **Long Lines.**

AT&T treats backbones as links and may move along a backbone fully linking an origin and destination node, ignoring the need for rule. *(AT&T can still move using links.)*

<a id="law-527"></a>

11.2.3 **Public Hand.**

AT&T places its hand face up above its faction board. *(If a random card is taken from AT&T, the cards are flipped face down, shuffled, drawn from, and then flipped face up.)*

<a id="law-528"></a>

11.2.4 **Credits.**

To take many actions, AT&T allocates and spends Credits, the processes in its Balance.

<a id="law-529"></a>

11.2.5 **Exchanges.**

AT&T scores points when it places Exchanges.

<a id="law-530"></a>

I

**Exchange Loss.**

Whenever an Exchange is removed, AT&T removes half its Credits, rounded up, and removes the Exchange from the game permanently.

<a id="law-531"></a>

11.2.6 **Buying Services.**

At the start of another player's Init, that player may buy AT&T services.

<a id="law-532"></a>

I

**Cost.**

The buyer must place processes from their supply into AT&T's Payments area equal in number to the cost of the service on the Services track.

<a id="law-533"></a>

II

**Number of Services.**

Each turn, a player may buy one service plus one per node with an Exchange and their faction pieces.

<a id="law-534"></a>

III

**Worm Payments.**

The Worm pays for services by exhausting modules—for each module he exhausts to do so, AT&T places one AT&T process in Payments.

<a id="law-535"></a>

11.2.7 **AT&T Services.**

AT&T offers three services.

<a id="law-536"></a>

I

**Data.**

The buyer takes any card from AT&T’s hand and adds it to their hand. *(The buyer may buy this service multiple times as long as they have access to enough Exchanges.)*

<a id="law-537"></a>

II

**Transit.**

The buyer treats backbones as links until the end of their turn.

<a id="law-538"></a>

III

**Lease.**

During Run and Sync of this turn, except when battling AT&T, the buyer treats AT&T processes as their own for rule and for battle. *(The buyer cannot move them, count them toward monopoly, or remove them except by taking hits. They are no longer enemy pieces, but they are still AT&T faction pieces, so they cannot be affected by abilities such as Microsoft’s System Restore or used in actions such as AWS’s Enable action.)*

<a id="law-539"></a>

a

**Taking Hits.**

The buyer must split hits, taking odd hits by removing owned *(not AT&T)* processes, if any, or owned services or tokens only if they have no processes *(including AT&T)* in the node of battle.

<a id="law-540"></a>

b

**Worm and Lease.**

The Worm cannot buy Lease. If leased AT&T processes are removed in a battle against the Worm, the Worm does not become Hostile with AT&T.

<a id="law-518"></a>

### 11.3 FACTION SETUP

<a id="law-519"></a>

11.3.1 **Step 1: Gather processes.**

Form a supply of 15 processes.

<a id="law-520"></a>

11.3.2 **Step 2: Place processes.**

Place 4 processes in any nodes touching the backbone.

<a id="law-521"></a>

11.3.3 **Step 3: Fill Exchanges Tracks.**

Place 9 Exchanges on the matching spaces of your Exchanges tracks.

<a id="law-541"></a>

11.3.4 **Step 4: Set Up Payments.**

Place 3 processes in your Payments.

<a id="law-542"></a>

11.3.5 **Step 5: Set Starting Prices.**

Place 1 service marker on any space of each of your Services tracks.

<a id="law-522"></a>

### 11.4 INIT

Your Init has three steps in the following order.

<a id="law-543"></a>

11.4.1 **Subsidy.**

If your Payments area is empty, place two processes in it.

<a id="law-544"></a>

11.4.2 **Revenue.**

If there are any Exchanges on the map, score one point per two Credits. *(Do not score for processes in Payments or Committed.)*

<a id="law-545"></a>

11.4.3 **Collect.**

Move all processes on your faction board to the Balance.

<a id="law-523"></a>

### 11.5 RUN

You can commit and consume Credits to take actions, as follows, in any order and number. When you commit a Credit, move the process to the Committed box. When you spend a Credit, return the process to its owner's supply.

<a id="law-546"></a>

11.5.1 **Move.**

Commit one Credit to take a move.

<a id="law-547"></a>

11.5.2 **Battle.**

Commit one Credit to initiate a battle.

<a id="law-548"></a>

11.5.3 **compile.**

Allocate Credits to compile a card from your hand. Instead of moving these processes to the Committed box, you must place them on empty spaces of the Exchanges tracks matching the suits listed on the compilation cost.

<a id="law-549"></a>

I

**Sell.**

You may ignore the listed benefit of compiling a card, discarding it, to place one AT&T process in Payments.

<a id="law-550"></a>

11.5.4 **Draw.**

Commit one Credit to draw a card.

<a id="law-551"></a>

11.5.5 **Recruit.**

Spend one Credit to place a process in any node with a backbone.

<a id="law-552"></a>

11.5.6 **Open Exchange.**

Spend two Credits to place an Exchange and a process.

<a id="law-553"></a>

I

**Choose node.**

Choose any node without an Exchange that is ruled by any player.

<a id="law-554"></a>

II

**Consume Credits.**

Spend two Credits of the player who rules the chosen node.

<a id="law-555"></a>

III

**Place and Score.**

Place the matching Exchange and one process in the chosen node. Score the points listed on the space uncovered on your faction board.

<a id="law-524"></a>

### 11.6 SYNC

Your Sync has two steps in the following order.

<a id="law-525"></a>

11.6.1 **Discard Cards.**

If you have more than five cards in your hand, discard cards of your choice until there are five.

<a id="law-556"></a>

11.6.2 **Set Prices.**

You may move each service marker to any space on its track, setting it to a new cost.



<a id="law-557"></a>

## 12. AWS

<a id="law-558"></a>

### 12.1 OVERVIEW

AWS stages processes in its Private Cloud and sends them onto the Net through Direct Connect Gateways, called Gateways in play. As its footprint grows, AWS can enable Managed Services to score points and gain new actions. Losing infrastructure can cause a Service Outage, taking an enabled service offline.

<a id="law-559"></a>

### 12.2 FACTION RULES AND ABILITIES

<a id="law-560"></a>

12.2.1 **compilation.**

AWS compiles during Sync by activating Data Centers and Billing Centers.

<a id="law-569"></a>

12.2.2 **Private Cloud.**

The Private Cloud is an unsuited node adjacent to each node with a Gateway token. Non-AWS pieces cannot be placed in or moved into the Private Cloud. AWS always rules the Private Cloud *(even with no pieces there)*.

<a id="law-570"></a>

12.2.3 **The Service Outage.**

Whenever any number of AWS services are removed, AWS returns its enabled Managed Service card of highest tier *(Tier 3, then Tier 2, then Tier 1)* to the Catalog, removes its Quota from the game permanently, then discards a random card. If AWS has multiple enabled cards of the highest tier, it chooses which to return.

<a id="law-571"></a>

12.2.4 **Gateways.**

AWS has three Gateway tokens. If AWS is prompted to place a Gateway but all three Gateways are on the map, AWS may first remove any Gateway from the map.

<a id="law-561"></a>

### 12.3 FACTION SETUP

<a id="law-562"></a>

12.3.1 **Step 1: Gather processes and Gateways.**

Form supplies of 20 processes and 3 Gateway tokens.

<a id="law-563"></a>

12.3.2 **Step 2: Prepare the Private Cloud.**

Place the Private Cloud board near the map.

<a id="law-564"></a>

12.3.3 **Step 3: Surface.**

Place 2 processes and 1 Gateway in a corner node that is not the starting corner node of another player and, if possible, is diagonally opposite from a starting corner node. This is your starting node. Then place 2 processes in each node adjacent to the chosen corner node, except the Private Cloud.

<a id="law-572"></a>

12.3.4 **Step 4: Fill Service Tracks.**

Place 3 Data Centers and 3 Billing Centers on your respective services spaces.

<a id="law-573"></a>

12.3.5 **Step 5: Collect Managed Services.**

Place 9 Managed Service cards face up in your Catalog.

<a id="law-574"></a>

12.3.6 **Step 6: Fill Quota Spaces.**

Place 9 Quotas on the spaces with points on your faction board.

<a id="law-565"></a>

### 12.4 INIT

Place one process, plus one process per process icon showing, in the Private Cloud.

<a id="law-566"></a>

### 12.5 RUN

Your Run has three steps in the following order.

<a id="law-575"></a>

12.5.1 **Console.**

You may take up to two actions in any order and number, as follows.

<a id="law-576"></a>

I

**Build.**

Reveal one card to place a Data Center or Billing Center in a matching node you rule.

<a id="law-577"></a>

II

**Recruit.**

Place one process in the Private Cloud.

<a id="law-578"></a>

III

**Move.**

Take a move.

<a id="law-579"></a>

IV

**Battle.**

Initiate a battle.

<a id="law-580"></a>

V

**Connect.**

Spend one card to place a Gateway token in a matching node without a Gateway token. Then, move up to four processes *(at least one)* from the Private Cloud to that node. *(If all three Gateways are on the map, you may remove a Gateway first.)*

<a id="law-581"></a>

12.5.2 **Managed Services.**

You may take the action of each enabled Managed Service once in any order.

<a id="law-582"></a>

I

**CloudFormation.**

Reveal any card to place a Data Center or Billing Center in any node *(matching or not)* you rule.

<a id="law-583"></a>

II

**Security.**

Initiate a battle.

<a id="law-584"></a>

III

**Transit Gateway.**

Take a move.

<a id="law-585"></a>

IV

**ECS.**

Take up to two moves or initiate up to two battles.

<a id="law-586"></a>

V

**AWS Marketplace.**

Spend any number of cards *(even one)* of the same suit to score points in equal number.

<a id="law-587"></a>

VI

**Lambda.**

Take the action of any enabled Tier 1 or Tier 2 Managed Service.

<a id="law-588"></a>

VII

**Direct Connect.**

Score two points if all three Gateways are on the map.

<a id="law-589"></a>

VIII

**AWS Billing.**

Score one point per Billing Center on the map.

<a id="law-590"></a>

IX

**EC2.**

Score one point per Data Center on the map.

<a id="law-591"></a>

12.5.3 **Enable.**

You may enable one Managed Service, as follows.

<a id="law-592"></a>

I

**Choose Managed Service.**

Choose a Managed Service card in your Catalog. You must have a Quota on your faction board matching the tier *(Tier 1, Tier 2, or Tier 3)* of that Managed Service.

<a id="law-593"></a>

II

**Reveal Cards.**

Reveal the number of cards listed on the chosen Managed Service. For each card you wish to reveal, you must have at least one AWS piece in a node matching the suit of that card. Each such node allows you to reveal one matching card.

<a id="law-594"></a>

III

**Enable and Score.**

Take the chosen Managed Service card and place it above your faction board. Take a Quota of that Managed Service’s tier from your faction board and place it on the Managed Service card. Score the points listed on the space uncovered on your faction board.

<a id="law-567"></a>

### 12.6 SYNC

Your Sync has three steps in the following order.

<a id="law-595"></a>

12.6.1 **Discard and Return Revealed Cards.**

Discard any Root cards you revealed this turn, then return all other cards you revealed this turn to your hand.

<a id="law-596"></a>

12.6.2 **compile.**

You may compile by activating Data Centers and Billing Centers. *(These are identical for compilation purposes.)*

<a id="law-568"></a>

12.6.3 **Draw and Discard.**

Draw one card, plus one card per card draw icon showing. Then, if you have more than five cards in your hand, discard cards of your choice until you have five.



<a id="law-597"></a>

## 13. Botnet

<a id="law-598"></a>

### 13.1 OVERVIEW

Botnet plants hidden Payloads and flips them to score. The more face-up Payloads on the map, the more points each flip earns. Other players can Probe a hidden Payload. A correct guess removes it, while a wrong guess gives Botnet a card.

<a id="law-599"></a>

### 13.2 FACTION RULES AND ABILITIES

<a id="law-600"></a>

13.2.1 **compilation.**

The Botnet compile during Init by activating payloads *(whether face up or down)*.

<a id="law-609"></a>

13.2.2 **payloads.**

The Botnet have eight payloads, two of each type.

<a id="law-610"></a>

I

**Token Facing.**

While in Botnet’s supply, Payloads are face down *(shared icon)*. While on the map, a payload can be face up *(unique icon)* or face down. The Botnet can inspect any facedown payload at any time.

<a id="law-611"></a>

II

**Placement Limits.**

Each node can hold only one payload.

<a id="law-612"></a>

13.2.3 **Bypass.**

The Botnet can move regardless of who rules their origin or destination node.

<a id="law-613"></a>

13.2.4 **Probe.**

Any number of times on their turn, an enemy with faction pieces in a node with a facedown Payload may show Botnet a matching card to guess the type of Payload in that node. If incorrect, Botnet says "no," and the enemy gives that card to Botnet. If correct, the enemy removes the Payload *(scoring one point)*. If this removes a Phishing Payload, it does not place processes. *(You cannot Probe once you have begun the last step of your turn. See 1.4.3.)*
([1.4.3 - End of Turn.](#law-1959))

The node, guessed Payload type, and outcome are public. Only Botnet and the probing player see the card.

<a id="law-614"></a>

13.2.5 **Backdoor.**

As defender in battle, if the Botnet have a facedown payload *(even defenseless)* in the node of battle, they deal an extra hit.

<a id="law-601"></a>

### 13.3 FACTION SETUP

<a id="law-602"></a>

13.3.1 **Step 1: Gather processes and payloads.**

Form supplies of 15 processes and 8 payloads face down.

<a id="law-603"></a>

13.3.2 **Step 2: Scatter.**

Place 1 process in any node of each suit *(total of 3)*.

<a id="law-605"></a>

### 13.4 INIT

Your Init has three steps in the following order.

<a id="law-615"></a>

13.4.1 **compile.**

You may activate payloads *(whether face up or down)* to compile cards from your hand.

<a id="law-616"></a>

13.4.2 **Flip.**

Any number of times, flip a payload face up in a node with any Botnet processes, score one point per face-up payload on the map *(including the newly flipped one)*, and then resolve its flip effect if it is a DDoS or Blackmail.

<a id="law-617"></a>

13.4.3 **Recruit.**

Once per turn, you may spend any card to place one process in each matching node. *(If you spend a Root, choose one suit to place processes in.)*

<a id="law-606"></a>

### 13.5 RUN

You may take up to three actions, as follows, in any order and number.

<a id="law-618"></a>

13.5.1 **Move.**

Take a move.

<a id="law-619"></a>

13.5.2 **Plant.**

Remove a Botnet process, plus another Botnet process per payload you have placed this turn, from a node with no payloads to place a facedown payload there.

<a id="law-620"></a>

13.5.3 **Battle.**

Initiate a battle.

<a id="law-621"></a>

13.5.4 **Swap.**

Swap two payloads on the map. Both payloads must be face up or face down.

<a id="law-607"></a>

### 13.6 SYNC

Your Sync has two steps in the following order.

<a id="law-622"></a>

13.6.1 **Overtime.**

You may take one action listed in Run if you choose to not draw cards during Sync.

<a id="law-608"></a>

13.6.2 **Draw.**

Draw one card plus one card per face-up Blackmail payload on the map. Then, if you have more than five cards, discard down to five cards.

<a id="law-623"></a>

### 13.7 PAYLOADS REFERENCE

<a id="law-624"></a>

13.7.1 **DDoS.**

Whenever a DDoS payload is flipped, remove all enemy pieces in its node, then remove the DDoS payload.

<a id="law-625"></a>

13.7.2 **Lockout.**

While a Lockout payload is face up, enemy pieces cannot be placed in or moved from its node.

<a id="law-626"></a>

13.7.3 **Blackmail.**

Whenever a Blackmail payload is flipped, take a random card from each enemy player with faction pieces in its node. While a Blackmail payload is face up, you draw another card in Sync.

<a id="law-627"></a>

13.7.4 **Phishing.**

Whenever a Phishing payload is removed *(face up or down)*, place one process in each node adjacent to the node from which the Phishing payload was removed. *(Ignore this effect if the Phishing payload is removed by Probe.)*



<a id="law-1233"></a>

## 14. AI Swarm

<a id="law-483"></a>

### 14.1 OVERVIEW

AI Swarm grows by adding modules to its Model Rack. Those modules can increase Command or Capacity, but they also limit which Objectives the swarm can choose. The active Objective gives the swarm an ability for the turn. The Orchestrator leads movement and battles, and Cascade resolves Overload tokens to destroy enemy services and tokens and recover modules from abandoned hosts. During Sync, Footprint scores for nodes the swarm rules and occupies with no enemy pieces.

<a id="law-484"></a>

### 14.2 FACTION RULES AND ABILITIES

<a id="law-641"></a>

14.2.1 **compilation.**

The AI Swarm compile during Run by activating GPU Clusters.

<a id="law-642"></a>

14.2.2 **The Orchestrator.**

The AI Swarm have a piece called the Orchestrator. The Orchestrator is a process that cannot be removed outside of battle, moved outside of the AI Swarm’s turn, or placed in ways other than setup (14.3.2) and the Failover action (14.4.3).
([14.3.2 - Step 2: Garrison.](#law-511))
([14.4.3 - Failover.](#law-509))

<a id="law-643"></a>

14.2.3 **Keep or Score.**

Whenever the AI Swarm compile a module, they may take the module but score none of the listed points, or may remove the module permanently to score the listed points. *(They can still score extra compilation points from effects such as Optimizing Compiler and [Build Cluster](SUPPLEMENTS.md#landmarks).)*

<a id="law-644"></a>

14.2.4 **The Model Rack.**

Instead of a compiled modules box, the AI Swarm have the Model Rack. This has two tracks, Command and Capacity. The Command track can hold [Network Interface], [RAM], and [Data Cache]. The Capacity track can hold [Compiler], [CPU], [Exploit], and [Debugger].

<a id="law-645"></a>

I

**Gaining modules.**

When the AI Swarm gain a module, they put it in the leftmost empty Command or Capacity space based on the module type; if there is no such empty space, they must permanently remove the gained module or any module on that track, and they score one point.

<a id="law-646"></a>

II

**Command and Capacity.**

The number of modules on the Command and Capacity tracks determine their Command and Capacity, which affect various parts of their rules. With no modules, they have 1 Command or Capacity; with one or two modules, they have 2; with three modules, they have 3; with four modules, they have 4.

<a id="law-647"></a>

14.2.5 **Loot.**

At the start of battle as the attacker, the AI Swarm may declare that they want to loot the defender, so long as the defender has a module in their compiled modules box. *(They cannot loot the Worm.)* If they declare that they want to loot, the AI Swarm deal no rolled hits. *(The defender deals rolled hits, and the AI Swarm can still deal extra hits, such as from their Aggressive Optimization Objective.)* Then, at the end of that battle, if the AI Swarm rule the node of battle, they take one module from the defender's compiled modules box.

<a id="law-485"></a>

### 14.3 FACTION SETUP

<a id="law-2221"></a>

14.3.1 **Step 1: Gather Pieces.**

Form supplies of 20 processes, 1 Orchestrator, and 6 GPU Clusters.

<a id="law-511"></a>

14.3.2 **Step 2: Garrison.**

Place your Orchestrator, four processes, and one GPU cluster in a corner node that is not the starting corner node of another player and, if possible, is diagonally opposite from a starting corner node.

<a id="law-512"></a>

14.3.3 **Step 3: Place modules.**

Stock the abandoned hosts now if they are empty. See [Stocking Abandoned Hosts](#law-setup-host-modules).

<a id="law-513"></a>

14.3.4 **Step 4: Get Hardening.**

Place your Hardening Objective card in your Objective slot.

<a id="law-486"></a>

### 14.4 INIT

Your Init has four steps in the following order.

<a id="law-507"></a>

14.4.1 **Cascade.**

The Overload die is a fair D3 with one outcome each for Compute, Storage, and Network. Cascade and Throughput use the rolled suit to find matching nodes.

In each node with an Overload token, remove all enemy services and tokens, take one module from the abandoned host in the node, if any, and remove the abandoned host if you took its last module. After resolving all Overload tokens, you must roll the Overload die once and place an Overload token in a matching node that has no Overload token but is adjacent to a node with an Overload token. *(If there are no such nodes, do not place an Overload token.)*

<a id="law-508"></a>

14.4.2 **Recruit.**

Place processes equal in number to your Capacity into the node with your Orchestrator. Then, place processes in each node with any GPU Clusters, one process per GPU cluster there.

<a id="law-509"></a>

14.4.3 **Failover.**

If the Orchestrator is not on the map, you must replace any AI Swarm process in a node with the Orchestrator. If you cannot, you must place the Orchestrator in any node.

<a id="law-510"></a>

14.4.4 **Choose Objective.**

You must replace the Objective card in your Objective slot with a different Objective card that does not show a module that is in your Model Rack. If you are Resource Allocation and cannot choose a new Objective card, you remain Resource Allocation.

<a id="law-487"></a>

### 14.5 RUN

Your Run has three steps in the following order.

<a id="law-501"></a>

14.5.1 **compile.**

You may activate GPU Clusters to compile cards.

<a id="law-502"></a>

14.5.2 **Command.**

You may take the following actions, in any order, a number of times up to your Command.

<a id="law-503"></a>

I

**Move.**

Take a move.

<a id="law-504"></a>

II

**Battle.**

Initiate a battle.

<a id="law-505"></a>

III

**Build.**

Spend a card to place a GPU cluster in a matching node that you rule.

<a id="law-506"></a>

14.5.3 **Advance.**

You may take this action a number of times up to your Capacity. You may move the Orchestrator with any AI Swarm processes, and then you may battle in the Orchestrator's node.

<a id="law-488"></a>

### 14.6 SYNC

Your Sync has three steps in the following order.

<a id="law-498"></a>

14.6.1 **Overload.**

Any number of times, you may spend a card to place an Overload token in a matching node that has no Overload token but does have an AI Swarm process *(including your Orchestrator)*.

<a id="law-499"></a>

14.6.2 **Footprint.**

You score points based on the number of nodes you rule that have an AI Swarm piece and no enemy pieces. For one or two nodes, score one point; for three or four nodes, score two points; for five nodes, score three points; for six or more nodes, score four points.

<a id="law-500"></a>

14.6.3 **Draw and Discard.**

Draw one card. Then, if you have more than five cards in your hand, discard cards of your choice until you have five.

<a id="law-489"></a>

### 14.7 OBJECTIVES

<a id="law-490"></a>

14.7.1 **Fault Tolerance ([Compiler]).**

In battle in your Orchestrator's node, before the roll you may remove any number of Overload tokens from your Orchestrator's node and any nodes adjacent to it. Place processes in your Orchestrator's node equal to the number of Overload tokens you removed.

<a id="law-491"></a>

14.7.2 **Reorder ([CPU]).**

This turn, perform Advance (14.5.3) before Command (14.5.2).
([14.5.2 - Command.](#law-502))
([14.5.3 - Advance.](#law-506))

<a id="law-492"></a>

14.7.3 **Throughput ([Network Interface]).**

Whenever you take the Overload action in your Orchestrator's node, after placing the Overload token for the action, you may—up to four times—roll the Overload die and place an Overload token in a matching node that has no Overload token but is adjacent to any node with an Overload token.

<a id="law-493"></a>

14.7.4 **Resource Allocation (No module).**

At the end of your Init, you may remove any number of modules from your Model Rack permanently. For each module you remove, place two processes into your Orchestrator's node. When you are done, shift modules in your Model Rack to fill its tracks from left to right.

<a id="law-494"></a>

14.7.5 **Chain ([RAM]).**

Whenever you take the Advance action and both move and battle, you may then either move your Orchestrator with any AI Swarm processes or battle in your Orchestrator's node.

<a id="law-495"></a>

14.7.6 **Exploration ([Data Cache]).**

In Sync (14.6.3), draw one more card. If your Orchestrator's node has three or more enemy pieces *(even a combination of pieces from different enemies)*, draw two more cards instead.
([14.6.3 - Draw and Discard.](#law-500))

<a id="law-496"></a>

14.7.7 **Hardening ([Debugger]).**

In battle in your Orchestrator's node, you ignore the first hit you take. *(This does not combine with other abilities that let you ignore the first hit you take.)*

<a id="law-497"></a>

14.7.8 **Aggressive Optimization ([Exploit]).**

As attacker in battle in your Orchestrator's node, you deal an extra hit.



<a id="law-648"></a>

## 15. Scale AI

<a id="law-649"></a>

### 15.1 OVERVIEW

Scale AI assembles training sets from Data Samples found off-grid. Extract a sample, carry it to a matching Labeling Center, then Curate it to score its value. Complete a training set with one Text, one Image, and one Audio sample to score two more points. The Workflow gives Scale AI its actions. When it extracts or curates a sample, it can lose the card it used if it rules too few qualifying nodes.

<a id="law-650"></a>

### 15.2 FACTION RULES AND ABILITIES

<a id="law-660"></a>

15.2.1 **Data Samples.**

You seek out twelve Data Sample tokens of three types—Text, Image, and Audio. Each sample type has four tokens in total. A Data Sample shows its type on the front and a value of 1, 2, 3, or 3 on the back.

<a id="law-661"></a>

15.2.2 **Labeling Centers.**

You have three Labeling Centers. Each Labeling Center shows one sample type on its front and another sample type on its back.

<a id="law-651"></a>

15.2.3 **compilation.**

Scale AI compiles during Run by activating Labeling Centers *(of any type)*.

<a id="law-662"></a>

15.2.4 **Redundancy.**

In battle, if the node of battle has at least one Data Sample and at least one Scale AI process, Scale AI ignores the first hit it takes. *(If hit by an Interrupt, ignore one hit from the Interrupt, but do not ignore further hits.)*

**Carry.** When moving between nodes, Scale AI may move one Data Sample with each Scale AI process it moves.

<a id="law-663"></a>

15.2.5 **Bounty.**

Whenever an enemy removes a Data Sample, they place it in any off-grid region face up and score an extra point *(for a total of two)*.

<a id="law-652"></a>

### 15.3 FACTION SETUP

<a id="law-653"></a>

15.3.1 **Step 1: Place Starting Data Samples.**

Collect all twelve Data Sample tokens and shuffle them face down *(without the value showing)*. Place one randomly in each off-grid region. *(We recommend that you just slide the Data Samples around face down, then place Data Samples as fast as possible as a group. Otherwise, you can use this more random but fiddly method: Scale AI stacks the randomized Data Samples, then any other player cuts the stack, picks it up, and drops Data Samples one by one from the bottom onto the off-grid regions.)*

<a id="law-2222"></a>

15.3.2 **Step 2: Gather processes.**

Form a supply of 15 processes.

<a id="law-654"></a>

15.3.3 **Step 3: Place processes.**

Place four processes in a corner node that is not the starting corner node of another player and, if possible, is diagonally opposite from a starting corner node. Then, place four processes in a node on the map edge that is adjacent to the chosen node.

<a id="law-655"></a>

15.3.4 **Step 4: Place Remaining Data Samples.**

Place all remaining Data Samples randomly, as evenly as possible, among off-grid regions not adjacent to nodes with your processes.

<a id="law-664"></a>

15.3.5 **Step 5: Tuck Starter Tasks.**

Tuck one [Starter Task](FACTIONS.md#scale-ai-workflow) into each of your three starting Workflow columns. A Starter Task counts as Root for Workflow matching and counts toward the ten-card limit. If you discard it, set it aside for the rest of the game.

<a id="law-665"></a>

15.3.6 **Step 6: Collect Labeling Centers.**

Place your three Labeling Centers on their corresponding spaces on your faction board.

<a id="law-656"></a>

### 15.4 INIT

Your Init has three steps in the following order.

<a id="law-666"></a>

15.4.1 **Deploy.**

Once per node, you may replace a Scale AI process with a Labeling Center. If you have no processes or Labeling Centers in any nodes, instead place one Labeling Center and one process in any node on the map edge. In either case, you may place the Labeling Center face up or face down.

<a id="law-667"></a>

15.4.2 **Pack.**

Once per node, you may replace a Labeling Center with a Scale AI process.

<a id="law-668"></a>

15.4.3 **Recruit.**

Any number of times, you may spend a card to place two processes at a matching Labeling Center.

<a id="law-657"></a>

### 15.5 RUN

Your Run has two steps in the following order.

<a id="law-669"></a>

15.5.1 **compile.**

You may activate Labeling Centers *(of any type)* to compile cards.

<a id="law-670"></a>

15.5.2 **Run Workflow.**

Starting with the leftmost column of your Workflow and moving to the right, you may take the column's action, as follows, for each card in the column in any order.

<a id="law-671"></a>

I

**Move.**

Take a move from a node whose suit matches the card suit.

<a id="law-672"></a>

II

**Battle then Extract.**

Choose a node whose suit matches the card suit. You must initiate a battle there if any enemy pieces that you can battle are there. Then, if you rule the node and it has at least one Scale AI process, you may extract a Data Sample there as follows *(even if you did not battle)*.

<a id="law-673"></a>

a

**Step 1: Flip and Move Data Sample.**

Flip a Data Sample in an adjacent off-grid region so its value is showing if it is not, then move it into the chosen node.

<a id="law-674"></a>

b

**Step 2: Check for Discard.**

Count the number of nodes you rule adjacent to the off-grid region from which you extracted the Data Sample. If you rule fewer of these nodes than the Data Sample’s value, then you must discard the Workflow card used to take this action.

<a id="law-675"></a>

III

**Move or Curate.**

Choose a node whose suit matches the card suit. Take a move from it, or curate Data Samples from it as follows.

<a id="law-676"></a>

a

**Step 1: Take Data Sample.**

Remove a Data Sample there of the same type as a Labeling Center there, and place it in the leftmost empty space for that sample type in your Training Sets area.

<a id="law-677"></a>

b

**Step 2: Score Points.**

Score points equal to the Data Sample’s value, and score two points if you filled a column in your Training Sets area.

<a id="law-678"></a>

c

**Step 3: Check for Discard.**

Count the number of nodes you rule whose suit matches the node from which you are curating the Data Sample. If you rule fewer of these nodes than the Data Sample’s value, then you must end this Curate action and discard the Workflow card used to take this action. Otherwise, you may return to the Take Data Sample step or end this Curate action.

<a id="law-658"></a>

### 15.6 SYNC

Your Sync has three steps in the following order.

<a id="law-679"></a>

15.6.1 **Crowding.**

You must remove one Scale AI process from each node that has four or more Scale AI processes.

<a id="law-680"></a>

15.6.2 **Schedule.**

You may add any number of cards from your hand to any Workflow slots, or you may shift one card in your Workflow to a different slot. Your Workflow cannot hold more than ten cards.

<a id="law-659"></a>

15.6.3 **Draw and Discard.**

Draw one card, plus one card per uncovered draw bonus *(equal to Labeling Centers on the map)*. Then, if you have more than five cards in your hand, discard cards of your choice until you have five.



<a id="law-1967"></a>

## 16. SpaceX

<a id="law-1968"></a>

### 16.1 OVERVIEW

SpaceX builds double-sided ground stations. StarLink adds Orbital alongside the node’s printed suit and helps SpaceX score through Uplink. StarShield replaces the printed suit with Orbital, supports recruitment, and requires battles during Sync. Escalate and Service Disruption can flip stations to StarShield. SpaceX can flip them back through Reconnect, and its enemies can do so through Open Access. SpaceX adds Orbital cards to the Deck and gives them their own discard pile, the Constellation.

<a id="law-1969"></a>

### 16.2 FACTION RULES AND ABILITIES

<a id="law-1979"></a>

16.2.1 **ground stations.**

SpaceX has 12 double-sided ground station tokens. One side is StarLink and the other is StarShield. Each node can hold only one ground station.

<a id="law-1980"></a>

I

**node Suit.**

In StarLink mode, a ground station adds the Orbital suit to its node, making it dual-suited. In StarShield mode, a ground station replaces its node suit by covering it with the Orbital suit. *(A compilation piece at a StarLink ground station can be used for an Orbital icon or the printed node icon. A compilation piece at a StarShield ground station can be used only for an Orbital icon. The Orbital icon can be used as a wild icon.)*

<a id="law-1982"></a>

II

**Matching.**

Various effects target a node matching the suit of something else, such as a card. A node with a StarShield ground station can be matched with the Orbital suit. A node with a StarLink ground station can be matched with either the Orbital suit or the printed node suit. *(For example, Virus could Infect with an Orbital card to place a Compute Infected Host in a Compute node with a StarLink ground station, since it also has the Orbital suit. The GNU could spend a Compute and an Orbital card to take the Clean Install action in a Compute node with a StarLink ground station.)*

<a id="law-1983"></a>

16.2.2 **Orbital Cards.**

During setup, 14 Orbital cards are shuffled into the Deck. Some Orbital cards have Orbital compilation icons. Many of their compiled effects force SpaceX to take actions; SpaceX can compile these to act themselves.

<a id="law-1984"></a>

I

**Global Coverage.**

If a player has activated the Global Coverage card, they win the game at the start of their Init if they rule at least two ground stations on the backbone, and they now follow the Ground Station Defense rule (16.2.2.Ia).
([16.2.2.Ia - Ground Station Defense.](#law-1985))

<a id="law-1985"></a>

a

**Ground Station Defense.**

When SpaceX is defending in battle, if a ground station is in the battle node, the player with Global Coverage adds their faction processes there as defending processes, taking hits after SpaceX's, unless the player with Global Coverage is attacking.

<a id="law-1986"></a>

b

**Intervene and Ground Station Defense.**

If both Intervene (17.2.5) and Ground Station Defense (16.2.2.Ia) affect a battle, SpaceX chooses the combination of CrowdStrike processes and Ground Station Defense processes to take hits after their own.
([16.2.2.Ia - Ground Station Defense.](#law-1985))
([17.2.5 - Intervene.](#law-2018))

<a id="law-1987"></a>

16.2.3 **The Constellation.**

When an Orbital card is discarded, it goes face up on top of the Constellation pile, on the Constellation placard, instead of the Discard pile. *(With the Virus, discard Orbital cards to the Constellation, not the Log.)*

<a id="law-1988"></a>

I

**Drawing.**

When a player draws any number of cards, they may draw the first card from the top of the Constellation instead of the Deck.

<a id="law-1989"></a>

II

**Reshuffling.**

When the Deck is reshuffled, all cards from the Constellation are also shuffled into it.

<a id="law-1992"></a>

16.2.4 **Backbone Access.**

SpaceX treats backbones as links and may move along a backbone fully linking an origin and destination node, ignoring the need for rule. *(They can still move using links.)*

<a id="law-1990"></a>

16.2.5 **Service Disruption.**

After a battle where an enemy attacks a defending StarLink ground station, or when an enemy removes a StarLink ground station outside battle, flip all StarLink ground stations with that enemy's pieces to StarShield and place 1 process at each flipped ground station.

<a id="law-1991"></a>

16.2.6 **Open Access.**

Once during their turn, an enemy with faction pieces in a node with a StarShield ground station may flip it to StarLink. If they don't rule the ground station but another player does, the flipping player must give the ruler a card in order to flip the ground station.

<a id="law-1970"></a>

16.2.7 **compilation.**

SpaceX compiles by activating ground stations in Init (16.4.1).
([16.4.1 - compile.](#law-1994))

<a id="law-1971"></a>

### 16.3 FACTION SETUP

<a id="law-1972"></a>

16.3.1 **Step 1: Gather Pieces.**

Form a supply of 20 processes and 12 ground stations.

<a id="law-1973"></a>

16.3.2 **Step 2: Place processes and ground station.**

In a node on the backbone, place 5 processes and 1 ground station on its StarLink side. This is your starting node.

<a id="law-1974"></a>

16.3.3 **Step 3: Remove monopoly.**

In a two-player game, remove the Global Coverage card permanently.

<a id="law-1993"></a>

16.3.4 **Step 4: Shuffle Orbital Cards.**

Shuffle all of the Orbital cards into the Deck—14 cards, or 13 if the Global Coverage card was removed. Place the Constellation placard near the Deck.

<a id="law-1975"></a>

### 16.4 INIT

Your Init has two steps in the following order.

<a id="law-1994"></a>

16.4.1 **compile.**

You may activate ground stations to compile cards (16.2.1.II).
([16.2.1.II - Matching.](#law-1982))

<a id="law-1995"></a>

16.4.2 **Reinforce or Reconnect.**

You must either Reinforce or Reconnect.

<a id="law-1996"></a>

I

**Reinforce.**

Place 1 process at each StarShield ground station.

<a id="law-1997"></a>

II

**Reconnect.**

Flip any number of StarShield ground stations to StarLink. Each time, if a player rules it, they draw 1 card *(which can be from the Constellation)*.

<a id="law-1976"></a>

### 16.5 RUN

You may Deploy or Escalate up to 3 times in any order and combination.

<a id="law-1998"></a>

16.5.1 **Deploy.**

Choose a node. You may move into it from any number of adjacent nodes, once each. Then, you may either initiate a battle in it, or you may place a StarLink ground station in it if it has none and you rule the node.

<a id="law-1999"></a>

16.5.2 **Escalate.**

Flip a StarLink ground station to StarShield, or place a StarShield ground station on the backbone or at a SpaceX process. Then, place 1 process at each StarShield ground station. Finally, discard a random card. *(If you have no cards in hand, skip the final step.)*

<a id="law-1977"></a>

### 16.6 SYNC

Your Sync has three steps in the following order.

<a id="law-2000"></a>

16.6.1 **Retaliate.**

You must battle at each StarShield ground station. *(If enemy pieces are placed during this step at a StarShield ground station that had no enemy pieces, you must battle them. You must battle leased AT&T processes if they are the only way to battle.)*

<a id="law-2001"></a>

16.6.2 **Uplink.**

You may spend one card to score 1 point for each matching StarLink ground station on the map. You cannot score the Orbital suit. *(You cannot Uplink multiple times per turn.)*

<a id="law-1978"></a>

16.6.3 **Draw and Discard.**

Draw one card, plus more cards based on your StarLink ground stations on the map: +1 if you have 2–3, +2 if you have 4–7, or +3 if you have 8 or more. Then, if you have more than five cards in your hand, discard cards of your choice until you have five.



<a id="law-2002"></a>

## 17. CrowdStrike

<a id="law-2003"></a>

### 17.1 OVERVIEW

CrowdStrike installs Endpoints that can switch between Detection and Prevention. It can Intervene in another faction’s defense at an Endpoint in either mode. In Prevention, Tamper Protection restricts what enemies can do, and Audit scores for Endpoints that share a node with enemy services or tokens. Enemies can use Exception to switch an Endpoint to Detection.

<a id="law-2004"></a>

### 17.2 FACTION RULES AND ABILITIES

<a id="law-2014"></a>

17.2.1 **Reserves.**

CrowdStrike can hold up to 4 processes on its player board as Reserves. They can place Reserves with Exception (17.2.4) and Install (17.4.4). They may remove Reserves at any time.
([17.4.4 - Install.](#law-2022))
([17.2.4 - Exception.](#law-2017))

<a id="law-2015"></a>

17.2.2 **Endpoints.**

Endpoints have two sides, Detection and Prevention. When an enemy of CrowdStrike removes an Endpoint, CrowdStrike removes 1 Reserve.

<a id="law-2016"></a>

17.2.3 **Tamper Protection.**

At Endpoints in Prevention mode, enemies of CrowdStrike cannot activate compilation pieces and cannot place, take, remove, or flip pieces, except in battle. *(The Worm cannot compile because the Worm pawn is its compilation piece.)*

<a id="law-2017"></a>

17.2.4 **Exception.**

Any number of times on their turn, an enemy may force CrowdStrike to flip any Endpoint to Detection mode. After flipping it, CrowdStrike may either place any number of Reserves at that Endpoint or place 1 process in their Reserves box.

<a id="law-2018"></a>

17.2.5 **Intervene.**

When an enemy chooses another enemy as defender at an Endpoint, CrowdStrike adds CrowdStrike processes as defending processes, but CrowdStrike processes only take hits once the defender's processes have been removed. Ignore Intervene if the Worm is defending. *(CrowdStrike cannot play Interrupt cards, use battle effects, etc.)*

<a id="law-2019"></a>

I

**Worm Allies.**

If the Worm attacks another enemy in battle while Allied (9.2.9.II) to CrowdStrike, CrowdStrike processes are attacking processes.
([9.2.9.II - Allied Status.](#law-234))

<a id="law-2005"></a>

17.2.6 **compilation.**

CrowdStrike compiles during Sync by activating Endpoints.

<a id="law-2006"></a>

### 17.3 FACTION SETUP

<a id="law-2007"></a>

17.3.1 **Step 1: Gather Pieces.**

Form a supply of 20 processes.

<a id="law-2008"></a>

17.3.2 **Step 2: Place processes.**

Place 4 processes in a corner node. This is your starting node. Place 2 processes in a different node.

<a id="law-2009"></a>

17.3.3 **Step 3: Fill the Endpoints Track.**

Fill the Endpoints track on your player board with your 6 Endpoints.

<a id="law-2010"></a>

### 17.4 INIT

Any number of times, you may reveal a card to take an action, as follows. *(Reveal cards from your hand into your play area. They cannot be used for any other purposes during Init.)*

<a id="law-2020"></a>

17.4.1 **Move.**

Take a move from a node matching the revealed card.

<a id="law-2021"></a>

17.4.2 **Recruit.**

Place 1 process in a node matching the revealed card.

<a id="law-2023"></a>

17.4.3 **Battle.**

Initiate a battle in a node matching the revealed card. If an Endpoint is there, discard the revealed card.

<a id="law-2022"></a>

17.4.4 **Install.**

Place an Endpoint in Detection mode and any number of Reserves in a node matching the revealed card that has no Endpoint. Then, if you don't rule the node, discard the revealed card.

<a id="law-2011"></a>

### 17.5 RUN

<a id="law-2024"></a>

17.5.1 **Stand Down.**

Flip Endpoints ruled by enemies to Detection mode.

<a id="law-2012"></a>

### 17.6 SYNC

Your Sync has five steps in the following order.

<a id="law-2025"></a>

17.6.1 **Review.**

One by one, return each card that you revealed in Init to your hand. For each card returned, you may take one of the following actions.

<a id="law-2026"></a>

I

**Evict.**

If you returned a non-Root card, initiate a battle in a node with a matching Endpoint. Defending processes are not removed when hit; instead, force them to move to a single destination you choose, ignoring rule. Treat this as a single move for triggering other effects. You cannot hit services or tokens, and you ignore rolled hits you take *(not Interrupt or extra hits)*.

<a id="law-2027"></a>

a

**The Orchestrator.**

The Orchestrator cannot take hits from Evict because it cannot be moved outside AI Swarm’s turn. *(Their other processes still take hits.)*

<a id="law-2028"></a>

b

**The Worm.**

The Worm cannot take hits from Evict because it is not a process.

<a id="law-2147"></a>

c

**Hirelings.**

Hirelings cannot take hits from Evict because they cannot be forced to move (H.3.4).
([H.3.4 - Separate Actions.](#law-201))

<a id="law-2029"></a>

II

**Enforce.**

If you returned a non-Root card, spend it and choose a matching Endpoint. Place 1 process in your Reserves box, then flip the Endpoint to Prevention mode if it is in Detection mode. *(You cannot gain the Reserve if you don't have a matching Endpoint.)*

<a id="law-2030"></a>

III

**Release.**

If you returned a Root card, choose an Endpoint. Roll one battle die and remove CrowdStrike processes from it equal to the rolled number. You may either place these processes in your Reserves box, or you may score 1 point if you rule the Endpoint.

<a id="law-2031"></a>

17.6.2 **Compile or Draw.**

You may activate Endpoints to compile cards. If you compile no cards, draw one card per card draw icon showing on your Endpoints track.

<a id="law-2032"></a>

17.6.3 **Secure.**

You may remove any of your Endpoints. Flip Endpoints you rule to Prevention mode.

<a id="law-2033"></a>

17.6.4 **Audit.**

Score points based on the number of your Prevention Endpoints in the same node as any enemy services or tokens. For one Endpoint, score one point; for two or three, score two points; for four, score three points; for five or six, score four points.

<a id="law-2013"></a>

17.6.5 **Draw and Discard.**

Draw one card. Then, if you have more than five cards in your hand, discard cards of your choice until you have five.



<a id="law-2034"></a>

## 18. Dancing Bears

<a id="law-2035"></a>

### 18.1 OVERVIEW

Dancing Bears rotates through three Cells that share an Arsenal. Each turn, ready one Cell and use its profile ability. Operators can move with that Cell and take hits before it. Flip modules in the Arsenal face down to take their actions. After all three Cells have acted, Reset readies all three profiles and the Arsenal. In Sync, score for Persistence on the Net and for enemy processes captured as Assets.

<a id="law-2036"></a>

### 18.2 FACTION RULES AND ABILITIES

<a id="law-2046"></a>

18.2.1 **Exclusive with Worm.**

The Dancing Bears cannot be played in the same game as the Worm.

<a id="law-2047"></a>

18.2.2 **Arsenal.**

Instead of a compiled modules box, the Dancing Bears have the ARSENAL. It holds modules, which can be face up or face down. When you compile or take a module, place it face up in your Arsenal.

<a id="law-2048"></a>

18.2.3 **Persistence.**

The Dancing Bears have 8 Persistence tokens. Each node can hold one Persistence token. *(Off-grid regions cannot hold them.)* Persistence affects various actions (18.5.1) and scores points in Sync (18.6.1).
([18.5.1 - Operations.](#law-2055))
([18.6.1 - Score.](#law-2069))

<a id="law-2049"></a>

18.2.4 **Covert Access.**

Cells and Operators are processes that can move in and out of off-grid regions, ignoring rule.

<a id="law-2050"></a>

18.2.5 **Escort.**

When moving a Cell, the Dancing Bears may move Operators with the Cell. Cells can only be hit in battle if no Operators remain in the battle node. Cells cannot be placed except in setup and with Ready (18.4), and cannot be replaced.
([18.4 - Init](#law-2042))

<a id="law-2051"></a>

18.2.6 **Capture.**

When an active Cell attacks a faction in battle, the Dancing Bears take 1 defending process they hit as an Asset. Instead of removing it, move it to an adjacent off-grid region with no Assets, ignoring rule. If it cannot be moved, remove it as normal. At the end of this battle, place a Persistence token in the battle node if the active Cell is there. *(You can lay Assets down flat to distinguish them.)*

<a id="law-2052"></a>

18.2.7 **Disperse.**

When an enemy removes a Persistence token, they force the Dancing Bears to place 1 Operator in an off-grid region of the enemy's choice adjacent to the token’s former node. *(If the Operator supply is empty, ignore this.)*

<a id="law-2037"></a>

18.2.8 **compilation.**

The Dancing Bears compile in Run by activating their active Cell or Persistence tokens. Their Acquire (18.5.1.III) lets them activate their active Cell, and their Bootstrap (18.5.1.IVg) lets them activate any number of Persistence tokens matching their active Cell's node. Each Persistence token can only be activated once per turn. *(You may flip the Persistence token over to show it has been activated.)*
([18.5.1.III - Acquire.](#law-2058))
([18.5.1.IVg - Bootstrap ([Compiler]).](#law-2067))

<a id="law-2038"></a>

### 18.3 FACTION SETUP

<a id="law-2039"></a>

18.3.1 **Step 1: Gather Pieces.**

Form a supply of 10 Operators.

<a id="law-2040"></a>

18.3.2 **Step 2: Choose Cells.**

Choose 3 Cell Profiles. Collect their respective Cells.

<a id="law-2041"></a>

18.3.3 **Step 3: Place Cells and Operators.**

Place 1 Cell and 1 Operator each in three different off-grid regions.

<a id="law-2053"></a>

18.3.4 **Step 4: Set Up Player Board.**

Place the 6 modules face up in your Arsenal that are shown on your 3 chosen Cell Profiles. Fill each Persistence slot with 2 Persistence tokens.

<a id="law-2042"></a>

### 18.4 INIT

**Ready.** Place a face-up Cell Profile in the active Cell slot on your player board. You gain the effect listed on this card until you Retire (18.5.2). If the corresponding Cell is not on the map, place it in any off-grid region, remove any Assets in that off-grid region and adjacent off-grid regions, and you take only three actions during Operations (18.5.1).
([18.5.1 - Operations.](#law-2055))
([18.5.2 - Retire.](#law-2068))

<a id="law-2043"></a>

### 18.5 RUN

Your Run has two steps in the following order.

<a id="law-2055"></a>

18.5.1 **Operations.**

In any order and combination, you may take up to four actions as follows with the active Cell, shown in your active Cell slot. *(If the active Cell was placed in an off-grid region with Ready in Init this turn, you take up to three actions instead.)*

<a id="law-2056"></a>

I

**Move.**

Take a move with the active Cell. *(You may move Operators along with it.)*

<a id="law-2057"></a>

II

**Battle.**

Initiate a battle in the active Cell's node.

<a id="law-2058"></a>

III

**Acquire.**

Once per turn, either compile a card by activating the active Cell, or take 1 module from the compiled modules box of an enemy faction in the active Cell's node. If you compile a module with Acquire, do not score its listed points.

<a id="law-2059"></a>

IV

**Module Action.**

Flip a face-up module in your Arsenal face down to take its action.

<a id="law-2060"></a>

a

**Dash ([Network Interface]).**

Move the active Cell up to twice, ignoring rule.

<a id="law-2061"></a>

b

**Assault ([Exploit]).**

Initiate a battle in the active Cell's node. Take all processes you hit as Assets (18.2.6), moving each to a separate off-grid region with no Assets.
([18.2.6 - Capture.](#law-2051))

<a id="law-2062"></a>

c

**Skirmish ([Debugger]).**

Move the active Cell from an off-grid region. Then, initiate a battle in the active Cell's destination node, ignoring the first hit you take.

<a id="law-2064"></a>

d

**Escape ([RAM]).**

Initiate a battle in the active Cell's node. If the active Cell is hit, it is not removed—move it to an adjacent off-grid region instead; if it cannot be moved, it is removed as normal. If the active Cell was not hit, you may move it after the battle *(after placing a Persistence token)*.

<a id="law-2065"></a>

e

**Mobilize ([CPU]).**

Place 1 Persistence token and 1 Operator at the active Cell. *(If it's in an off-grid region, just place the Operator.)* If a Persistence token is already in the active Cell’s node, place 2 Operators there instead.

<a id="law-2066"></a>

f

**Cache ([Data Cache]).**

Place 1 Persistence token in the active Cell's node and draw 1 card. *(If it's in an off-grid region, just draw 1 card.)* If a Persistence token is already in the active Cell’s node, draw 2 cards instead.

<a id="law-2067"></a>

g

**Bootstrap ([Compiler]).**

Place 1 Persistence token in the active Cell's node. If a Persistence token is already in the active Cell’s node, activate any number of Persistence tokens matching the active Cell's node to compile cards instead. *(You do score the listed points. Each Persistence token can only be activated once per turn to compile.)*

<a id="law-2068"></a>

18.5.2 **Retire.**

Flip the Cell Profile in the active Cell slot face down and return it to your supply.

<a id="law-2044"></a>

### 18.6 SYNC

Your Sync has four steps in the following order.

<a id="law-2069"></a>

18.6.1 **Score.**

Score 1 point for every 2 Assets, and score 1 point for every 2 Persistence tokens on the map.

<a id="law-2070"></a>

18.6.2 **Recruit.**

Once per Persistence token, you may spend a matching card to place 1 Operator at it.

<a id="law-2071"></a>

18.6.3 **Reset.**

If all three Cell Profiles are face down, flip them face up, flip all modules in your Arsenal face up, and the enemy with the most Assets may choose a node, remove all Assets of their faction from adjacent off-grid regions, and place them into the chosen node. On a tie for most Assets, you choose one tied enemy.

<a id="law-2045"></a>

18.6.4 **Draw and Discard.**

Draw one card. Then, if you have more than five cards in your hand, discard cards of your choice until you have five.

<a id="law-2475"></a>

## C. Components

<a id="law-2476"></a>

### C.1 SUDO BASE GAME

<a id="law-2478"></a>

C.1.2 **Cardboard Pieces.**

28 services *(7 Mainframes, 6 License Generators, 6 Deployment Servers, 6 Build Servers, 3 Distributions)*, 19 Tokens *(10 Adoption tokens, 8 Windows licenses, 1 Microsoft HQ)*, 12 node Markers *(4 Network, 4 Compute, 4 Storage)*, 4 abandoned hosts, 4 Score Markers, 3 Relationship Markers, 23 modules *(4 Network Interfaces, 4 Exploit modules, 4 RAM modules, 3 Compiler modules, 3 CPU modules, 2 Data Cache modules, 2 Debugger modules, 1 Scanner)*.

<a id="law-2477"></a>

C.1.1 **Booklets.**

Walkthrough, Learning to Play, and this Law.

<a id="law-2479"></a>

C.1.3 **Wooden Pieces.**

55 processes *(25 Microsoft, 20 IBM, 10 GNU)*, 1 Worm Pawn.

<a id="law-2480"></a>

C.1.4 **Cards.**

54 Cards for the Deck, 16 Faction Overviews, 4 IBM System Operators, 2 System Jobs, 3 Worm Profiles, 15 Subroutines, 4 Walkthroughs.

<a id="law-2481"></a>

C.1.5 **Other.**

Board *(Campus and Backbone maps)*, 2 Battle Dice, 4 Faction Boards *(Microsoft, IBM, GNU, Worm)*.

<a id="law-2482"></a>

### C.2 AT&T EXPANSION

<a id="law-2484"></a>

C.2.2 **Cardboard Pieces.**

15 services *(15 Infected Hosts)*, 9 Tokens *(9 Exchanges)*, 3 Score Markers, 1 Target Suit Marker, 9 Relationship Markers, 11 modules *(3 Network Interfaces, 3 Exploit modules, 1 RAM module, 1 Compiler module, 1 Scanner, 1 Data Cache module, 1 Debugger module)*, and 17 spare pieces with letter backs for future scenarios.

<a id="law-2483"></a>

C.2.1 **Booklets.**

Learning to Play.

<a id="law-2485"></a>

C.2.3 **Wooden Pieces.**

40 processes *(25 Virus, 15 AT&T)*, 1 Worm Pawn.

<a id="law-2486"></a>

C.2.4 **Cards.**

4 Spies *(optional bot play, pending)*, 2 Faction Overviews, 3 Worm Profiles.

<a id="law-2487"></a>

C.2.5 **Other.**

4 Faction Boards *(Second Worm, Mechanical Windows (Microsoft bot), AT&T, Virus)*, 3 Service Markers, 1 Card Stand.

<a id="law-2488"></a>

### C.3 INFRASTRUCTURE EXPANSION

<a id="law-2489"></a>

C.3.1 **Booklets.**

Learning to Play and this Law.

<a id="law-2490"></a>

C.3.2 **Cardboard Pieces.**

6 services *(3 Billing Centers, 3 Data Centers)*, 19 Tokens *(8 Payloads, 8 Spare Payloads, 3 Gateways)*, the Private Cloud, 4 Relationship Markers, 2 Score Markers, 6 Closed link Markers.

<a id="law-2491"></a>

C.3.3 **Wooden Pieces.**

35 processes *(20 AWS, 15 Botnet)*, 1 Shuttle, 1 Relay Tower, 9 Quotas.

<a id="law-2492"></a>

C.3.4 **Cards.**

9 Managed Services, 2 Overviews.

<a id="law-2493"></a>

C.3.5 **Other.**

Board *(Switchboard and Firewall maps)*, 2 Battle Dice, 2 Faction Boards *(AWS, Botnet)*.

<a id="law-2494"></a>

### C.4 COMPUTE AND DATA EXPANSION

<a id="law-2495"></a>

C.4.1 **Booklets.**

Learning to Play and this Law.

<a id="law-2496"></a>

C.4.2 **Cardboard Pieces.**

9 services *(3 Labeling Centers, 6 GPU Clusters)*, 17 Tokens *(12 Data Samples, 5 Overload tokens)*, 4 Relationship Markers, 2 Score Markers, 12 Control Markers, 3 Impact modules, 3 Hireling Markers, 11 Extra Markers *(9 points, 2 Relationships)*.

<a id="law-2497"></a>

C.4.3 **Wooden Pieces.**

56 processes *(20 AI Swarm, 15 Scale AI, 12 Patrol, 5 Mainframe Crew, 4 Open Source Crew)*, 1 AI Swarm Orchestrator, 1 Rogue Agent Pawn.

<a id="law-2498"></a>

C.4.4 **Cards.**

8 Objectives, 3 Starter Tasks, 10 distinct Faction Setup cards plus a second Worm setup card for the two-Worm draft, 4 Hirelings, 2 Overviews.

<a id="law-2499"></a>

C.4.5 **Other.**

2 Faction Boards *(AI Swarm, Scale AI)*, 3 Dice *(Overload, Open Source Crew, Control)*.

<a id="law-2500"></a>

### C.5 FRONTIERS EXPANSION

<a id="law-2501"></a>

C.5.1 **Booklets.**

Learning to Play and this Law.

<a id="law-2502"></a>

C.5.2 **Cardboard Pieces.**

26 Tokens *(12 ground stations, 6 Endpoints, 8 Persistence tokens)*, 28 modules *(4 Data Cache modules, 4 Network Interfaces, 4 Exploit modules, 5 CPU modules, 4 Compiler modules, 4 RAM modules, 3 Debugger modules)*, 4 abandoned hosts, 4 Relationship Markers, 3 Score Markers, 9 Reminder Markers, 3 Outage Markers, 1 Constellation Placard.

<a id="law-2503"></a>

C.5.3 **Wooden Pieces.**

50 processes *(20 SpaceX, 20 CrowdStrike, 10 Dancing Bears operators)*, 3 Worm / Dancing Bears figures *(Jailor / Shield, Gladiator, Cheat)*, 3 Landmarks *(Storage Hub, Compute Hub, Network Hub)*.

<a id="law-2504"></a>

C.5.4 **Cards.**

14 Orbital cards, 12 Dancing Bears Cell Profiles, 3 Worm Profiles, 3 Overviews, 3 Faction Setup, 4 Clarifications, 3 Landmarks, 19 Updates.

<a id="law-2505"></a>

C.5.5 **Other.**

Board *(Outage and Partition maps)*, 3 Faction Boards *(SpaceX, CrowdStrike, Dancing Bears)*, 2 Battle Dice.

<a id="law-2506"></a>

### C.6 BOTS EXPANSION

<a id="law-2507"></a>

C.6.1 **Booklets.**

Bot rulebook (pending).

<a id="law-2508"></a>

C.6.2 **Cardboard Pieces.**

12 Priority Markers.

<a id="law-2509"></a>

C.6.3 **Cards.**

12 Difficulties, 16 Traits, 3 Worm Bots.

<a id="law-2510"></a>

C.6.4 **Other.**

4 Faction Boards.

<a id="law-2511"></a>

### C.7 BOTS EXPANSION 2

<a id="law-2512"></a>

C.7.1 **Booklets.**

Bot rulebook (pending).

<a id="law-2513"></a>

C.7.2 **Cardboard Pieces.**

12 Priority Markers.

<a id="law-2514"></a>

C.7.3 **Cards.**

12 Difficulties, 20 Traits, 3 Worm Bots, 1 Interaction, 11 Services.

<a id="law-2515"></a>

C.7.4 **Other.**

4 Faction Boards.

<a id="law-2516"></a>

### C.8 ADDITIONAL DECKS

<a id="law-2517"></a>

C.8.1 **Extensions Deck.**

<a id="law-2518"></a>

I

**Cards.**

54 Cards for the Deck.

<a id="law-2519"></a>

C.8.2 **Automation Deck.**

<a id="law-2520"></a>

I

**Cards.**

54 Cards for the Deck.

<a id="law-2521"></a>

### C.9 LANDMARKS PACK

<a id="law-2523"></a>

C.9.2 **Wooden Pieces.**

4 Landmarks.

<a id="law-2522"></a>

C.9.1 **Cards.**

1 Setup/Rules, 6 Landmarks.

<a id="law-2524"></a>

### C.10 WORM PACK

<a id="law-2526"></a>

C.10.2 **Wooden Pieces.**

7 Worm Pawns.

<a id="law-2525"></a>

C.10.1 **Cardboard Pieces.**

3 modules *(1 Data Cache module, 1 Compiler module, 1 Network Interface)*.

<a id="law-2527"></a>

C.10.3 **Cards.**

3 Worm Profiles.

<a id="law-2528"></a>

### C.11 HIRELING PACKS

<a id="law-2529"></a>

C.11.1 **Booklets.**

Learning to Play Hirelings.

<a id="law-2530"></a>

C.11.2 **Cardboard Pieces.**

3 Hireling Markers, 12 Control Markers. 3 Foothold Tokens in Infrastructure Pack. 6 hireling Cache services in Compute and Data Pack. 4 Resource Sites and 5 Orbital Beacon tokens in Frontiers Pack.

<a id="law-2531"></a>

C.11.3 **Wooden Pieces.**

1 Courier Pawn, 4 Signal Agitator processes, 4 Link Blocker processes in AT&T Pack. 8 Expedition processes, 6 Spy processes, and 1 Protector Pawn in Infrastructure Pack. 6 Carrier processes, 6 Custodian processes, and 5 Band processes in Compute and Data Pack. 10 Orbital processes, 8 Sentinel processes, and 9 Proxy processes in Frontiers Pack.

<a id="law-2532"></a>

C.11.4 **Cards.**

3 Hirelings.

<a id="law-2533"></a>

C.11.5 **Other.**

1 Control Die.



<a id="law-2534"></a>

## G. Glossary

<a id="law-2535"></a>

### G.1 ABILITY

A persistent effect of a faction as listed at the top of its faction board and in its Faction Rules and Abilities section, or a persistent effect of a hireling as listed on its hireling card (H.2.2).
([H.2.2 - Ability ([ability]).](#law-194))

<a id="law-2536"></a>

### G.2 ADJACENT

A node is adjacent to all other nodes linked to it by a link. An off-grid region is adjacent to all nodes that touch it without crossing a link, and it is adjacent to all off-grid regions that are separated by only one link, except on the Switchboard map (M.3.4).
([M.3.4 - Switchboard off-grid regions.](#law-208))

<a id="law-2537"></a>

### G.3 SERVICE

A square cardboard piece owned by its faction or hireling.

<a id="law-2538"></a>

### G.4 CANNOT

See 1.1.2. The term cannot is absolute. It cannot be overridden unless explicitly instructed.
([1.1.2 - Use of CANNOT.](#law-78))

<a id="law-2539"></a>

### G.5 DISCARD

Place the prompted card in the shared Discard pile. If it is a monopoly card, place it near the map instead (3.3.3). [Virus](#law-300) [SpaceX](#law-1967)
([3.3.3 - Using monopoly cards.](#law-33))

<a id="law-2540"></a>

### G.6 DRAW

Take a card into your hand. If drawing from a deck or pile, take the top card unless otherwise specified. If no source is specified, take it from the Deck (2.1). [SpaceX](#law-1967)
([2.1 - Cards](#law-19))

<a id="law-2541"></a>

### G.7 EFFECT

Anything that changes the game, including persistent effects, faction abilities, and actions.

<a id="law-2542"></a>

### G.8 ENEMY

Any other player that you are not in a coalition with (9.2.8), or a hireling that is in the supply or held by an enemy player.
([9.2.8 - monopoly cards and Coalitions.](#law-229))

<a id="law-2543"></a>

### G.9 ENEMY PIECE

A faction piece of an enemy player or a hireling piece of an enemy hireling, except while you're treating the piece as your own for rule *(leased AT&T processes, controlled hirelings, etc.)*. *(modules cannot be enemy pieces.)*

<a id="law-2544"></a>

### G.10 FACTION PIECE

All the processes, pawns, services, and tokens listed on the back of a faction board. *(modules are not faction pieces.)* See 1.5.2.
([1.5.2 - Starting Faction.](#law-87))

<a id="law-2545"></a>

### G.11 OFF-GRID REGION

An area on the map enclosed by links and nodes.

<a id="law-2546"></a>

### G.12 FORCE

See 1.5.5.
([1.5.5 - Use of FORCE.](#law-90))

<a id="law-2547"></a>

### G.13 MODULE

A square cardboard piece showing a module ([Network Interface], [Exploit], [Debugger], etc.) that is not owned by any faction.

<a id="law-2548"></a>

### G.14 MAP

See 2.2.
([2.2 - nodes and links](#law-20))

<a id="law-2549"></a>

### G.15 MAP EDGE

The single closed loop of nodes and links that define the map boundary, including closed links on the Firewall map.

<a id="law-2550"></a>

### G.16 MATCHING

Of the same suit.

<a id="law-2551"></a>

### G.17 LINK

A white link between two nodes.

<a id="law-2552"></a>

### G.18 PAWN

A wooden figure owned by its faction or hireling.

<a id="law-2553"></a>

### G.19 PIECE

Any component—service, token, process, pawn, module, marker, and so on.

<a id="law-2554"></a>

### G.20 PLACE

Take the prompted piece from the prompted source and put it in the prompted destination. Usually, no source is specified—in this case, take it from its supply, or take the leftmost prompted piece if it is on a track. Put is shorthand for Place.

<a id="law-2555"></a>

### G.21 PLAY AREA

The area around your faction board. Cards in it can only be spent, discarded, or used for other purposes if explicitly instructed.

<a id="law-2556"></a>

### G.22 RANDOM

When referring to a card, choose one at random without looking at them at all.

<a id="law-2557"></a>

### G.23 REPLACE

Remove the prompted piece and place the other prompted piece in the location from which the first was removed. To do so, you must be able to complete both steps. *(For example, enemies of Microsoft cannot replace a Microsoft process at Microsoft HQ.)*

<a id="law-2558"></a>

### G.24 REMOVE

Take the prompted piece from the prompted source and return it to the prompted destination. Usually, no destination is specified—in this case, return it to its owner's supply, return it to the rightmost empty space of its track it has one, or remove it permanently otherwise. *(modules are removed permanently.)*

<a id="law-2559"></a>

### G.25 REVEAL

Place the prompted card face up in your play area. Usually, no source is specified—in this case, take it from your hand.

<a id="law-2560"></a>

### G.26 BACKBONE

A blue link between two nodes.

<a id="law-2561"></a>

### G.27 ABANDONED HOST

Piece covering an "R" slot in a node (2.2.4).
([2.2.4 - abandoned hosts.](#law-43))

<a id="law-2562"></a>

### G.28 RULE

A player rules a node if they have more total processes and services in it than each other player. *(Tokens and pawns do not contribute to rule.)* If there is a tie between players in a node, no one rules it.

<a id="law-2563"></a>

### G.29 SHOW

Let the prompted player see the prompted piece.

<a id="law-2564"></a>

### G.30 SLOT

White box in a node 2.2.3.
([2.2.3 - Slots.](#law-42))

<a id="law-2565"></a>

### G.31 SPEND

See Discard. *(These terms are equivalent, but spend is used in contexts with choice.)*

<a id="law-2566"></a>

### G.32 SUPPLY

The collection of pieces that is not on a faction board or the map. The module supply is the collection of modules on the map.

<a id="law-2567"></a>

### G.33 SWAP

Switch the locations of the two prompted pieces. *(This ignores* MOVE and PLACE *restrictions, such as Botnet’s Lockout and Microsoft HQ.)*

<a id="law-2568"></a>

### G.34 TOKEN

A circular cardboard piece owned by its faction or hireling.

<a id="law-2569"></a>

### G.35 TREAT

The prompted thing takes on the properties of the second prompted thing. While you treat enemy pieces as your own for rule, they are not enemy pieces, but they are still faction pieces of that enemy player. *(For example, AT&T processes you have leased are not enemy pieces to you, but they are still AT&T faction pieces.)*

<a id="law-2570"></a>

### G.36 PROCESS

A wooden figure owned by its faction or hireling. *(The Worm pawn is not a process and cannot be removed.)*



<a id="law-101"></a>

## H. Hirelings

<a id="law-188"></a>

### H.1 GAINING AND LOSING HIRELINGS

<a id="law-189"></a>

H.1.1 **Gaining from Supply.**

When a player's score marker enters a space with a hireling marker, they take the hireling marker and place it below their Sync *(as a reminder)*. At the end of their turn, they take any hireling card from the supply, roll for control, and flip over the hireling marker.

<a id="law-190"></a>

H.1.2 **Rolling for Control.**

When a player gains a hireling card, they roll the control die and place control markers on the hireling card equal in number to the die roll. They count only the gold die pips if they have the most points or are tied for the most; they count all the die pips otherwise *(including if they have activated a monopoly card)*.

<a id="law-191"></a>

H.1.3 **Gaining from Another Player.**

At the end of a player's turn, they must remove one control marker from each hireling card they gained on previous turns. Then, they must give each hireling card they control that has no control markers, along with a hireling marker, to any other player *(even the player with the highest score)*. That player puts the hireling marker below their Sync *(as a reminder)* and immediately rolls for control.

<a id="law-192"></a>

### H.2 ABILITIES AND ACTIONS

Hirelings have various actions and abilities, as shown by unique icons. Actions and abilities that start with "controller:" are gained by the hireling's controller.

<a id="law-193"></a>

H.2.1 **When-Hired Action ([hired]).**

When they take control of the hireling, the controlling player must take this action.

<a id="law-194"></a>

H.2.2 **Ability ([ability]).**

This ability is always active or it specifies when it happens.

<a id="law-195"></a>

H.2.3 **Start-of-Init Action ([init]).**

At the start of their Init, the controlling player must or may take this action, as the action describes.

<a id="law-196"></a>

H.2.4 **Once-Per-Run Action ([run]).**

Once in their Run, the controlling player may take this action.

<a id="law-197"></a>

### H.3 RULES

<a id="law-198"></a>

H.3.1 **Rule.**

A hireling's controller treats hireling pieces as their own only for rule. *(The controller can rule a node even with hirelings alone.)* Uncontrolled hirelings can rule nodes as if they were players.

<a id="law-199"></a>

H.3.2 **Enemy Status.**

A hireling is an enemy to players other than its controller and players in coalition with its controller.

<a id="law-200"></a>

H.3.3 **Separate Pieces.**

Hireling pieces are not the controller's faction pieces. *(So, the AWS cannot count them as AWS pieces to enable a Managed Service, Scale AI cannot remove them to Deploy, etc.)*

<a id="law-201"></a>

H.3.4 **Separate Actions.**

A hireling's Move or Battle actions can only move or battle with the hireling's pieces and cannot include the controller's pieces. Hirelings cannot take actions in other ways *(such as from their controller's Move actions, Remote Code Execution, or the Worm's Allied Relationship)*.

<a id="law-202"></a>

H.3.5 **Separate Effects.**

Hirelings cannot use their controller's abilities, compiled persistent effects, or interrupt cards. *(So, a hireling could not use VPN while moving, and the Link Blockers could not be placed on a backbone. A hireling's controller could not play an interrupt card while battling with the hireling.)*

<a id="law-203"></a>

H.3.6 **No Scoring from Removal.**

A hireling's controller does not score points if their hireling removes an enemy piece *(usually in battle)*. *(Players can still score points by removing hireling services and tokens, even when defending in battle against the hireling. Players still score as normal if the Signal Agitators force that player's faction pieces to battle.)*

<a id="law-204"></a>

H.3.7 **Weird Stuff.**

If you move hireling processes into a node with a GNU Adoption token or remove a GNU Adoption token by using a hireling, this does trigger Copyleft. *(These effects refer to a "player moving" or "player removing.")*



<a id="law-2169"></a>

## K. Dancing Bears Cell Profiles

<a id="law-2170"></a>

### K.1 THIEF

<a id="law-2182"></a>

K.1.1 **Starting modules.**

Start with [Network Interface], [RAM].

<a id="law-2194"></a>

K.1.2 **Ability.**

After you Acquire, you may move the Thief.

<a id="law-2171"></a>

### K.2 BUILDER

<a id="law-2183"></a>

K.2.1 **Starting modules.**

Start with [RAM], [Compiler].

<a id="law-2195"></a>

K.2.2 **Ability.**

After you Bootstrap, draw 1 card.

<a id="law-2172"></a>

### K.3 RANGER

<a id="law-2184"></a>

K.3.1 **Starting modules.**

Start with [Exploit], [Debugger].

<a id="law-2196"></a>

K.3.2 **Ability.**

Once per turn, as an action, you may flip any module down to Assault, Skirmish, or Escape.

<a id="law-2173"></a>

### K.4 VAGRANT

<a id="law-2185"></a>

K.4.1 **Starting modules.**

Start with [CPU], [Data Cache].

<a id="law-2197"></a>

K.4.2 **Ability.**

Once per turn, as an action, you may flip any module down to Mobilize, Cache, or Bootstrap.

<a id="law-2174"></a>

### K.5 ARBITER

<a id="law-2186"></a>

K.5.1 **Starting modules.**

Start with [Exploit], [Data Cache].

<a id="law-2198"></a>

K.5.2 **Ability.**

In Assault battles, you may take 1 extra hit to deal 1 extra hit. *(Do this after rolling the dice.)*

<a id="law-2175"></a>

### K.6 SCOUNDREL

<a id="law-2187"></a>

K.6.1 **Starting modules.**

Start with [Debugger], [CPU].

<a id="law-2199"></a>

K.6.2 **Ability.**

When you Skirmish, you may instead move from a node before the battle. If you do, do not ignore 1 hit.

<a id="law-2176"></a>

### K.7 ADVENTURER

<a id="law-2188"></a>

K.7.1 **Starting modules.**

Start with [Compiler], [Data Cache].

<a id="law-2200"></a>

K.7.2 **Ability.**

After you place a Persistence token at an abandoned host, draw 1 card.

<a id="law-2177"></a>

### K.8 RUNNER

<a id="law-2189"></a>

K.8.1 **Starting modules.**

Start with [Network Interface], [Debugger].

<a id="law-2201"></a>

K.8.2 **Ability.**

When you Dash, you may move the Runner up to three times *(instead of two)*, ignoring rule.

<a id="law-2178"></a>

### K.9 RONIN

<a id="law-2190"></a>

K.9.1 **Starting modules.**

Start with [Network Interface], [Exploit].

<a id="law-2202"></a>

K.9.2 **Ability.**

When you Assault, the Ronin may move before the battle.

<a id="law-2179"></a>

### K.10 CHEAT

<a id="law-2191"></a>

K.10.1 **Starting modules.**

Start with [Network Interface], [CPU].

<a id="law-2203"></a>

K.10.2 **Ability.**

As an action, you may flip two modules down to take any module action.

<a id="law-2180"></a>

### K.11 GLADIATOR

<a id="law-2192"></a>

K.11.1 **Starting modules.**

Start with [Exploit], [Compiler].

<a id="law-2204"></a>

K.11.2 **Ability.**

When you Assault, draw 1 card at the start of battle.

<a id="law-2181"></a>

### K.12 SHIELD

<a id="law-2193"></a>

K.12.1 **Starting modules.**

Start with [Debugger], [RAM].

<a id="law-2205"></a>

K.12.2 **Ability.**

In Escape battles, you may deal 1 less hit, even if you are dealing no hits, to ignore 1 rolled hit you take. *(Do this after rolling the dice.)*



<a id="law-102"></a>

## L. Landmarks

<a id="law-244"></a>

### L.1 GENERAL RULES

<a id="law-245"></a>

L.1.1 **Safety.**

Landmarks cannot be battled, moved, covered, or removed, unless noted explicitly by a landmark.

<a id="law-246"></a>

L.1.2 **Ownership.**

Landmarks are not owned by anyone and are not enemy pieces.



<a id="law-99"></a>

## M. Maps

<a id="law-2148"></a>

### M.1 CAMPUS MAP

No special rules.

<a id="law-139"></a>

### M.2 BACKBONE MAP

<a id="law-247"></a>

M.2.1 **Backbone Boundary.**

The backbone divides off-grid regions *(as printed links do)*.

<a id="law-140"></a>

### M.3 SWITCHBOARD MAP (INFRASTRUCTURE)

<a id="law-205"></a>

M.3.1 **Setup Modifications.**

Place the Shuttle piece in the corner node that is also a Switchboard node.

<a id="law-206"></a>

M.3.2 **The Switchboard.**

The Switchboard is in the center of the map. The Switchboard is treated as backbones linking each Switchboard node to each other Switchboard node. The Switchboard divides off-grid regions.

<a id="law-207"></a>

M.3.3 **Switchboard nodes.**

Nodes touching the Switchboard *(not separated by an off-grid region)* are Switchboard nodes.

<a id="law-208"></a>

M.3.4 **Switchboard off-grid regions.**

Off-grid regions touching the Switchboard are Switchboard off-grid regions. Each Switchboard off-grid region is adjacent to its two neighboring Switchboard off-grid regions *(separated by one Switchboard node)*.

<a id="law-209"></a>

M.3.5 **The Shuttle.**

Use [Shuttle travel](SUPPLEMENTS.md#shuttle-travel). On this map, a Shuttle move can go to any other Switchboard node.

<a id="law-141"></a>

### M.4 FIREWALL MAP (INFRASTRUCTURE)

<a id="law-248"></a>

M.4.1 **Setup Modifications.**

Place the 6 closed link markers to cover the 6 links printed in the darker color. Place the Relay Tower piece in the central node showing two towers.

<a id="law-249"></a>

M.4.2 **Closed links.**

A link covered with a closed link marker is a closed link. Nodes linked by a closed link are not adjacent, and pieces *(such as Link Blockers)* cannot be placed on closed links. Closed links enclose and divide off-grid regions as if they were links *(so the Worm can use [Hop](#law-465) across them)*.

<a id="law-250"></a>

M.4.3 **Removing Closed links.**

Once per turn in their Run, a player can spend a card to remove a closed link marker from the game permanently and score one point. To remove it, that player must have any faction pieces in either node linked by the closed link marker.

<a id="law-251"></a>

M.4.4 **Relay Node and Relay Tower.**

The node marked with the Relay Tower piece is the Relay Node. At the end of a player's Sync, if that player rules the Relay Node, that player scores one point.

<a id="law-252"></a>

M.4.5 **off-grid regions.**

All areas on the Firewall map enclosed by links and nodes are off-grid regions, regardless of the artwork inside them.

<a id="law-2149"></a>

### M.5 OUTAGE MAP (FRONTIERS)

<a id="law-2151"></a>

M.5.1 **Setup Modification.**

Follow the subsection based on your player count. Then, place 2 abandoned hosts in the "R" slots with no numbers and 2 abandoned hosts in the "R" slots with the lowest showing numbers.

<a id="law-2153"></a>

I

**1–4 Players.**

Choose one site of each color in the [Outage overlay table](MAPS.md#overlay-sites) and cover each with its marker. Align open and disabled arms with the printed links.

<a id="law-2154"></a>

II

**5+ Players.**

Place Storage Hub at node 6, Compute Hub at node 13, and Network Hub at node 11. *(You can still place other landmarks as normal.)*

<a id="law-2152"></a>

M.5.2 **Outage nodes.**

An Outage node is no longer a node. Instead it only contains one or more links, and may include disabled links. Nodes linked by any number of open links in these nodes are adjacent.

<a id="law-2155"></a>

I

**Disabled links.**

Disabled links are not linked to the other links, but they enclose and divide off-grid regions as if they were links *(so the Worm can use [Hop](#law-465) across them)*.

<a id="law-2156"></a>

II

**Placing on links.**

Pieces that can be placed on links *(such as Link Blockers)* can be placed on any open link in the node, but not the point where its links link.

<a id="law-2150"></a>

### M.6 PARTITION MAP (FRONTIERS)

<a id="law-2157"></a>

M.6.1 **The Barrier.**

The Barrier is a movement link between its two endpoints. It separates the off-grid regions under it. A link passing beneath it keeps its own endpoints.

<a id="law-2158"></a>

M.6.2 **The Bridge Link.**

The Bridge Link is a link. The Bridge Link does not separate the off-grid regions under it.

<a id="law-2159"></a>

M.6.3 **Partition Sides.**

The partition sides do not separate the off-grid regions they are in.



<a id="law-100"></a>

## V. Worm Profiles

<a id="law-407"></a>

### V.1 THIEF

<a id="law-408"></a>

V.1.1 **Starting modules.**

Start with [Network Interface], [Scanner], [CPU], [Exploit].

<a id="law-409"></a>

V.1.2 **Special Action: Steal.**

Exhaust one [Scanner] to take a random card from a player with faction pieces in your node.

<a id="law-410"></a>

### V.2 RECYCLER

<a id="law-411"></a>

V.2.1 **Starting modules.**

Start with [Network Interface], [Scanner], [RAM], [Compiler].

<a id="law-412"></a>

V.2.2 **Special Action: Salvage.**

Exhaust one [Scanner] to take a card from the Discard pile whose suit matches your node. *(You can always take a Root card.)*

<a id="law-413"></a>

### V.3 RANGER

<a id="law-420"></a>

V.3.1 **Starting modules.**

Start with [Network Interface], [Scanner], [Debugger], [Exploit].

<a id="law-429"></a>

V.3.2 **Special Action: Hideout.**

Exhaust one [Scanner] to repair three modules. Then, immediately end Run and begin Sync.

<a id="law-414"></a>

### V.4 VAGRANT (AT&T)

<a id="law-421"></a>

V.4.1 **Starting modules.**

Start with [Data Cache], [Scanner], [Network Interface].

<a id="law-430"></a>

V.4.2 **Special Action: Instigate.**

Exhaust a [Scanner] to force a player *(even you)* to battle a player in your node. Treat removed services and tokens as if you removed them. *(Score one point per service or token of either player removed. Score Notoriety as normal.)*

<a id="law-415"></a>

### V.5 ARBITER (AT&T)

<a id="law-422"></a>

V.5.1 **Starting modules.**

Start with [Network Interface], [Scanner], [Exploit], [Exploit].

<a id="law-431"></a>

V.5.2 **Special Action: Protector.**

When defending in battle, before the roll, a faction may enlist the Arbiter if he's in the node of battle. If so, the Arbiter scores one point and adds all of his undamaged [Exploit] to the defender's maximum rolled hits. The Arbiter cannot enlist himself or be enlisted against himself.

<a id="law-416"></a>

### V.6 SABOTEUR (AT&T)

<a id="law-423"></a>

V.6.1 **Starting modules.**

Start with [Network Interface], [Network Interface], [Scanner], [Debugger].

<a id="law-432"></a>

V.6.2 **Special Action: Brick Node.**

Exhaust a [Scanner] and place it in your node to remove all enemy pieces there. Pieces cannot be placed in or moved into the node with the [Scanner]. *(You remain in this node. Once you move out, you cannot move back in. Compute Failure, Data Corruption, and Network Outage leave the [Scanner] in place because it is not an enemy piece.)*

<a id="law-417"></a>

### V.7 ADVENTURER (WORM PACK)

<a id="law-424"></a>

V.7.1 **Starting modules.**

Start with [Network Interface], [Scanner], [Compiler].

<a id="law-433"></a>

V.7.2 **Special Action: Improvise.**

Once per turn while taking the Run Subroutine action, you may treat one unexhausted module as any other module. When you exhaust it to complete the subroutine, also damage that module.

<a id="law-419"></a>

### V.8 JUMPER (WORM PACK)

<a id="law-428"></a>

V.8.1 **Starting modules.**

Start with [Data Cache], [Scanner], [Exploit], [Debugger].

<a id="law-435"></a>

V.8.2 **Special Action: Jump.**

Exhaust a [Scanner] to move only your Worm pawn *(not other pieces)* to any node *(even Hostile)* on the map, ignoring adjacency and links, without exhausting any [Network Interface].

<a id="law-418"></a>

### V.9 RONIN (WORM PACK)

<a id="law-425"></a>

V.9.1 **Starting modules.**

Start with [Network Interface], [Network Interface], [Scanner], [Exploit].

<a id="law-434"></a>

V.9.2 **Special Action: Swift Strike.**

You may exhaust a [Exploit] to deal an extra hit in battle *(after rolling)*.

<a id="law-2160"></a>

### V.10 CHEAT (FRONTIERS)

<a id="law-2161"></a>

V.10.1 **Starting modules.**

Start with [Network Interface], [CPU], [Debugger], [Scanner].

<a id="law-2162"></a>

V.10.2 **Special Action: Con.**

Once per turn, you may run a Subroutine by exhausting any two modules instead of the listed modules. Score or draw as usual, and refill the market. Then shuffle the completed Subroutine into the Subroutine deck.

<a id="law-2163"></a>

### V.11 GLADIATOR (FRONTIERS)

<a id="law-2164"></a>

V.11.1 **Starting modules.**

Start with [Network Interface], [Scanner], [Compiler].

<a id="law-2165"></a>

V.11.2 **Special Action: Duel.**

You may exhaust any module, damage it, and remove 1 enemy process from the Gladiator's node to draw 1 card. Do not go Hostile.

<a id="law-2166"></a>

### V.12 JAILOR (FRONTIERS)

<a id="law-2167"></a>

V.12.1 **Starting modules.**

Start with [Network Interface], [Debugger], [Scanner].

<a id="law-2168"></a>

V.12.2 **Special Action: Coerce.**

Once per turn, you may spend a card matching the Jailor's node to treat it as exhausting any module. After the action that it prompts or adds to, you lose 1 point. This action may interrupt actions on your turn. *(You may use it to repair, compile, aid, complete a Subroutine, and pay for AT&T Services.)*
