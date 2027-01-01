# How Nocturnia's map is generated

The city has no stored map and no edge. Any part of it can be produced on demand, and the same place always comes out the same, whichever way you drove there. The code is in `src/city.c`, with the hash and noise in `src/base.h`. To watch it work, open `map.html`.

Units are metres. x grows east, z grows south, y is up.

## The short version

1. The plane is divided into **districts** of about 240 m that interlock like a basket weave.
2. Each district is cut by streets into **blocks**.
3. Each block becomes buildings, a park, a plaza, a megatower or a parish church.
4. Built-up blocks are cut into **lots**, and each lot gets one building.
5. Signs, lamps and rooftops are added.

**Roads are never placed.** Every district and block is pulled in from its edges, and the road is the space left between them. So every block has road on all four sides, all roads connect, and no pathfinding is needed to guarantee it.

## Randomness without a sequence

An ordinary random generator depends on how many numbers were drawn before, so the city would depend on your route. Instead, every decision hashes *what it is about*:

```
H(channel, a, b) = sq(b, sq(a, sq(channel, seed)))      sq = squirrelHash
```

`a, b` are the integer indices of the thing being decided, such as a district. The **channel** is a number that names the decision, so two decisions about the same district are unrelated. The channels in use are listed at the top of `city.c`; a new decision needs a new one.

Cutting up a district or a block takes many decisions in a row. Each gets its own short random stream, seeded from its own hash and never shared with a neighbour.

Things that should change slowly across the city use **noise fields**: hashed values on a coarse grid, smoothly blended.

| Field | Size of its features | Controls |
|---|---|---|
| Height | about 1,100 m | How tall buildings are; white street lamps in tall areas, orange elsewhere |
| Neon | about 700 m | How many signs and neon outlines |
| Palette | about 1,300 m | Which of four neon colour sets: magenta and cyan, ember, acid, ice |

### There are no area types

What looks like a highrise or a lowrise area is the height field being high or low there. The three fields are independent sliders, so every mix occurs. A district reads each of them once, at its centre, so everything inside it matches and changes happen at the avenues.

| Height field | Typical building | Highest possible | Share of districts |
|---|---|---|---|
| 0 | 16 m | 25 m | 9% are exactly 0 |
| 0.5 | 35 m | about 100 m | 80% are in between |
| 1 | 70 m | about 290 m | 11% are exactly 1 |

Highrise areas feel like a separate type because the bonus that makes skyscrapers grows with the square of the field. The lamps do switch hard, at 0.5. Parks, plazas, megatowers and the district names on screen don't depend on any field.

## Step 1: districts

Start with a square grid of 240 m **cells**. A plain grid would have avenues running straight forever, so each piece of grid line is pushed sideways by 24 to 62 m (10% to 26% of a cell). Along a line the direction alternates, and that makes the cells interlock.

This is a real patch of seed 1. Each letter is one cell, and dots are a hub:

```
bbbbbbbbbbbbbbbbbbbbbCCCCCCCCCCC......KKKKKKKKKKKEEEEEEEEEEEEEEEEEEMMMMM
hhhIIIIIIIIIIIIIIIIIIjjjjjjjjjjjjjjjjjKKKKKKKKKKKllllllllllllllllllMMMMM
hhhIIIIIIIIIIIIIIIIIIjjjjjjjjjjjjjjjjjKKKKKKKKKKKllllllllllllllllllMMMMM
hhhIIIIIIIIIIIIIIIIIIjjjjjjjjjjjjjjjjjKKKKKKKKKKKllllllllllllllllllMMMMM
hhhIIIIIIIIIIIIIIIIIIjjjjjjjjjjjjjjjjjKKKKKKKKKKKllllllllllllllllllMMMMM
hhhIIIIIIIIIIIIIIIIIIjjjjjjjjjjjjjjjjjKKKKKKKKKKKllllllllllllllllllMMMMM
hhhIIIIIIIIIIIIIIIIIIjjjjjjjjjjjjjjjjjKKKKKKKKKKKllllllllllllllllllMMMMM
OOOppppppppppppppppppQQQQQQQQQQQQQQQQQKKKKKKKKKKKllllllllllllllllllMMMMM
OOOppppppppppppppppppQQQQQQQQQQQQQQQQQKKKKKKKKKKKllllllllllllllllllMMMMM
OOOppppppppppppppppppQQQQQQQQQQQQQQQQQKKKKKKKKKKKllllllllllllllllllMMMMM
OOOppppppppppppppppppQQQQQQQQQQQQQQQQQrrrrrrrrrrrrrrrrrrrSSSSSSSSSSttttt
OOOppppppppppppppppppQQQQQQQQQQQQQQQQQrrrrrrrrrrrrrrrrrrrSSSSSSSSSSttttt
OOOppppppppppppppppppQQQQQQQQQQQQQQQQQrrrrrrrrrrrrrrrrrrrSSSSSSSSSSttttt
```

**Hubs.** Where both lines jog at the same corner, they leave a small rectangle that no cell covers. That becomes a district of its own. About one corner in seven has one.

**Long avenues.** Consecutive pieces of a line can share the same push, which forms a straight **run** of 1, 3 or 5 cells (roughly 40%, 40% and 20% of runs). The longest straight is about 1.3 km. Runs always have an odd length, because that keeps the alternation intact where one run meets the next; an even run would make cells overlap.

**Neighbours agree without talking.** Each cell edge is computed from the edge's own indices (`edge_x`, `edge_z`), so the cells on both sides get the same answer. Anything two districts share must follow this rule.

