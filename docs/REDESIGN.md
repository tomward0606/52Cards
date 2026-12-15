# 52 Cards: redesign proposals (for discussion)

Status: **built**, in the order of §5.6: §4 option A (Tidy Piles), §3 (the
odds readout), §2 F1 (stickers) and the new look (§1, a 2.5D take on
direction A). Each has an "As built" note. This doc covers four requests:

1. A look of its own: keep the pixel art, the cuteness and the chill music,
   but move away from Balatro.
2. A Joker-like system that fits an incremental game.
3. Odds shown as real numbers, with a large, varied set of quirky
   comparisons.
4. Upgrades where the 4th suit doesn't feel redundant.

Each section gives the findings, then options, then a recommendation.
§5 lists the decisions needed before anything is built.

---

## 1. Look and feel

### What reads as Balatro today

Judged from the current screenshots (`docs/screenshots/`). These are the
parts most likely to trigger the comparison:

- **A saturated blue table** covering the whole screen, with a dotted
  pattern behind the cards.
- **Big chunky numbers with heavy outlines and drop shadows**: the score,
  "+15,380", the odds. This is Balatro's signature (its m6x11 font with
  shadowed, bouncing numbers).
- **Gold pill buttons with dark outlines.**
- **Juice on everything**: screen shake, confetti, pop-in numbers and
  kicks. Balatro's identity is "juicy feedback" on a CRT-style screen.
- **Cards in a row on a table, with a score panel above.** This is
  inherent to the game, so the setting around it has to do the work.

Already our own, and worth keeping: the cream paper panels with tape
corners, the four suit colours, the lock bars under the slots, the odds
bar, and the soft music.

### Directions

All three keep pixel art at integer scale, the suit colours and the music.

**A. Cosy desk at night (recommended)**

The game happens on a small wooden desk by a window. A lamp, a mug, a
sleeping cat, rain or stars outside, and the 52 slots on a felt cutting
mat. The UI is stationery:

- Upgrades are index cards in a little card file.
- The odds sit on a desk calendar or ticker tape.
- Records go in a notebook, and sealing a deck is a wax stamp.
- Notes and hints are sticky notes.

| | |
|---|---|
| Palette | Warm paper, wood and lamplight; dusty pastels for the UI; suit colours only on cards |
| Type | A thinner, rounder pixel font. No outlines on big numbers: soft ink or a stamped look |
| Motion | Gentle: paper slides, stamps, sparkles, steam from the mug. Shake off by default |
| Mascot | A small dealer critter (cat, frog or mole) that shuffles, naps when idle and cheers at a perfect deck |
| Extras | Day/night following the real clock, rain that fits the music, the cat reacting to big deals |

Why: it matches the chill music and the idle play pattern. People leave
idle games open while they work, and a cosy desk is a scene they'd want to
leave open. It also gives §2 a natural home (things on the desk) and builds
on the tape and paper we already have.

**B. A tiny card shop / tea room.** You run a little shop that sorts decks
for customers. Shelves fill with sealed decks, and a regular customer comments
on your odds. It's charming and gives the endgame a story ("orders"), but it
is more art and writing.

**C. Paper theatre.** Everything is cut paper on a toy stage: hand-drawn
outlines, layered parallax, puppet-like cards. Very distinctive, but the
hardest to draw at this resolution, and it fits a narrative game better than
an idle one.

**Changes needed in any direction:**

- Replace the full-screen blue with a scene.
- Drop the outlined, shadowed number style.
- Choose a new font: the current one is custom, but its chunky weight reads
  like m6x11.
- Calmer default feedback: no shake, smaller pops, more sound and sparkle.
- Make the odds the centrepiece (see §3), not a corner readout.

**Next step if you pick a direction:** I'd make 2–3 static mock-up
screenshots in the engine (table, upgrades, odds) before converting every
screen.

**As built.** Direction A, taken into 2.5D on request: "the cards flipping
down onto the table", "at the window with rain falling", and "a cat laying
upon the table sleeping soundly".

- **The scene.** A wooden table by a window on a rainy night, drawn in
  perspective. The cards lie on a dark felt mat in four rows of 13, one
  per suit, Hearts at the back. They are tossed from the deck and flip
  face up where they land. Rain falls outside in two layers and runs down
  the glass. A candle and a mug of tea share the table, and a plant sits
  on the sill. Details are in [DESIGN.md](../DESIGN.md) §4.
