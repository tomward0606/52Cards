# 52 Cards: endgame design

Status: **built** (version 1.1). §11 lists where the game differs from
this proposal. All timings come from the balance simulator (`52cards_sim`)
running the game's real rules; §9 lists how.

## 1. The problem

Today the first perfect deck arrives after about 1 h 40 min, and then the
game runs out of things to do:

- Maxing the remaining upgrades takes about 45 more minutes, with no goal
  beyond the numbers.
- At max levels a perfect deck comes every ~8 seconds (15% a deal, ~50 deals
  a minute). The game's one big moment turns routine.
- "Keep shuffling" on the win screen leads nowhere.

## 2. Goals

1. **The first perfect deck becomes the start of something**, not the end.
2. **Every run replays the core fantasy**: odds falling from 1 in 8.07×10⁶⁷
   to "any moment now", ending with a perfect deck.
3. **Each run is clearly faster than the last, but never trivial.** The
   floor is ~10 minutes to the first perfect deck, so the odds arc still
   plays out.
4. **Each run ends in a choice.** Seal now, or finish the deck for more.
5. **About 9 more hours of play** before the long tail (§7), roughly five
   times the first run.
6. **It fits the existing code.** One new currency, one new state struct, and
   multipliers on the existing economy. No new shuffle rules.

## 3. The loop

```
 New deck ──► shuffle, earn, upgrade ──► FIRST PERFECT DECK
    ▲                                        │
    │                       (optional) finish the deck: more perfect decks
    │                                        │
    └── spend Seals in the Workshop ◄── SEAL THE DECK (+10 to +20 Seals)
```

**Sealing a deck** is the prestige reset. You can seal once the current deck
has dealt at least one perfect deck.

- **Resets:** points, all upgrade levels, Auto-Deal, and the run's records.
- **Keeps:** Seals, Workshop talents, the Collection (§6), lifetime records,
  cosmetics and settings.

The sealed deck goes onto a shelf in the Collection, labelled with its run
time. A short ceremony plays: confetti, a "Deck sealed" banner, Mochi the
cat sitting up, and the odds readout sliding back. The next run starts at
"1 in 8.07×10⁶⁷" again.

## 4. Seals

```
Seals for sealing a deck = 10 + min(10, ⌊(perfect decks this run − 1) / 5⌋)
```

- **10 for the perfect deck itself.** Sealing right away is always allowed
  and always worth it.
- **+1 for every 5 further perfect decks, up to +10** (51 perfect decks in
  total). The Records panel shows this as a **Seal bonus** meter.
- **The cap matters.** At max levels perfect decks keep coming forever, so
  without a cap, leaving the game running would always beat playing.
- **The post-perfect stretch gets a purpose.** Earning the full bonus needs
  the upgrades near max: about +40% run time in run 1, and only a few
  minutes in late runs. The choice is real: short session, seal now; longer
  session, fill the meter.
- **Seals are not based on points**, so talents that multiply points (§5)
  can't inflate the currency that buys them.

## 5. The Workshop (talents)

These are permanent upgrades bought with Seals. Each is shown with what it
does to the next run's predicted time.

| Talent | Levels | Effect | Seal costs | Total |
|---|---|---|---|---|
| **Old Habits** | 1 | Start every deck with Auto-Deal | 4 | 4 |
| **Big Tips** | 6 | All points ×1.5, ×2, ×2.5, ×3, ×4, ×5 | 6, 12, 18, 25, 32, 40 | 133 |
| **Bulk Discount** | 6 | All upgrade prices −10% … −60% | 5, 8, 12, 16, 20, 25 | 86 |
| **Warm Hands** | 3 | Start with Quick Hands at level 3, 6, 9 | 5, 8, 12 | 25 |
| | | | | **248** |

Rules that keep this healthy:

- **Talents speed up the economy only.** They never raise the 15% ceiling or
  change the shuffle. Every run peaks at the same odds, and the odds formula
  and the existing tests stay valid.
- **Run length tracks one number**, the economy multiplier E = (point
  multiplier) ÷ (price factor). Simulated medians:
  - E = 1: 100 min
  - E = 1.5: 69 min
  - E = 2: 53 min
  - E = 3: 37 min
  - E = 6: 20 min
  - E = 12.5: 10 min
  - E = 26.7: 5 min

  The fitted rule is time ≈ 100 min × E^−0.9.
- **The full tree stops at E = 12.5**, which gives ~10-minute runs, the
  floor from §2. Big Tips ×8 would allow 5-minute runs, but a 5-minute run
  is mostly the opening seconds sped past, so it is deliberately not
  offered.

### Projected campaign

