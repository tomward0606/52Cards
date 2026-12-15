# 52 Cards: design and review

This document reviews every part of the game against the original concept
("52 CARDS – Game Concept Presentation"). For each part it records what was
built, why, the measured results, and what is still weak. The first version
was a single HTML file. This version is a native PC game: C++17 on raylib,
with the rules in an engine-free core library.

![Title screen](docs/screenshots/title.png)

## 1. Summary

| Area | State | Biggest open item |
|---|---|---|
| Core loop | Done: shuffle → reveal → earn → upgrade, auto-deal, records; sealing decks, Workshop talents, House Rules, Collection | No Daily Deck or achievements yet (§3.7) |
| Shuffle model | Exact, provably valid, swappable, with an exact odds formula | – |
| Balance | Simulated: first perfect deck at a median of 1 h 41 min | Mid-game waits reach 4–5 minutes (§3.6) |
| Visuals | A 2.5D pixel-art room: cards flip down onto a table by a rainy window, with a cat who wakes for good deals; custom font, motion and feedback | One scene: no day/night yet |
| Audio | 17 synthesised effects, a music loop and a rain loop, no asset files | One music track |
| UX | Tooltips with before → after numbers, hints, keyboard and gamepad | No key remapping, no UI scale option |
| Accessibility | Symbols as well as colours, reduced motion, shake toggle | No colour-blind palette, no localisation |
| Platforms | Linux and Windows builds made; core runs anywhere | Windows exe not run yet; macOS untested (§6) |
| Quality | 8,200+ unit checks, 3 scripted game tests, sanitizer-clean | – |

## 2. Technology

### 2.1 Why C++17 and raylib

The brief was a PC game that "can be easily ported to other things". In
practice that means:

- **One small dependency that builds everywhere.** raylib is plain C99 with
  no external dependencies. It targets Windows, Linux, macOS, the web
  (Emscripten), Android and Raspberry Pi from the same code. The whole of
  raylib 5.5 is vendored in `external/raylib` (14 MB of source), so a fresh
  checkout builds offline with CMake and a compiler.
- **Small, self-contained binaries.** The Windows build is one 3.1 MB .exe
  that imports only system DLLs (GDI32, KERNEL32, msvcrt, SHELL32, USER32,
  WINMM). The portable Linux build links nothing but glibc 2.27+.
- **The rules don't depend on the engine.** `src/core` (rules, shuffle,
  scoring, prices, saves, formatting) is plain C++17 with no graphics. The
  unit tests and the balance simulator use exactly the code the game runs. A
  console port, a different engine or a server-side check can reuse it
  unchanged.

Other options considered:

- **Godot.** Its editor helps teams and it exports widely, but it is heavier
  than this game needs. It is a good choice if non-programmers will edit the
  UI.
- **Unity.** Overkill for a 2D UI game, with licensing churn.
- **Rust with macroquad.** Comparable, with a smaller ecosystem for console
  ports.
- **Love2D.** Very quick to write, but harder to ship to closed platforms.

### 2.2 Architecture

```
src/core   rules.cpp (301 lines)  shuffle, odds formula, scoring, economy
           format.cpp (143)       numbers, odds, durations
           save.cpp (194)         save format, atomic writes, data folder
src/game   main.cpp (296)         start-up, main loop, window, requests
           table.cpp (1152)       the game screen: layout, panels, tooltips, pops
           dealer.cpp (204)       card animation: gather, riffle, flight, flip
           menus.cpp (417)        title, pause, settings, help, confirm, win
           ui.cpp (252)           immediate-mode UI: layers, focus, repeat, tips
           font.cpp (413)         bitmap font, three sizes, superscripts
           audio.cpp (406)        synthesised effects and music
           artkit.cpp (260)       your own art: the 22 files, their sizes, loading, checks
           artexport.cpp (947)    writes the art kit: templates, guide sheets, palette
           art.cpp, fx.cpp, canvas.cpp, input.cpp, widgets.cpp, script.cpp, ...
```