- **The mascot** is a cat, Mochi, asleep at the back of the table. Mochi
  breathes and purrs when stroked. Mochi twitches in a dream when a suit
  comes home, looks round with a "mrrp?" for a new record, and sits up
  with hearts for a perfect deck.
- **Stationery UI.** Upgrades and records are entries in a spiral notebook
  rather than index cards in a card file. The odds are written in the mist
  on the window rather than on a desk calendar, and the title is written
  there too.
- **Calmer.** Big numbers have a soft letterpress shadow instead of a heavy
  outline, and screen shake is off by default.
- **Sound.** A synthesised rain loop plays under the music, with its own
  volume setting, and the cat has a purr.

Not built from A: day and night following the real clock, sticky notes, a
wax stamp for sealing, and a new font (the custom font is kept, with the
softer shadow).

---

## 2. A Joker-like system

### What makes Jokers work

1. **Few slots.** Five Jokers, so every pick is a trade-off.
2. **They change the rules**, not just the numbers ("all face cards count as
   …").
3. **Synergy.** Two Jokers together are worth more than apart.
4. **Random offers.** You build from what the shop shows you, so no two runs
   are the same.
5. **They reset each run**, so every run is a new build.

### How incremental games have done similar things

- **Cookie Clicker's Pantheon**: 3 slots of different strength, gods swapped
  with a cooldown.
- **Egg, Inc. artifacts**: limited slots, items with stones socketed in,
  rarity tiers.
- **Antimatter Dimensions' glyphs**: random items with random effects, a
  few equip slots, sacrificed for meta-progress.
- **Idle Champions' formation**: placement on a grid matters through
  adjacency buffs.
- **Luck be a Landlord**: symbols on a 4×5 grid pay through their
  neighbours, a deck-builder in slot-machine form. The criticism to avoid:
  early picks with no synergy make many runs feel dead.

### The constraint that shapes everything

The odds readout is exact today. A closed formula gives the true chance of a
perfect deal. That works because every card's chance depends only on its own
lock chance and its suit's sort chance. Any effect that **links cards**
("if this card lands, the next one is more likely to") breaks the formula,
and the odds would have to be simulated. Simulation works for odds above
about 1 in a million but not for 1 in 10⁴⁰. Each idea below is marked:

- **✓ exact**: the odds stay exact.
- **~ sim**: the odds need simulation.
- **pts**: the effect changes scoring only, not the odds.

### Frameworks

**F1. Stickers on the row (recommended).** Stickers are stuck onto slots in
the 52-card row (or onto the gaps between suits). Their effects depend on
**where** they are, so the row becomes a board, like Luck be a Landlord's
grid. You get them from sticker packs bought with points: 3 random, pick 1.

- You start with 3 sticker spots, rising to 8.
- Stickers stay for the current deck and come off when you seal it, so each
  deck is a new build, like a Balatro run.
- Every sticker ever found goes into a **sticker album** in the Collection.
  Collecting is a strong, cute and very incremental hook.
- Foil and rare versions give a little gambling thrill without casino
  imagery.

**F2. Desk critters.** A few slots for animal helpers that sit on the desk.
Each has a personality and a rule-bending power, and some have an active
ability on a cooldown. This is closest to Jokers and pairs with the mascot
in §1A, but it needs more art per item.

**F3. Charms (plain slots).** Balatro's structure with a new skin: N slots,
no positions. Easiest to build, but the closest to a copy.

**F4. Both F1 and F2, later.** Stickers first; critters as a later expansion
or a reward for the endgame.

### Ideas (many, unfiltered)

**Positional stickers** (only on a slot):

| Sticker | Effect | Type |
|---|---|---|
| Magnet | +10% lock for this slot, +5% for its two neighbours | ✓ exact |
| Anchor (rare) | This slot's card always locks | ✓ exact |
| Spotlight | An exact card here scores ×5 | pts |
| Bookend | The run multiplier survives one miss at this slot | pts |
| Seam (only between suits) | Both cards beside the seam exact: +200 | pts |
| Mirror | Copies the sticker to its left (like Blueprint) | depends |
| Domino | If this slot is exact, the next slot gets +20% lock | ~ sim |
| Lucky slot | This slot accepts any card of the right rank as exact (score only; a perfect deck still needs the real card) | pts |
| Doorstop | A card that sorts into this section can't land in this slot unless it's the right one | ✓ exact (per-suit sort) |
| Home sweet home | A card that locks here pays its points twice | pts |

**Scoring stickers** (anywhere):

| Sticker | Effect | Type |
|---|---|---|
| Tally | +1 point per exact card for every 100 deals this deck (grows over time) | pts |
| Piggy bank | +1% of your banked points after each deal, capped | pts |
| Near miss | A card one slot off its place pays as a rank match | pts |
| Lucky sevens | Sevens score ×7 | pts |
| Royal court | J-Q-K-A all exact in one suit: +500 | pts |
| Rainbow | At least one exact card in every suit: deal ×2 | pts |
| Odd one out | Exactly one card misplaced: that deal pays ×10 (soothing near-misses) | pts |
| Full house | Every slot with the right suit or rank: ×3 | pts |
| Slow and steady | Points ×2 if Quick Hands is below level 5 | pts |

**Odds benders** (exact-friendly):

| Sticker | Effect | Type |
|---|---|---|
| Favourite suit | +15% lock for one suit, −5% for the others | ✓ exact |
| Underdog | +sort for whichever suit has the lowest level (helps the issue in §4) | ✓ exact |
| Court jester | Court upgrades also apply to the 10s | ✓ exact |
| Neat freak | +5% sort for all suits | ✓ exact |
| Last pile | The last suit section left fills itself (makes elimination a visible effect) | ✓ exact |

**Tempo and idle stickers:**

| Sticker | Effect | Type |
|---|---|---|
| Metronome | Auto-deal pauses are half as long | – |
| Night owl | +50% points while the game window isn't focused | pts |
| Coffee | Next 20 deals at double speed; recharges after 5 minutes | – |
| Alarm clock | Shows "You were away: N deals" on return; enables offline deals | – |

**Rule benders** (the Balatro spice):

| Sticker | Effect | Type |
|---|---|---|
| Twelve's enough | A suit bonus needs only 12 of its 13 cards | pts |
| Cut the deck | Active: the next deal locks a whole suit of your choice. Cooldown 3 minutes | ✓ exact (for that deal) |
| Second chance | Active: re-deal only the misplaced cards | ~ sim |
| Shuffle tax | Prices −30%, points −20% | – |
| Glass | Points ×3; each deal has a 1-in-20 chance to break it | pts |

**Synergy stickers:**

| Sticker | Effect |
|---|---|
| Collector | +5% points per different sticker on the row |
| Twins | Two copies of the same sticker each work at 1.5× |
| Set | Three stickers of one family (all positional, all scoring, …) turn on a set bonus |

**Where stickers come from:**

- **Sticker packs** bought with points, at rising prices. This also fixes
  the late-game excess of points.
- **A drop when a run of 20+ exact cards lands** ("You found a sticker!").
- **One pack at each new milestone**: first full suit, first 1 in a million,
  and so on.

The endgame's Seals and talents stay as the permanent layer. Stickers are
the per-deck layer, and House Rules can remove sticker spots.

**Recommendation:** F1 with about 30 stickers at first, mostly **✓ exact**
and **pts** types, so the odds stay exact. Leave the **~ sim** ideas until we
decide whether simulated odds are acceptable (§5).

**As built** (`src/core/stickers.cpp`; drawn in `src/game/table.cpp`):

- **30 stickers**:
  - 11 odds stickers change a card's lock chance or a suit's Tidy Piles
    pull.
  - 15 points stickers change scoring only.
  - 4 others change pace, prices or packs.
  - Rarities: 12 common, 13 uncommon, 5 rare.
  - The perfect-deal odds stay exact. A unit test deals 200,000 times with
    eight odds stickers on the row and matches the formula.
- **Placement:**
  - Every sticker goes on a slot, one per slot. Ten of them care which
    slot.
  - While you hold a sticker, the lock meters show what it would change
    (green up, red down), with the change in odds.
  - Click a sticker on the row to move it. Dropping it on another sticker
    swaps the two. A new sticker dropped on an old one replaces it.
  - "Throw away" asks twice.
- **Spots:**
  - 3 to start, +1 after 5 packs opened, +1 after 10.
  - A fifth Workshop talent, **Sticky Fingers**, gives up to +3 more.
  - The total is capped at 8.
- **Packs:**
  - 300 points, doubling each time (×3 under Tight Budget).
  - Each shows 3 stickers (4 or 5 with Magnifier); keep one or skip.
  - 1 in 12 is foil, which also gives points ×1.25.
  - **Found packs** are free, once a deck each: the first full suit, runs
    of 20, 30 and 40, and a perfect deck.
  - An open pack and a sticker in hand are saved.
- **Per deck:** sealing removes the stickers and resets packs. The
  **Sticker album** (pause menu) keeps every kind you have kept, foil
  included.
- **Changes from the table above:**
  - Seam became Pair: this slot and the next, both exact, score ×3.
  - Not built: Lucky slot, Twins, Set, Last pile, the active stickers
    (Coffee, Cut the deck, Second chance) and Alarm clock.
  - New: Small Fry, Four-Leaf Clover, Homebody, Royal Guard, Bookends,
    Magnifier.
- **Balance**, using the simulator's new `--stickers` option (a full
  build from the first deal, so an upper bound):
  - No stickers: 1h33 to the first perfect deck.
  - Five odds stickers: 1h15.
  - Three points stickers: 57 minutes.
  - With Glass and Spotlight added: about 37 minutes.
  - Real decks gather stickers over time, so the real gain is smaller.
  - The simulator found that Favourite Suit's penalty on the other suits
    made decks *slower*, so the penalty was dropped.