Assumptions: the player fills the Seal bonus each run (20 Seals; finishing
costs ~40% extra time), and buys the talent with the best speed-up per Seal.

| Run | Economy × | First perfect | Run incl. finishing | Total so far | Buys afterwards |
|---|---|---|---|---|---|
| 1 | 1.00 | 100 min | 140 min | 2.3 h | Old Habits, Big Tips ×1.5, Bulk Discount −10%, Warm Hands 1 |
| 2 | 1.67 | 63 min | 88 min | 3.8 h | Big Tips ×2, Warm Hands 2 |
| 3 | 2.22 | 49 min | 68 min | 4.9 h | Warm Hands 3, Bulk Discount −20% |
| 4 | 2.50 | 44 min | 61 min | 6.0 h | Big Tips ×2.5 |
| 5 | 3.12 | 36 min | 50 min | 6.8 h | Bulk Discount −30% |
| 6 | 3.57 | 32 min | 45 min | 7.5 h | Bulk Discount −40% |
| 7 | 4.17 | 28 min | 39 min | 8.2 h | Bulk Discount −50% |
| 8 | 5.00 | 23 min | 33 min | 8.7 h | Bulk Discount −60% |
| 9 | 6.25 | 19 min | 27 min | 9.2 h | Big Tips ×3 |
| 10 | 7.50 | 16 min | 23 min | 9.6 h | (saving up) |
| 11 | 7.50 | 16 min | 23 min | 9.9 h | Big Tips ×4 |
| 12 | 10.0 | 13 min | 18 min | 10.2 h | (saving up) |
| 13 | 10.0 | 13 min | 18 min | 10.5 h | Big Tips ×5 |
| 14 | 12.5 | 10 min | 14 min | 10.8 h | tree complete |

The first sealed deck already buys four talents, so run 2 is visibly faster.
The steady stretch (runs 4–9) gives one or two purchases per run. Two
"saving up" runs near the end are acceptable because those runs are short.
The projection ignores Old Habits and Warm Hands, which mostly speed up the
first minutes, so the real curve is a little faster.

## 6. The Collection

A new screen, reached from the title screen and the pause menu:

- **The shelf.** One sealed deck box per run, each with its run number, time
  to the first perfect deck, perfect decks dealt and any House Rule. Hovering
  a box shows its full record. The fastest run gets a gold seal.
- **Cosmetics.** Card backs and table colours, earned at milestones (first
  seal, 5 seals, 10 seals, each House Rule, and a sub-15-minute run). Pick
  one per deck from the Collection; it is purely visual.
- **Lifetime records.** Total decks sealed, total perfect decks, and best
  run time.

## 7. House Rules (challenges)

These unlock after sealing 3 decks. A House Rule is an optional restriction
for one run. Completing it means sealing a deck that was dealt under the
rule, and pays a one-time reward of Seals plus a cosmetic. Rewards add
**+75 Seals** in total, about four runs' worth, which shortens the projected
campaign by roughly three runs for players who take them on.

| House Rule | Restriction | Best possible odds | Simulated length, mid-tree (E = 6) | Reward |
|---|---|---|---|---|
| **Court Holiday** | No court-card upgrades | 4.4% | 28 min (vs 20 normally) | 15 Seals + "Jester" card back |
| **Tight Budget** | Upgrade prices ×3 | 15% | 53 min | 15 Seals + "Ledger" table |
| **Low Ceiling** | Suits stop at level 16 | 1 in 2,222 | not simulated: ~45–60 min estimated (about 2,200 deals at ~1.2 s once maxed) | 20 Seals + "Midnight" card back |
| **Hands On** | No Auto-Deal | 15% | like a normal run, but every deal is a press of Space | 10 Seals + "Gold leaf" card back |
| **Slow Hands** | No Quick Hands (11 s deals) | 15% | 2 h 12 min | 15 Seals + "Hourglass" table |

The odds column was checked with the exact formula. A rule that can't be
finished in reasonable time was rejected: for example, "one suit never
upgraded" peaks at 1 in 6.6 million, about three months of dealing.

## 8. After the tree: the long tail

- **Best run time.** The collection's gold seal is a goal in itself once
  runs reach 10 minutes. Luck is a big part of it, which suits the theme.
- **Daily Deck.** A run with a fixed seed and fixed talents (none), the same
  for everyone that day. It keeps a local record of the best time, and could
  move to Steam leaderboards later.
- **Expansion (later): the Joker deck.** A 54-card deck with two jokers in
  the target order, with its own upgrade for jokers. It needs a new card
  type and art, so it doesn't belong in the first endgame update.

Alternatives considered and rejected for now:

- **Seals based on points earned** (the classic incremental formula). It
  inflates with Big Tips and rewards idling without limit.