The rendering approach suits pixel art. Everything is drawn into a small
canvas (at least 640×360, at most 960×540) and scaled up by a whole number.
Pixels stay square and sharp at 720p (2×), 1080p (3×), 1440p (4×) and 4K
(6×). Other shapes get a slightly larger canvas instead of black bars: 1280×800
on the Steam Deck gives 640×400, and 2560×1080 gives 853×360. The layout reads
the canvas size, so it fills the screen at any aspect ratio.

The UI is immediate mode with layers. An open menu takes all input, and the
screen under it goes quiet without extra code. Focus moves spatially (the
nearest item in the pressed direction), so keyboard and gamepad navigation
work on every screen without per-screen wiring.

## 3. Game design

### 3.1 The loop

The concept's loop is kept exactly: **Shuffle → Reveal → Earn → Upgrade →
Shuffle again.** Three things were added to make it work as a game over
hours:

- **Auto-Deal** (500 points, usually bought at about 5 minutes). It turns the
  game from clicking into watching and planning, which suits the theme. It
  can be switched off at any time.
- **Quick Hands**, the concept's speed upgrade, as 15 levels. The gap between
  cards falls from 0.18 s to 0.008 s, so a whole deal takes about 0.8 s at
  the top level instead of 11 s.
- **Tidy Piles**, one sorting track shared by all suits (20 levels). Each suit
  upgrade only locks its own cards in their exact place. The four suits
  share the 52 places, so once three suits are home the last suit's row
  fills by elimination; a per-suit sort would make the fourth suit's upgrade
  feel wasted. See [docs/REDESIGN.md](docs/REDESIGN.md) §4.
- **Records**: best deal, best run, full suits, perfect decks, and a
  sparkline of recent deals.

### 3.2 The shuffle model

The concept asks for a shuffle that is always a valid arrangement, that
upgrades visibly improve, and whose formula can be swapped. Each deal runs in
three stages:

1. **Lock.** Each card snaps into its own slot with its *lock chance*:
   `1 − (1 − suit lock)(1 − rank lock)`. Suit and court upgrades stack on the
   same card, as the concept asks. Number cards (2–10) only have the suit
   lock.
2. **Sort.** Each card that didn't lock is pulled into a random free slot in
   its own suit's row, with the *sort chance* from Tidy Piles (the same for
   every suit). A row always has exactly as many free slots as its suit has
   loose cards, so a sorted card always fits.
3. **Shuffle.** The remaining cards are shuffled fairly into the remaining
   gaps.

Why this model:

- **Always valid.** Every stage places each card exactly once. The tests
  check 20,000 deals at each of several upgrade levels for valid
  permutations.
- **Fair at level 0.** With no upgrades it is exactly a uniform shuffle. The
  tests check that every card is equally likely to land in a slot, and that
  a deal averages one exact card.
- **Legible.** Every card's lock chance is drawn as a bar under its slot, so
  an upgrade shows up as bars growing. The bars shimmer after a purchase.
- **Exact odds.** The chance of a perfect deal has a closed form (a dynamic
  program over each suit's loose and sorted cards, combined by convolution;
  see `perfectProbability` in `rules.cpp`). The game can therefore show true
  odds and expected waits, not estimates. The tests compare the formula with
  simulated deals at several levels; for example, at max levels the formula
  gives 0.15235 and simulation measures 0.15268.
- **Swappable.** All tuning lives in one `Balance` struct, and the deal
  generator, the odds formula and the scoring are three separate functions.
  The simulator can override any field from the command line.

### 3.3 Scoring

| Result | Points |
|---|---|
| Right suit, wrong rank | 1 |
| Right rank, wrong suit | 3 |
| Exact place | 10 × its position in the current unbroken run of exact cards (10, 20, 30, …) |
| A whole suit exact in one deal | +400 bonus |
| A perfect deck | 13,780 from the run + 1,600 in suit bonuses = **15,380** |