---

## 3. The odds readout

### Real numbers instead of scientific notation

52! in full is 90 characters with commas:

```
80,658,175,170,943,878,571,660,636,856,403,766,975,289,505,440,883,277,824,000,000,000,000
```

**Option 1: full digits.** This is the most dramatic.

- It needs a full-width strip: about 360–540 of the 640 screen pixels in the
  small font. It can't fit in today's corner panel.
- With upgrades the odds are calculated in floating point, so only about
  15 digits are real. Printing all 68 would show false precision. We'd
  round to 3–4 significant figures and pad with zeros
  (`48,200,000,000,000,000,000,000,000`), which reads as a real number and
  is honest about being approximate.

**Option 2: named numbers.** "1 in 80.7 **unvigintillion**". It reads
aloud, the names are a joke in themselves, and it fits anywhere. It uses
the short scale (a billion is 10⁹), which is also standard in the UK.

| Value | Name |
|---|---|
| 10⁹ | billion |
| 10¹² | trillion |
| 10¹⁵ | quadrillion |
| … | … |
| 10⁶⁰ | novemdecillion |
| 10⁶³ | vigintillion |
| 10⁶⁶ | unvigintillion |

**Option 3 (recommended): both.**

- Named numbers in the readout: "1 in 80.7 unvigintillion".
- The full digits on hover, on the title screen and in the win screen.
- Ordinary numbers with commas below a quadrillion: `1 in 771,142`.
- The full 68 digits shown exactly at level 0, where the odds really are
  exactly 1 in 52!.