Each district is then pulled in by 14 m on every side, which leaves 28 m avenues between them.

## Step 2: streets and blocks

`split` cuts a district in two with a street, then cuts each half again, until the pieces are block-sized.

- Streets get narrower with each level: 16 m for the first cut, 12 m for the second, 9 m after that.
- Long pieces are cut across. A cut falls between 30% and 70% of the available range.
- A cut never leaves a piece narrower than 23 m. (The smallest hubs start out at 20 m and are never cut.) Pieces over 93 m are always cut if there is room; smaller ones may be, and the smaller they are, the more likely they are to be left alone.
- Where it can, a cut stays 26 m clear of any avenue that ends against the district, so the avenue doesn't carry on through it as a street.

## Step 3: what a block becomes

The first rule that matches wins:

| Block | Rule | Share of blocks |
|---|---|---|
| Church | It is the parish's church site (see below) | 0.7% |
| Megatower | A landmark point falls on the block or its half of the surrounding roads, and the block is over 34 m on its short side | 0.3% |
| Plaza | It is in a hub and under 52 m on its long side | 0.4% |
| Park | A 7% roll | 7% |
| Buildings | Everything else | 92% |

**Landmark points** keep megatowers rare but never far away: the world has a second grid of 900 m squares, and each has an 85% chance of holding one point at a hashed position. Points that land on a block too narrow for a tower are ignored.

Shares were measured over 10,000 chunks of seed 1. Blocks cover about 56% of the ground, and roads the rest.

### Parishes and churches

A **parish** is 3 × 3 cells with their hubs, about 720 m across, so its borders run along avenues. Each has exactly one church.

1. In 65% of parishes, the hubs get the first chance. A hub qualifies if the church would keep over 80% of its intended size there, and the best one wins. It then stays uncut, as an island for the church.
2. Otherwise a hash picks one of the nine cells. Its blocks are cut as usual, and the church takes the one that keeps it biggest; among equals, the smallest.

About 40% of churches end up on hubs. A site depends only on the parish's own indices, edges and height field, so any chunk can work it out alone. `church_site(a, b)` returns it. Both maps mark churches from the block kind, so the minimap only shows one once it is in range.

The height field sets the size smoothly, and the type at two thresholds:

| Height field | Church |
|---|---|
| Up to 0.33 | Village church: one tower by the door, a churchyard with trees |
| 0.33 to 0.66 | Town church: longer, with a transept |
| Over 0.66 | Cathedral: side aisles, twin towers, buttresses and a spire over the crossing |

A church shrinks to fit a tight site, but its height gives way less than its footprint. Where the ground runs east to west, the altar is at the east end.

Pitched roofs and spires are ordinary boxes that the vertex shader narrows towards the top.

## Step 4: lots and buildings

A built-up block loses 4 m on each side to the pavement. The rest is cut in two repeatedly until no piece is longer than a limit, which is drawn anew each time between 26 and 44 m. In 30% of cuts a 2.5 m gap is left between the halves. Each lot remembers which of its sides still face a street, because only those get signs.

Each lot gets one building made of stacked boxes:

- **Height** is a base of 10 to 36 m scaled by the height field, plus a rare large bonus in tall areas. It is capped at nine times the lot's short side, so nothing becomes a needle.
- **Low buildings**, and some tall ones, are a single box. The others get a podium with one to three narrower tiers on top.
- **Megatowers** take the whole block inside its pavement, with four to six tiers, 260 to 450 m tall plus a mast, with giant screens on all four sides.

Windows aren't part of the map. The shader draws them from the building's seed.

## Step 5: details

- **Signs** on street-facing walls: light strips above the shops, vertical signs and billboards, with density set by the neon field.
- **Street lamps** about every 27 m along each kerb.
- **Rooftops:** equipment boxes, and masts with red beacons.
- **Parks** get scattered trees. **Plazas** get a hologram on a plinth.
- **Road markings** stop short of junctions, and streets get a zebra crossing at each end.

## Chunks

The game asks for one **chunk** at a time with `gen_chunk(i, j)`. A chunk is cell (i, j), the hub at its north-west corner, and the avenues along its west and north sides. It returns:

| Output | Used for |
|---|---|
| Boxes | Drawing: position, size, kind, seed and colour |
| Lights | The light grid that lights the streets |
| Roads | Traffic |
| Blocks | Kerbs, the minimap and `map.html` |
| Solid rectangles | Collisions |

All coordinates are relative to the chunk's own grid square (`i * 240, j * 240`), so the numbers stay small and exact anywhere. A chunk takes about 0.02 ms, so the game regenerates freely and never saves anything. Cell indices are 32-bit, so the city ends about 515 billion metres from the start.

## Changing it safely

1. Hash integers that identify the thing, on a channel of its own. Never hash raw positions.
2. Never read a neighbouring district's contents. Its edges are fine, because they are cheap to compute.
3. Compute anything shared from the shared thing's own indices.
4. Keep districts tiling and every block inset on all four sides. That is what keeps the roads connected.
5. Draw at most one random number per statement. C doesn't say in which order a call's arguments are worked out, and clang (web) and gcc (native) do differ, so `box(rng(r), rng(r))` would build two different cities.

Adding a random draw in the middle of a stream shifts every draw after it, so existing seeds will look different there.

Run `cmake --build build --target test` after every change. It checks, for three seeds, near the start and 4.8 billion metres out, that districts tile without gaps or overlaps, blocks never overlap, buildings stay inside their blocks, all roads connect, every parish has exactly one church, and the same chunk always comes out the same.