The concept's three tiers are kept. The run multiplier is new, and it does
three jobs:

- It rewards *order*, which is the fantasy: a good deal looks like a sorted
  deck forming.
- It makes the late game feel explosive. At max levels a typical deal is
  worth 7,000+ points.
- It gives the reveal animation a rising sound: exact cards climb a
  pentatonic scale as the run grows.

### 3.4 Odds and the sense of progress

The odds readout is the game's main motivator. It starts at **1 in 80.7
unvigintillion** (every digit of 52! on hover), with an expected wait of
2.56 novemdecillion years at one deal a second, and ends at **15%**. Below
a quadrillion it shows every digit. A comparison line under it ("Like
flipping heads 226 times in a row") changes as the odds fall; see
[docs/REDESIGN.md](docs/REDESIGN.md) §3.
A log-scale bar shows the distance travelled, and every upgrade tooltip
shows the odds before and after. With all suits and Tidy Piles at level L and the court
cards at the same share of their maximum:

| Suit level | Lock | Sort | Court lock | Perfect deal | Exact cards per deal | Points per deal |
|---|---|---|---|---|---|---|
| 0 | 0% | 0% | 0% | 1 in 8.07×10⁶⁷ | 1.0 | 30 |
| 5 | 13% | 12% | 18% | 1 in 4.82×10²⁵ | 11.1 | 163 |
| 10 | 34% | 25% | 42% | 1 in 9.18×10¹¹ | 24.0 | 473 |
| 12 | 43% | 30% | 54% | 1 in 2.91×10⁸ | 29.5 | 716 |
| 14 | 52% | 35% | 60% | 1 in 771,142 | 34.1 | 1,045 |
| 16 | 62% | 40% | 72% | 1 in 4,799 | 39.3 | 1,800 |
| 18 | 73% | 45% | 78% | 1 in 116 | 43.9 | 3,289 |
| 19 | 78% | 47% | 84% | 4.1% | 46.2 | 4,777 |
| 20 | 84% | 50% | 90% | 15% | 48.3 | 7,221 |

(From `52cards_sim --table`.) The curve is steep at the end on purpose: the
last few levels turn "never" into "any minute now", which is the most
exciting stretch of the game.

### 3.5 Economy

- **Suits**: 20 levels each. Prices start at 60 and grow ×1.68 per level, so
  the last level costs 1.1 million.
- **Tidy Piles**: 20 levels, from 50, ×1.55 per level (207,000 for the last).
- **Court cards**: 15 levels each, from 180, ×1.7 per level (300,000 for the
  last).
- **Quick Hands**: 15 levels, from 20, ×2 per level (330,000 for the last).
- **Auto-Deal**: 500, bought once.
- **Everything maxed**: 15.5 million points in total.

Prices are shown truncated, never rounded up, so a button never looks
affordable before it is.

### 3.6 Pacing (simulated)

`52cards_sim` plays the real rules with a scripted player, including the
time each deal takes at its speed level. Results from 200 runs each:

| Milestone | Value-seeking player | Cheapest-first player |
|---|---|---|
| Auto-Deal bought | 5:52 | 9:37 |
| Odds reach 1 in 10²⁰ | 13:23 | 14:25 |
| First full suit in one deal | 32:04 | 36:06 |
| Odds reach 1 in 10⁵ | 1:02:08 | 1:13:06 |
| Odds reach 1% | 1:50:40 | after the first perfect deck |
| **First perfect deck (median)** | **1:35:04** (10%: 1:20:02, 90%: 1:46:00) | **1:52:50** (1:34:05–2:06:13) |
| Purchases before it | 153 | 158 |
| Mean wait between purchases (early / middle / late) | 0:16 / 0:52 / 1:37 | 0:18 / 1:02 / 1:58 |
| Longest wait between purchases | 4:00 (worst run 7:11) | 2:25 (worst run 2:54) |

A perfect deck usually arrives *before* the odds reach 1%. With auto-deal at
top speed the game deals about 50 decks a minute. Even 1-in-1,000 odds then
give a perfect deck about every 20 minutes, and the odds keep improving
while the player waits. About 1 h 35 min is a good length for a first "win" in
an incremental game. It is long enough to feel earned and short enough to
finish in an evening.

Weak spot: late-game waits of 1–2 minutes on average and 4 minutes at worst
are fine with auto-deal running, but they feel long if the player is
watching. Splitting out Tidy Piles shortened them (it adds a cheaper
purchase track); offline progress (§3.7) would help further.

### 3.7 What is missing as a game

- **A build layer** is built: stickers (§3.8).
- **The long-term loop** is built: see [docs/ENDGAME.md](docs/ENDGAME.md).
  A perfected deck can be sealed for Seals, which buy Workshop talents that
  make each new deck faster (100 → 10 minutes over ~14 decks, about
  11 hours). After three sealed decks, House Rules add optional challenges,
  and the Collection keeps every sealed deck and the card backs earned.
  Still missing from that plan: table colours and a Daily Deck.
- **No offline progress.** Many incremental players expect income while the
  game is closed. The game deliberately keeps the shuffle as the spectacle,
  but an "auto-deal while away" summary on return would be cheap to add.
  The save already records the play time.
- **Steam features.** Achievements and cloud saves are natural next steps.
  The save is a small text file, so Steam Cloud is trivial to support.

### 3.8 Stickers

The per-deck build layer, like a Balatro run's Jokers (design in
[docs/REDESIGN.md](docs/REDESIGN.md) §2, "As built").