- Wait times in plain units: "about 2.6 novemdecillion years". Below a year,
  use days, hours and minutes.

### Quirky comparisons

**Three families of lines, each phrased several ways:**

1. **Same odds as:** "Your next deal is as likely as *being dealt a whole
   suit at bridge*."
2. **How long:** "At one deal a second, you'd expect a perfect deck after
   *1.9 × 10⁵⁰ lifetimes of the universe*."
3. **Bracketing:** "Rarer than *winning Mega Millions*, but likelier than
   *winning it twice in a row*." Bracketing always has something to say,
   since any number sits between two facts.

**Generative "in a row" lines cover every magnitude**, so there is never a
gap. They're computed from the current odds:

| Odds | Heads in a row | Sixes in a row | Mega Millions wins in a row | Struck by lightning, years running |
|---|---|---|---|---|
| Today's start, 1 in 52! | 226 | 87 | 8 | 11 |
| Suit level 10, 1 in 918 billion | 40 | 15 | 1.4 | 2 |
| Suit level 14, 1 in 771,142 | 20 | 7.6 | – | – |
| Suit level 18, 1 in 116 | 7 | 2.7 | – | – |

**A fixed library of facts.** It needs 150+ entries, spread on a log scale
from 1 in 2 up to 1 in 10⁶⁸, with several per band. Each entry stores its
odds, phrasing variants and a source. Examples already checked:

| Odds (1 in …) | Fact | Source |
|---|---|---|
| 365 | Guessing a stranger's birthday | arithmetic |
| 1,296 | A Yahtzee in one roll | 6⁵ / 6 |
| ~5,000–10,000 | Finding a four-leaf clover (estimates differ) | Wikipedia; WFAA fact-check |
| 649,740 | A royal flush in five cards | 2,598,960 / 4 |
| 1,222,000 | Being struck by lightning this year (US) | US National Weather Service |
| 290,472,336 | The Mega Millions jackpot (since April 2025) | C(70,5) × 24 |
| 292,201,338 | The Powerball jackpot | C(69,5) × 26 |
| 308,915,776 | A cat typing "banana" on its first try | 26⁶ |
| 158,753,389,900 | Being dealt all 13 cards of one suit at bridge | 4 / C(52,13) |
| 9.2 quintillion | A perfect March Madness bracket by coin flips | 2⁶³ |
| 43 quintillion | Scrambling a Rubik's Cube into the solved state | number of cube positions |
| ~7.5 quintillion | Picking one particular grain of sand on Earth (rough estimate) | estimate; to verify |
| 3.5 × 10²⁷ | Every person alive shuffling once a second since the Big Bang still makes only this many shuffles | 8.1 billion × 13.8 billion years |

Time anchors for the "how long" lines:

- A cup of tea steeping
- A cat nap
- A trip to the Moon (about 3 days)
- Since the pyramids (about 4,500 years)
- Since the dinosaurs (66 million years)
- The age of the universe (13.8 billion years)

A fun early-game fact: at suit level 12 your odds are 1 in 291 million,
almost exactly a Mega Millions ticket.

**Making every playthrough different:**

- **Draw without repeats.** Each save shuffles its own order of facts and
  phrasings, and nothing repeats until a band is exhausted.
- **Rotate the line** every 20–30 seconds and after each upgrade. Hovering
  shows "another one".