- **New target orders** (by rank, alternating colours). The sort stage and
  upgrades are built around suit sections, and rank order would leave the
  number ranks with no upgrade. This would need a new upgrade family, so it
  is a better fit for an expansion.
- **Offline progress.** It is compatible with this design (a "while you
  were away" summary at the current deal rate), but it is a separate
  decision.

## 9. Building it

**Core (`src/core`):**

- A `Meta` struct holding Seals, talent levels, the sealed-deck records,
  completed House Rules, the active rule and cosmetics.
- A `Modifiers` struct derived from `Meta`, applied in three places:
  - `upgradeCost` (price factor, ×3 for Tight Budget)
  - `scoreDeal` totals (point multiplier)
  - `maxLevel` / purchase checks (House Rules, starting levels)
- `sealDeck()` performs the reset (what clears and what stays, per §3).
- Save keys under `meta.*`. A missing key means zero, so existing saves load
  unchanged as "no decks sealed yet".

**Game (`src/game`):**

- The Win screen gains **Seal this deck (+N)** next to *Keep shuffling*,
  behind a confirm dialog that lists what resets.
- The Records panel shows the Seal bonus meter, and the pause menu gets a
  **Seal deck** entry once it is allowed.
- New overlays: the Workshop (talent rows in the existing upgrade-row style)
  and the Collection (the shelf).
- The sealing ceremony: gather, stamp, then a fresh row.

**Tools and tests:**

- `52cards_sim --talents …` and `--rule …`, so the tables above can be
  regenerated from the real code instead of approximated.
- Unit tests:
  - the Seal formula and its cap
  - what resets and what stays
  - modifiers in costs and scores
  - House Rules blocking purchases
  - save round-trips, including loading an old save
- Scripted tests: seal a deck, buy a talent, start a House Rule.

The estimate is 700–900 lines across core, game and tests.

**How the numbers here were made:**

- Run lengths: `52cards_sim --runs 80 --strategy value`, with the point
  values and prices scaled through `--set` to match each talent combination.
- House Rules: same setup with 40 runs at E = 6, removing court upgrades,
  tripling prices, or fixing the deal speed.
- Odds: `perfectProbability` at the stated levels.
- The campaign table: the fitted time rule from §5, with greedy purchases.

## 10. Open questions

1. Names: "Seals", "Workshop", "House Rules". Alternatives would fit the
   theme as well.
2. Should one late talent be allowed to raise the 15% ceiling (say, to 20%)?
   That makes late runs feel stronger but changes the odds arc.
3. Offline progress: yes or no?
4. Daily Deck in the first update, or later?

## 11. As built

The game follows §3–§7 with these differences:

- **Cosmetics are card backs only.** The "Ledger" and "Hourglass" rewards
  are card backs rather than table colours, for nine backs in all:
  Classic; Wax (first sealed deck); Shelf (ten sealed decks); Swift (a
  perfect deck within 15 minutes of a new deck); and one for each House
  Rule. The back is picked in the Collection and draws on every face-down
  card.
- **No `Modifiers` struct.** `priceOf`, `levelCap` and
  `pointMultiplier(GameState)` in `src/core/rules.cpp` read `Meta`
  directly. `sealDeck(GameState&, nextRule)` does the reset and returns the
  Seals paid.
- **The House Rule is chosen when sealing**, in the confirm dialog
  (left/right or click), and applies to the next deck. While a rule is
  active, the blocked upgrades show **RULE** and their tooltips explain why.
- **The ceremony** is a "DECK SEALED" banner with confetti and the suit
  chime, after which the Workshop opens.
- **Not built yet:** table colours, the Daily Deck (§8), and the
  simulator's `--talents` / `--rule` options. The tables in §5 and §7
  still come from the `--set` approximations in §9.

![The Workshop after the first sealed deck](screenshots/workshop.png)

![Choosing a House Rule while sealing](screenshots/seal-house-rule.png)

**Where it lives:**

| Part | Files |
|---|---|
| Rules: Seals, talents, House Rules, prices, caps | `src/core/rules.hpp`, `src/core/rules.cpp` |
| Save (version 2, `meta.*` keys; version 1 saves load as "no decks sealed") | `src/core/save.cpp` |
| Win screen, seal dialog, Workshop, Collection, pause entries | `src/game/menus.cpp` |
| Seal meter, RULE labels, hints, the ceremony | `src/game/table.cpp` |
| Card backs | `src/game/art.cpp` |
| Unit tests (sealing, talents, rules, save round-trips) | `tests/test_core.cpp` |
| Scripted test through the real menus | `tests/endgame.txt` (`ctest -R game_endgame`) |