- **What they are:** 30 kinds of sticker, stuck on the cards' places on
  the table: 3 spots at first, up to 8.
- **Where they come from:** packs bought with points (keep 1 of 3), plus
  free packs at milestones.
- **The odds stay exact:** every effect is either a per-card lock chance,
  a per-suit Tidy Piles pull, scoring, pace or prices.
  `fc::dealOdds(GameState)` feeds the same closed-form formula as the
  upgrades. `fc::ScoreContext` carries the scoring changes.
- **Deal bonuses:** Rainbow, Royal Court, So Close and Piggy Bank pay once
  all 52 cards are known.
- **Sealing** clears the stickers; the album keeps every kind kept.

### 3.9 Corrections to the concept document

- **52! is listed 1,000 times too large.** Section 3 of the concept gives
  `80,658,175,170,943,878,571,660,636,856,403,766,975,289,505,440,883,277,824,000,000,000,000,000`
  (15 trailing zeros). The correct value is
  `80,658,175,170,943,878,571,660,636,856,403,766,975,289,505,440,883,277,824,000,000,000,000`.
  52! has exactly 12 trailing zeros, because ⌊52/5⌋ + ⌊52/25⌋ = 12. The
  concept's other figures are right: ≈8.066×10⁶⁷ arrangements, and ≈2.56×10⁶⁰
  years at one shuffle a second. The game uses those figures.
- "Number cards get no rank upgrade" is kept. This is why sorting (Tidy
  Piles) exists: without it, the 36 number cards could only improve by
  locking.

## 4. Visual design

![A first deal, with a tooltip](docs/screenshots/first-deal.png)

The first version had a saturated blue table and chunky outlined numbers
that read too much like Balatro ([docs/REDESIGN.md](docs/REDESIGN.md) §1).
The look has been redone as a room.

- **The scene.** You sit at a wooden table by a window on a rainy night.
  Through the glass are the lights of a town, fairy lights along the top of
  the frame, and rain in two layers: short faint streaks far away and longer
  ones close by. Water beads on the glass, and a few drops run down it. A
  candle flickers, a mug of tea steams, a plant sits on the sill, and Mochi
  the cat sleeps at the back of the table. The table, the night sky and the
  mist are baked into textures when the window size changes; the rain, the
  candle and the cat are drawn every frame.