- **Mix the families**: a random template and a random filler ("…about as
  likely as…", "…same odds as…", "fun fact:").
- **"Fact cards" in the Collection.** Every comparison seen is collected, so
  players chase the unseen ones. It is a second album next to the stickers.
- **Keep facts in a data file** (`assets/facts.txt`) with one source per
  line. They're easy to add, check and translate, and it opens the door to
  modding.

Accuracy matters: every fixed fact gets a source before it ships, and
contested numbers (clovers, sand) say "about" or "estimates vary".

**As built** (`src/core/facts.cpp`, `src/core/format.cpp`):

- **The readout:** "1 in 80.7 *unvigintillion*" (scale word in small
  type). Below a quadrillion it shows every digit: `1 in 782,227,275,009,833`.
- **Full digits:** hovering the odds shows all of them; at the start these
  are exactly 52!. The title screen prints 52! in full.
- **Waits** are in plain units: "29.4 novemdecillion years".
- **One comparison line** under the odds. It changes every 24 seconds, as
  soon as an upgrade moves the odds, or on a click. Its tooltip gives the
  source and "facts found".
- **59 fixed facts**: 46 sourced ones plus 13 "cat on a keyboard" phrases.
  The data is compiled in, not a text file, so nothing can go missing from
  a package.
- **Generators**, so every magnitude has lines:
  - in a row: heads, sixes, Ace of Spades, birthdays, PINs, royal
    flushes, lightning, lotteries, perfect bridge deals;
  - a perfect shuffle of an N-card deck;
  - wait measured against 20 time spans, from a cup of tea to the last
    stars burning out;
  - "if everyone on Earth dealt too";
  - "half the time within N deals".
- **Variety:** about 4 wordings per line. Each save has its own seed, the
  last 16 lines aren't repeated, and the facts seen are counted in the
  Collection.
- **Accuracy:** a repeat line only shows when the whole number of repeats
  lands within a factor of about 3 of the true odds.
- **Not built yet:** a page in the Collection to read the facts found
  (only the count is shown).

---

## 4. Upgrades: does the 4th suit fall into place?

Measured with the game's real rules over 200,000 deals per row. Courts are
maxed in rows 2–4 (Spades at 0 in row 3); row 1 has no upgrades:

| Setup | Spades in their section | Spades in their exact place | Perfect deal |
|---|---|---|---|
| No upgrades | 25% | 1.9% | 1 in 8.07×10⁶⁷ |
| H, D, C maxed; Spades 0 | **87%** | 34% | 1 in 6.6 million |
| Everything maxed | 97% | 93% | 15% |
| H, D, C at max lock **100%**, Spades 0 (hypothetical) | **100%** | 7.7% | 1 in 6.2 billion |

**Your intuition is right about sections and wrong about order:**

- Once three suits are in place, the fourth suit's cards can only go into
  the slots that are left, which are its own section. So it gets its
  **section** for free: "elimination".
- It does **not** get its **order** for free. Thirteen cards shuffled within
  a section are 1 in 6.2 billion to be in order, so the 4th suit's upgrade
  is still needed for a perfect deck.
- Half of each suit upgrade is "sort" (pull stray cards into the section).
  That half loses value as the other suits fill up. At max, removing just
  Spades' sorting drops the perfect chance from 15.2% to 12.4%: worth
  something, but less than the others.
- The bigger problem: **the four suit buttons are identical.** Buying them
  is never a decision, only "buy the cheapest". That's why the 4th one
  feels pointless.

### Options

**A. Split "where" from "in what order" (recommended).**

- **Sorting** becomes one shared upgrade track ("piles"). It decides how
  often a stray card goes to its suit's section. Sections are shared space,
  so one track for all suits is honest, and the elimination effect becomes
  a celebrated moment: "the last pile fills itself".
- **The four suit tracks** become pure **ordering**: the lock chance within
  the section. Each suit needs its own, and none gets it free.
- The courts stay as rank anchors across all suits.
- It keeps the odds exact: the formula already handles per-suit values.
- It is a small change to the code and a small rebalance.

**B. Suits with personalities.** Each suit's upgrade does something
different, so the order you buy them in matters:

- **Hearts**: pure lock.
- **Diamonds**: pay extra points, the economy suit.
- **Clubs**: help the neighbouring slots.
- **Spades**: improve sorting for the others.

This makes real decisions and gives each suit a mascot (pairs with §1A).
The risk: "Clubs help neighbours" links cards, which breaks the exact odds.

**C. Techniques instead of suits.** Upgrades are real card-handling moves
that act on the whole deck:

- "Sort into piles" (sections)
- "Fan and tidy" (order within a pile)
- "Pull out the courts" (rank anchors)
- "Peek" (lock)
- "Bridge" (speed)

It's cute and the choices are clear, but suits lose their own buttons and
the suit colours lose meaning in the UI.

**D. Keep the current upgrades, fix them with stickers.** Leave the upgrades
alone; the "Underdog" and "Last pile" stickers (§2) give the redundancy a
use. It's the cheapest option, but it hides the problem rather than fixing
it.

**Recommendation:** A now. B's scoring and economy personalities can follow
as long as they don't link cards (Diamonds paying more is fine; Clubs
helping neighbours isn't, unless we accept simulated odds).

---

## 5. Decisions for you

1. **Look:** cosy desk (A), card shop (B) or paper theatre (C)? And a
   mascot: cat, frog, mole or something else?
2. **Joker system:** stickers on the row (F1), desk critters (F2), or plain
   charm slots (F3)? Should they reset per sealed deck?
3. **Exact odds:** a hard rule (only ✓ effects), or are simulated odds fine
   for some fun effects?
4. **Odds format:** named numbers with full digits on hover (recommended),
   full digits always, or named only?
5. **Upgrades:** shared sorting plus per-suit ordering (A), suit
   personalities (B), techniques (C), or keep them (D)?
6. **Order of work.** I'd suggest:
   1. Upgrades (A)
   2. Odds readout and facts
   3. Stickers
   4. The new look

   The look comes last because the new systems change what the screen has
   to show.

### Sources

- Lightning odds: [US National Weather Service](https://www.weather.gov/safety/lightning-odds)
- Four-leaf clovers: [Wikipedia](https://en.wikipedia.org/wiki/Four-leaf_clover),
  [WFAA fact-check](https://www.wfaa.com/article/news/verify/verify-are-four-leaf-clovers-even-real/287-529326685)
- Mega Millions changes (April 2025): [CBS News](https://www.cbsnews.com/news/mega-millions-price-increase-new-rules-2025),
  [South Dakota Lottery](https://lottery.sd.gov/mega-millions-update/)
- Balatro's visual identity: [Blake Crosley design guide](https://blakecrosley.com/guides/design/balatro),
  [Fonts In Use](https://fontsinuse.com/uses/65816/balatro-computer-game)
- Luck be a Landlord: [Wikipedia](https://en.wikipedia.org/wiki/Luck_Be_a_Landlord),
  [PC Gamer on adjacency bonuses](https://www.pcgamer.com/uk/why-i-love-adjacency-bonuses)
- Upgrade measurements: the game's own rules (`fc_core`), 200,000 deals per
  row.