- **Mochi** breathes, purrs when stroked and wakes for the good moments,
  in three sizes:
  - *A twitch in a dream* (ears, then tail) when a suit comes home.
  - *A look round* for a new best deal or longest run, the first full suit
    or a found sticker pack: head up with a little "!", a glance at you, a
    slow blink, back to sleep. A stroke keeps a curious cat up, pleased.
  - *Sitting up*, tail swishing and hearts rising, for a perfect deck or a
    sealed one.

  A smaller reaction never cuts into a bigger one. For 25 seconds after a
  look round, a record gets a twitch at most. So the records of a run's
  first minutes get the most attention, and the cat sleeps more soundly as
  they get rarer. With reduced motion Mochi sleeps through everything.
- **2.5D.** The table is drawn in perspective: a point Z units back is drawn
  at D/(D+Z) of its size. The 52 cards lie in a 4×13 grid, one row per
  suit: Hearts at the back, Spades nearest you, 2 up to Ace from left to
  right. Each row is about 5% smaller than the one in front. Cards at rest
  come from sprites drawn at each row's exact size (22 to 26 px wide), so
  their pixels stay crisp. Cards in the air are scaled freely.
- **The deal.** The old cards are turned face down where they lie and swept
  back into the deck, nearest first. The deck riffles. Then each card is
  tossed from the deck face down in a low arc, with a little spin that
  settles as it lands, and flips: it lifts, turns edge-on and opens face up.
  A card's shadow stays on the table and spreads and fades as the card
  rises.
- **Palette.** The concept's suit colours are used exactly, and only on the
  cards and their markers: Hearts #D52F38, Diamonds #2874D0, Clubs #27864A,
  Spades #7451B8. Around them are dark wood, night blues, candlelight and
  cream paper. There is no felt green and no casino imagery, per the concept.
- **The odds** are written in the mist on the window, with a comparison fact
  under them. Click the fact for another. The title screen writes the game's
  name there, with drips.
- **The notebook.** Upgrades and records live in a spiral notebook on the
  right, on ruled paper with a margin line. Each upgrade is an entry with an
  icon, its effect now → next, a price tag (gold when you can afford it) and
  its levels as pips on the ruled line.
- **On the table.** An exact card gets a gold frame and a star, and a right
  suit or right rank gets a ring, so shape tells them apart as well as
  colour. Each card's lock chance is a bar under it. Each row has a paper tag
  with its suit and how many of its cards are exact. Hovering a card shows
  its lock and sort chances and what landed there.
- **Feedback.**
  - Exact cards pop their points, or one total per run at high speed, so the
    pops stay readable.
  - A full suit gets a banner the first time and a short pop after that.
  - Purchases flash, and they shimmer the lock bars they affected.
  - A perfect deck gets confetti, a banner and a win screen the first time.
  - Purchases you can't afford shake. Screen shake is off by default.
- **Font.** A custom bitmap font with three sizes: 5×7 body text, a 3×5 tiny
  face, and doubled large faces made with a fill-only Scale2x so letters
  never lose pixels. Large numbers and banners have a soft letterpress
  shadow, not a heavy outline. Superscript digits cover the few numbers too
  big to name ("8.07×10⁶⁷").
- **Your own art.** The cards, Mochi, the props, the stickers, the icons,
  the menu paper and the big painted pictures (the table, the view, the sill)
  can each be replaced by a PNG in `art/`, one file at a time, with F5 to
  reload. The game draws the movement and effects around them, so
  an artist only paints frames. The game also writes its own kit: a template
  with guide lines for each file, its built-in art in the same layout, and a
  labelled guide sheet whose boxes come from the same layout code as the
  game, so they can't drift apart ([art/README.md](art/README.md)).
- **Weak spots.** There is one scene: day and night following the real
  clock are not built yet. The card faces are simple: a rank and one big
  pip. The notebook is text-heavy in the late game.

![A perfect deck](docs/screenshots/perfect-deck.png)

## 5. Audio

All sound is synthesised at start-up, so there are no audio files to ship or
license:

- **17 effects:** deal, land, flip, right suit, right rank, exact (pitched up
  a pentatonic scale with the run), suit done, buy, denied, click, hover,
  riffle, gather, perfect fanfare, toggle, a purr when you stroke the cat,
  and a "mrrp?" when Mochi wakes: a rolled trill whose pitch rises from
  350 to 560 Hz like a question, muffled at first and opening at the end.
- **Music:** a 16-bar loop at 84 BPM, about 46 seconds long.
- **Rain:** a 16-second loop that plays under the music. It is band-passed
  hiss with slow swells, a low murmur, about 22 drop taps a second and the
  odd heavier drop. The ends are cross-faded into each other, so the loop
  has no seam.

`--export-audio DIR` writes everything as WAV files to check the mix
outside the game. The checks found no clipping and seamless loop points.
The music peaks at −8.6 dB with −23 dB RMS, the rain at −10 dB with −25.5 dB
RMS, and the effects sit at about −18 dB RMS. A DC offset in the
square-wave voice was found and fixed. The first rain mix put 73% of its
energy below 60 Hz, a rumble on big speakers and silence on laptops. The
low end was cut back so that the hiss carries it. Music, effects and rain
each have their own volume setting. With no audio device the game runs
silently; this was checked on a machine with no sound card.

Weak spots: one music track for hours of play. A composer pass and music
layers that unlock with progress would add a lot. The purr and the trill
were tuned by measurement (pitch track, spectrum, levels) and need a
listen on real speakers.

## 6. Platforms

| Platform | State |
|---|---|
| **Linux x86-64** | Built and tested (unit tests, both game scripts, sanitizers). The release binary is built with zig against glibc 2.28: it needs glibc 2.27+ and links nothing else. X11, OpenGL and the audio libraries are loaded at run time, so it runs on any desktop from 2019 on and on SteamOS. |
| **Windows x64** | Cross-built with MinGW-w64: one static 3.1 MB .exe with icon and version info, importing only system DLLs. **Not run yet:** Wine crashes on start in the build sandbox. Run it on real Windows before release. MSVC is set up in CMake but untested. |
| **macOS** | The app bundle and .icns icon are set up, but the build is untested (no Mac available). Before release it needs the HighDPI window flag (Retina screens currently scale the window up, which blurs pixel art), plus code signing and notarisation. OpenGL 3.3 still works on Apple Silicon. |
| **Steam Deck** | 1280×800 gives a 640×400 canvas at 2×. The gamepad is fully supported, and the smallest text (the 3×5 tiny face) is 10 px tall on screen, above Valve's 9 px guideline. Run the Linux build natively or the Windows build through Proton. |
| **Web** | Possible with raylib's Emscripten backend. The main loop must be restructured with `emscripten_set_main_loop`, audio must start after the first click, and saves need IDBFS. The core needs no changes. |
| **Mobile** | raylib supports Android. Touch has no hover, so tooltips would need a long press, and phone aspect ratios need a layout pass. |
| **Consoles** | raylib has no official console ports. The engine-free core makes a port with a console engine or SDK mostly a matter of rewriting the front end. |

## 7. UX and accessibility

What works:

- **Everything explains itself on hover or focus.** Upgrade tooltips show
  now → next for the lock and sort chances, exact cards per deal, points per
  deal, the perfect-deal odds, the price and the hotkey. The odds, points,
  scoring and records areas have tooltips too.
- **A hint line** suggests the next sensible action: "You can afford an
  upgrade…", "Save up for a suit upgrade…", then rotating tips.
- **Everything works with keys or a gamepad.** Focus moves spatially.
  Opening a menu with Esc or Start puts the focus on its first item, so the
  arrows work at once. Holding an upgrade keeps buying it.
- **Colour is never the only signal.** Results use symbols (star, suit pip,
  square), suits have glyphs everywhere, and switches say ON or OFF.
- **Settings:** music, effects and rain volume, full screen, screen shake on
  or off, and reduced motion. Reduced motion means no flying cards, confetti or
  shake, with the same pacing, so balance doesn't change.
- **Saving is safe.** It writes a temporary file and renames it over the
  save, after copying the previous save to `.bak`. Loading clamps every
  value. It autosaves every 30 s, 2 s after important events, and on quit.

What's missing:

- Key and button remapping.
- A UI scale option. The canvas scale is automatic, and a 1366×768 laptop
  gets 1× with small text.
- A colour-blind palette option. The suit hues are distinct, and glyphs
  cover the gap, but an option is cheap.
- Localisation. Strings are in the code, and the font covers ASCII plus a
  few symbols.

![Settings](docs/screenshots/settings.png)

## 8. Quality

- **Unit tests (327 checks):**
  - Deals are always valid permutations, at all levels.
  - The shuffle is uniform at level 0.
  - The odds formula agrees with simulation at several upgrade levels.
  - Scoring, including runs, suit bonuses and the perfect total.
  - Prices and purchases, and save round-trips with corrupt-value clamping.
  - Number formatting, including extreme values.
- **Game tests.**
  - `tests/smoke.txt` plays the real game through clicks and keys and checks
    the state as it goes.
  - `tests/soak.txt` runs a long session: every menu, ten window sizes from
    640×360 to 3840×2160, full-screen toggles, tooltips everywhere, numbers
    up to 10³⁰⁰, a new game, and a second perfect deck (which must not show
    the win screen again).
- **Sanitizers.** The unit tests and both game scripts are clean under
  AddressSanitizer, UndefinedBehaviorSanitizer and LeakSanitizer.
- **Warnings.**
  - Clean with `-Wall -Wextra` on GCC.
  - Clang with `-Wconversion` reports only int-to-float conversions (all
    small values).
  - Third-party warnings are silenced, so the build log shows only the
    game's own.
- **Determinism.** With `--seed` and `--fixed-dt`, a run repeats frame for
  frame. That is what makes the scripted tests and the screenshots in this
  document reproducible.

Bugs found and fixed while reviewing this version:

- **Numbers above 9.2×10¹⁸ crashed the formatter.** Formatting them was
  undefined behaviour (double-to-int64 overflow, found by UBSan). A tampered
  save could trigger it. All display code now goes through a safe
  `wholeNumber()`, and huge values print as `1.00e300`.
- **Non-ASCII Windows user names broke the save folder.** It was built from
  the narrow `APPDATA` variable, which mangles names outside the current
  code page. It now uses the wide-character form.
- **Some distributions couldn't start the Linux binary.** It required
  `libOpenGL.so.0` and `libGLX.so.0`, which minimal installs can lack. GL is
  loaded at run time anyway, so the link-time dependency was dropped.
- **The Auto-Deal switch label overflowed** its button when off. It now
  reads "AUTO: ON" / "AUTO: OFF".
- **Esc-opened menus needed an extra key press** before the arrows moved
  the focus.

Earlier fixes from the first round of play-testing:

- Big text read "CARDS" as "CAROS": the doubling filter shaved corners.
- Flying cards crossed the Shuffle button.
- Pops smeared together at high speed.
- Full-suit banners repeated every deal in the late game.
- "New best" overlapped the deal total.
- Reduced motion changed the game's pacing.
- The music had a DC offset.

## 9. Next steps, in order

1. Run the Windows build on real Windows (and on a Steam Deck through
   Proton).
2. Achievements, then the rest of [docs/ENDGAME.md](docs/ENDGAME.md):
   a Daily Deck and the simulator's `--talents` / `--rule` options.
3. macOS: the HighDPI flag, testing, signing and notarisation.
4. Shorten the late-game waits (§3.6), and add a summary of what happened
   while away.
5. Music variety, and a UI scale option.
6. Key remapping, a colour-blind option, localisation.
7. Steam integration (achievements, cloud saves) or an itch.io page.
8. Web build (raylib + Emscripten) as a playable demo.
