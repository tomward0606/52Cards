# Drawing your own art

52 Cards can show your own pixel art in place of its built-in pictures.
There are 22 pictures to draw. Each one is a PNG file with an exact size and
an exact name. Save a finished picture in this `art` folder and press **F5**
in the game to see it. Anything you haven't drawn yet stays as the built-in
art, so you can replace one picture at a time, in any order.

This folder has everything you need:

| In `art/` | What it is |
|---|---|
| `templates/` | Every picture as a blank template at its exact size, with guide lines. Draw over these. |
| `current/` | The built-in art in the same layout. Paint over it, or keep it open as a reference. |
| `guides/` | One large labelled sheet per picture. Each sheet shows the template and the built-in art enlarged, every guide line numbered and explained, and notes. Start with `guides/00-overview.png`. |
| `palette/` | The colours of the built-in art. `palette.gpl` loads into most editors (GIMP, Krita, Aseprite, LibreSprite, Pixelorama). `palette.hex` has the same colours as plain hex codes. `palette.png` shows them as swatches. |
| `*.png` | Your finished pictures go here, straight in `art/`. None come with the game. |

![Everything to draw](guides/00-overview.png)

## Your first picture, step by step

1. Pick a picture from [the list](#the-list). The mug is a good first one:
   `mug.png`, 18 × 16 pixels.
2. Open `templates/mug.png` in your pixel art editor. To paint over the
   built-in mug, open `current/mug.png` instead. `guides/12-mug.png`
   explains the lines.
3. Add a new layer on top and draw on it. One pixel of the image is one
   pixel in the game, so don't scale anything up.
4. Hide or delete the template layer, so the guide lines don't end up in
   your picture.
5. Export a PNG named `mug.png` straight into this `art` folder, not into
   `templates/`.
6. Press F5 in the game. A note in the top left corner says how many of your
   pictures are in use. If a file was skipped, the note says which one and
   why.

Keep the game open while you draw. The loop is: change, export, F5, look.

**Editor tips.**
- Aseprite and LibreSprite are made for this. Their export only includes
  visible layers, so hidden guide lines stay out. Set the grid to a
  picture's cell size (in Aseprite: View > Grid > Grid Settings) to see the
  cells.
- Krita, GIMP and Photoshop work too. Draw with a hard 1-pixel pencil, with
  anti-aliasing off. Don't resize the image. In GIMP, write the PNG with
  File > Export As.
- Free in a browser: Piskel, Pixelorama.

## The rules

- **Exact size.** Use the size in pixels from the list. The game skips a
  file of any other size and says so.
- **Draw at 1x.** The game scales the whole screen up in whole steps (2x,
  3x, ...) to fit the monitor. Pixels stay square and sharp, and you never
  draw anything bigger.
- **PNG with transparency.** Transparent pixels let what's behind show
  through. Semi-transparent pixels work too and keep their colour, which
  suits glass, tape and shadows.
- **Exact name, lower case, straight in `art/`.** The game doesn't read
  subfolders. It warns about PNG files it doesn't recognise, and about names
  with capital letters.
- **Cells.** Many pictures are a strip of frames or icons side by side. The
  cells run left to right, with no gaps or borders between them. The
  stickers are a grid of 3 rows of 10, read like a book. The templates tint
  alternate cells blue and pink, so you can see where each one starts.
- **A file replaces all its cells.** To change only some of them, start from
  the file in `current/` and paint over the cells you want to change. The
  rest keep the built-in look.
- **Draw the thing, not the effects.** The game adds the shadows, the
  candle's glow, the steam, the rain, the Zzz and the hearts. It also moves
  things and picks which frame to show. You only draw the frames.
- **Anchors.** A red dot or line on a template marks where the picture meets
  the scene, such as the pixel that stands on the table or the row the cat
  lies on. Keep that spot in the same place and the picture lines up.

### What the guide colours mean

Each sheet in `guides/` explains its own lines by number. As a rule of
thumb:

| Colour | Usually means |
|---|---|
| Red | An anchor: where the picture meets the table, the sill or the page |
| Cyan | The outline of the thing itself, or the line it is centred on |
| Yellow | An area with a special job: a border that always shows, the part that repeats, a spot to keep clear |
| Green | Where the game puts something on top, or where the cards lie |
| Magenta | How much shows in smaller game windows |
| White | Something the game draws in front of this picture |
| Grey hatching | Not used: leave it empty |
| Blue and pink tints | Alternate cells |
| Blue grid lines | Perspective (on the table) |

## How much of the big pictures shows

The game draws on a small canvas, at least 640 × 360 and at most 960 × 540,
and scales it up. The notebook on the right is always 184 pixels wide. The
window and the table get the rest of the width.

So the three big pictures (the table, the view and the sill) are drawn
776 pixels wide, the most that can show. The middle of each picture is the
middle of the scene, and a narrower game shows only the middle. The window
also gets shorter on a shorter canvas, which hides the top of the view. The
table always shows its full height.

| Screen or window | Canvas | Width of the scene | Height of the glass |
|---|---|---|---|
| 1280 × 720, 1920 × 1080, 2560 × 1440, 3840 × 2160 | 640 × 360 | 456 | 100 |
| 1280 × 800 (Steam Deck), 1920 × 1200 | 640 × 400 | 456 | 140 |
| 1366 × 768 | 683 × 384 | 499 | 124 |
| 1600 × 900 | 800 × 450 | 616 | 190 |
| 2560 × 1080 | 853 × 360 | 669 | 100 |
| A 960 × 540 window | 960 × 540 | 776 (everything) | 280 (everything) |

Most players see the first row, so put the important things in the middle
456 pixels. The magenta boxes on the guides for the table, the view and the
sill mark these areas. To see the whole scene while you work, start the game
with `--window 960x540`.

## The list

The list runs in a good order to draw in: the cards first (they are on
screen all the time), then Mochi, the room and the small things. The number
is the guide sheet's number in `guides/`.

| # | File | What it is | Size | Cells |
|---|---|---|---|---|
| 01 | `card-blanks.png` | Blank card faces, one per card size | 150 × 34 | 5 of 30 × 34 |
| 02 | `card-ranks.png` | 2 to 10, J, Q, K, A | 143 × 9 | 13 of 11 × 9 |
| 03 | `card-pips.png` | The big suit symbols | 64 × 16 | 4 of 16 × 16 |
| 04 | `card-court.png` | Jack, Queen and King marks | 21 × 6 | 3 of 7 × 6 |
| 05 | `card-backs.png` | The 9 card backs | 252 × 32 | 9 of 28 × 32 |
| 06 | `card-backs-small.png` | The card backs, tiny, for menus | 99 × 17 | 9 of 11 × 17 |
| 07 | `cat.png` | Mochi, 10 frames | 460 × 34 | 10 of 46 × 34 |
| 08 | `table.png` | The table top, in perspective | 776 × 245 | 1 |
| 09 | `window-view.png` | The night sky and the town | 776 × 280 | 1 |
| 10 | `candle.png` | The candle, without its flame | 20 × 24 | 1 |
| 11 | `candle-flame.png` | 4 flames | 28 × 10 | 4 of 7 × 10 |
| 12 | `mug.png` | The mug of tea | 18 × 16 | 1 |
| 13 | `plant.png` | The pot plant on the sill | 16 × 20 | 1 |
| 14 | `window-sill.png` | The bottom of the window | 776 × 15 | 1 |
| 15 | `window-mullion.png` | An upright window bar | 7 × 280 | 1 |
| 16 | `stickers.png` | The 30 stickers | 90 × 27 | 30 of 9 × 9 (10 a row) |
| 17 | `upgrade-icons.png` | The upgrade badges | 176 × 16 | 11 of 16 × 16 |
| 18 | `talent-icons.png` | The Workshop badges | 90 × 18 | 5 of 18 × 18 |
| 19 | `panel.png` | The paper behind the menus | 24 × 24 | 1 |
| 20 | `panel-tape.png` | Washi tape for the panel corners | 36 × 6 | 2 of 18 × 6 |
| 21 | `buttons.png` | Buttons, in 7 states | 112 × 16 | 7 of 16 × 16 |
| 22 | `spiral.png` | One loop of the notebook's wire | 12 × 9 | 1 |

## Each picture

### 01 · card-blanks.png · 150 × 34

The blank face of a card. Cards get smaller towards the back of the table,
so there is one blank for each row's size, plus one for the deck and the
cards in the air.

| Cell | Used for | Card size |
|---|---|---|
| 1 | The back row (Hearts) | 22 × 26 |
| 2 | The second row (Diamonds) | 24 × 27 |
| 3 | The third row (Clubs) | 25 × 29 |
| 4 | The front row (Spades) | 26 × 30 |
| 5 | The deck and the cards in the air | 28 × 32 |

- Draw each card in the top left corner of its 30 × 34 cell, filling the
  cyan box exactly. The rest of the cell (hatched) is not used.
- The game puts the rank, the suit symbol and the court mark on top, in the
  green, yellow and magenta boxes. Keep those spots plain: a texture is
  fine, but a picture there would be covered.
- All 52 cards share these blanks.
- The game adds the card's shadow and a line under it for its edge, and it
  squashes and tilts the card as it flips. An empty place on the table shows
  its card faintly, which uses this art too.

<details><summary>Guide sheet</summary>

![card-blanks.png guide](guides/01-card-blanks.png)
</details>

### 02 · card-ranks.png · 143 × 9

The rank in each card's top left corner. 13 cells of 11 × 9: 2, 3, 4, 5, 6,
7, 8, 9, 10, J, Q, K, A.

- Draw them in white, with greys for shading. The game tints each rank with
  its suit's colour, so the same white 7 is red on the Hearts and blue on
  the Diamonds. Dark pixels stay dark, so an outline works.
- Each cell sits 3 pixels in from the card's left edge and 3 down from its
  top, on every size of card.
- The built-in letters are 7 pixels tall. The red line marks the row under
  them. You can use all 9 rows.

<details><summary>Guide sheet</summary>

![card-ranks.png guide](guides/02-card-ranks.png)
</details>

### 03 · card-pips.png · 64 × 16

The big suit symbol on each card. 4 cells of 16 × 16: Hearts, Diamonds,
Clubs, Spades.

- Drawn in full colour, as you paint them. The suit colours are Hearts
  #D52F38, Diamonds #2874D0, Clubs #27864A and Spades #7451B8.
- The cell is centred across the card, with its bottom row 2 pixels above
  the card's bottom edge.
- On the smallest cards the top left 11 × 4 pixels of the cell (yellow)
  overlap the rank. Keep that corner empty, or the symbol covers the bottom
  of the rank.

<details><summary>Guide sheet</summary>

![card-pips.png guide](guides/03-card-pips.png)
</details>

### 04 · card-court.png · 21 × 6

A small mark in the top right corner of the court cards. 3 cells of 7 × 6:
Jack, Queen, King. The built-in mark is the same gold crown on all three,
but each can have its own.

- The cell's top left corner is 10 pixels in from the card's right edge and
  2 down from its top.
- Aces have no mark.

<details><summary>Guide sheet</summary>

![card-court.png guide](guides/04-card-court.png)
</details>

### 05 · card-backs.png · 252 × 32

The card backs, at full size. 9 cells of 28 × 32:

| Cell | Back | How it's unlocked |
|---|---|---|
| 1 | Classic | The deck you start with |
| 2 | Wax | Seal your first deck |
| 3 | Shelf | Seal ten decks |
| 4 | Swift | Deal a perfect deck within 15 minutes of a new deck |
| 5 | Jester | Complete the Court Holiday House Rule |
| 6 | Ledger | Complete the Tight Budget House Rule |
| 7 | Midnight | Complete the Low Ceiling House Rule |
| 8 | Gold Leaf | Complete the Hands On House Rule |
| 9 | Hourglass | Complete the Slow Hands House Rule |

- The deck and the cards in the air show the whole back.
- Smaller cards keep the 4-pixel border (yellow) and show only the middle of
  the rest, cropped around its centre. The smallest cards show only the red
  box (14 × 18). Keep the important part of the design inside it.
- The straight parts of the border are cropped too, so keep the border plain
  or evenly patterned along its length. The corners always show whole.

<details><summary>Guide sheet</summary>

![card-backs.png guide](guides/05-card-backs.png)
</details>

### 06 · card-backs-small.png · 99 × 17

The same 9 backs, tiny, in the same order. 9 cells of 11 × 17. The menus use
them to show your sealed decks and to pick a back. Built in: an ink outline,
a cream border, the pattern and a small mark in the middle.

<details><summary>Guide sheet</summary>

![card-backs-small.png guide](guides/06-card-backs-small.png)
</details>

### 07 · cat.png · 460 × 34

Mochi, who sleeps at the back of the table. 10 frames of 46 × 34:

| Frame | Pose | When it shows |
|---|---|---|
| 1 | Asleep, breathing in | Most of the time: 1 and 2 take turns, one breath every 3.8 seconds |
| 2 | Asleep, breathing out | Also the only frame shown with reduced motion on |
| 3 | Asleep, ear twitch | Now and then, and when a suit comes home |
| 4 | Asleep, tail curl | Now and then, while purring, and after the ear twitch for a suit |
| 5 | Head up, looking at the cards | A look round, for a record or a found sticker pack |
| 6 | Head up, looking at you | In the middle of a look round |
| 7 | Slow blink | During a look round, and when settling back down |
| 8 | Pleased | Stroked during a look round, and settling after sitting up |
| 9 | Sitting up | A perfect or sealed deck: 9 and 10 take turns every 0.3 seconds, so the tail swishes |
| 10 | Sitting up, tail swish | |

- The bottom row (red) is the table: Mochi lies on it.
- The middle column (cyan) stands over the cat's spot on the table.
- Asleep, Mochi should fit in the yellow box (the bottom 26 rows), because
  clicks and strokes land there. Awake frames can reach the top rows.
- The game adds the shadow, the Zzz, the "!" and the hearts.

<details><summary>Guide sheet</summary>

![cat.png guide](guides/07-cat.png)
</details>

### 08 · table.png · 776 × 245

The table top, seen from the chair. It runs from the bottom of the screen up
to the wall under the window sill.

- Draw it in perspective. Each square of the blue grid is the same size on
  the table, so the squares get smaller towards the back.
- The 52 cards lie on the green boxes: Hearts at the back, Spades at the
  front, 2 up to Ace from left to right. The built-in table has a felt mat
  under them (yellow outline), but you can paint anything.
- The deck, the buttons and the last deal's score are drawn over the bottom
  strip (white).
- Leave out the candle, the mug and Mochi. They are drawn on top from their
  own files, in the red boxes.
- Paint the candlelight into the table yourself. The game only adds a soft
  glow around the flame.
- See [how much shows](#how-much-of-the-big-pictures-shows). The table
  always shows its full height. A narrower game shows only the middle (the
  magenta boxes).

<details><summary>Guide sheet</summary>

![table.png guide](guides/08-table.png)
</details>

### 09 · window-view.png · 776 × 280

The night outside the window: the sky and the town.

- The bottom of the picture is the bottom of the glass. A shorter game shows
  only the bottom part, and a narrower one only the middle (the magenta
  boxes). Keep the best parts low and central: most players see only the
  bottom 100 rows of the middle 456 columns.
- The window bars (white) are drawn in front, and so is the misted patch
  where the odds are written (yellow, shown for a 640 × 360 game).
- The game adds the rain, the drops on the glass and the fairy lights.

<details><summary>Guide sheet</summary>

![window-view.png guide](guides/09-window-view.png)
</details>

### 10 · candle.png · 20 × 24

The candle in its dish, without the flame.

- The red pixel (10, 21) stands on the candle's spot on the table.
- The yellow pixel (9, 2) is the top of the wick. The flame sits just above
  it.
- The game adds the shadow and the glow. The flame comes from
  `candle-flame.png`.

<details><summary>Guide sheet</summary>

![candle.png guide](guides/10-candle.png)
</details>

### 11 · candle-flame.png · 28 × 10

Four flames that the game flickers between. 4 cells of 7 × 10: short, tall,
leaning left, leaning right. It shows short and tall while the air is
still, and the leaning ones as the flame sways.

- Column 3 of each cell (cyan) is straight above the wick.
- The bottom pixel of column 3 (red) is the foot of the flame, just above
  the wick.
- The game adds the warm glow.

<details><summary>Guide sheet</summary>

![candle-flame.png guide](guides/11-candle-flame.png)
</details>

### 12 · mug.png · 18 × 16

The mug of tea.

- The red pixel (7, 15) stands on the mug's spot on the table.
- Steam rises in columns 5 and 9 (green), starting 2 pixels above the
  highest pixel you draw. A taller mug still steams from its rim.
- The game adds the shadow and the steam.

<details><summary>Guide sheet</summary>

![mug.png guide](guides/12-mug.png)
</details>

### 13 · plant.png · 16 × 20

The pot plant on the window sill, near its right-hand end.

- The red pixel (8, 19) stands on the sill.
- The yellow line (row 15) is the back of the sill's top. The pot stands
  4 rows in front of it.

<details><summary>Guide sheet</summary>

![plant.png guide](guides/13-plant.png)
</details>

### 14 · window-sill.png · 776 × 15

The bottom of the window, across the whole scene.

- Rows 0 to 3 (cyan) are the rail at the bottom of the glass.
- Rows 4 to 10 (yellow) are the top of the sill.
- Rows 11 to 14 (green) are its front, in shade. The table starts just
  below.
- A narrower game shows only the middle (the magenta boxes). The plant
  stands near the right-hand end of whatever shows (the red boxes).

<details><summary>Guide sheet</summary>

![window-sill.png guide](guides/14-window-sill.png)
</details>

### 15 · window-mullion.png · 7 × 280

One upright bar of the window. The game draws two, about a fifth of the way
in from each side.

- Columns 0 to 5 (cyan) are the bar.
- Column 6 (yellow) is its shadow on the glass. Semi-transparent black works
  well.
- The bottom of the picture meets the rail at the bottom of the glass. A
  shorter game shows only the bottom part (the magenta lines).

<details><summary>Guide sheet</summary>

![window-mullion.png guide](guides/15-window-mullion.png)
</details>

### 16 · stickers.png · 90 × 27

The 30 stickers, in a grid of 9 × 9 cells, 10 to a row. Cells 1 to 10 are
the top row, 11 to 20 the middle and 21 to 30 the bottom.

- Draw each whole sticker, edge and all. The built-in edge colour shows the
  rarity: white for common, blue for uncommon, gold for rare. Transparent
  pixels let the table show through: the built-in stickers have their
  corners cut off.
- The game adds the shadow on the table, an outline when a sticker is shown
  large, and the shine on foil stickers.

| # | Sticker | Rarity | What it does |
|---|---|---|---|
| 1 | Magnet | Common | This slot's card +30% lock, the slots either side +10%. |
| 2 | Anchor | Rare | This slot's card always locks in place. |
| 3 | Bookends | Common | The first and last card of this section +30% lock. |
| 4 | Favourite Suit | Common | This section's cards +12% lock. |
| 5 | Homebody | Uncommon | Tidy Piles pulls this section's suit home 30% more often. |
| 6 | Royal Guard | Uncommon | The J, Q, K and A of this section +25% lock. |
| 7 | Underdog | Uncommon | Your lowest suit upgrade's 13 cards +15% lock. |
| 8 | Neat Freak | Common | Tidy Piles pulls every suit home 10% more often. |
| 9 | Court Jester | Uncommon | The Tens count as court cards: the Jacks upgrade helps them too. |
| 10 | Small Fry | Common | Every 2, 3 and 4 +10% lock. |
| 11 | Four-Leaf Clover | Rare | Every card +3% lock. |
| 12 | Spotlight | Common | An exact card in this slot scores x5. |
| 13 | Bookmark | Uncommon | A miss in this slot doesn't end your run of stars. |
| 14 | Pair | Common | This slot and the next both exact: both score x3. |
| 15 | Lucky Sevens | Common | Sevens score x7. |
| 16 | Royal Court | Uncommon | Deal x1.5 for each suit whose J, Q, K and A are all exact. |
| 17 | Rainbow | Uncommon | Deal x2 when every suit has 5 or more exact cards. |
| 18 | Near Miss | Common | A card one slot away from its own place scores 10. |
| 19 | So Close | Rare | Deal x10 when exactly two cards swapped places. |
| 20 | Tally | Common | Points +5% for every 100 deals since you kept it (up to x3). |
| 21 | Piggy Bank | Uncommon | After each deal, pays 0.5% of your banked points (no more than the deal itself). |
| 22 | Slow and Steady | Common | Points x2 while Quick Hands is level 5 or lower. |
| 23 | Night Owl | Uncommon | Points x1.5 while the game is in the background. |
| 24 | Glass | Rare | Points x3. Each deal has a 1 in 60 chance to break it. |
| 25 | Twelve's Enough | Uncommon | A suit bonus needs only 12 of its 13 cards exact. |
| 26 | Collector | Uncommon | Points +10% for each different sticker on the row. |
| 27 | Mirror | Rare | Works as a copy of the nearest sticker to its left. |
| 28 | Metronome | Common | Auto-Deal's pause between deals is halved. |
| 29 | Coupon | Uncommon | Upgrade prices -25%, but points -20%. |
| 30 | Magnifier | Uncommon | Sticker packs offer one more sticker to choose from. |

<details><summary>Guide sheet</summary>

![stickers.png guide](guides/16-stickers.png)
</details>

### 17 · upgrade-icons.png · 176 × 16

The badge beside each upgrade in the notebook. 11 cells of 16 × 16: Hearts,
Diamonds, Clubs, Spades, Jacks, Queens, Kings, Aces, Quick Hands (deals
faster), Tidy Piles (sends stray cards to their own suit) and Auto-Deal.

<details><summary>Guide sheet</summary>

![upgrade-icons.png guide](guides/17-upgrade-icons.png)
</details>

### 18 · talent-icons.png · 90 × 18

The badge beside each talent in the Workshop, where Seals are spent between
decks. 5 cells of 18 × 18:

| Cell | Talent | What it does |
|---|---|---|
| 1 | Old Habits | Every deck starts with Auto-Deal |
| 2 | Big Tips | More points |
| 3 | Bulk Discount | Cheaper upgrades |
| 4 | Warm Hands | Start each deck with Quick Hands levels |
| 5 | Sticky Fingers | More sticker spots at the start of a deck |

<details><summary>Guide sheet</summary>

![talent-icons.png guide](guides/18-talent-icons.png)
</details>

### 19 · panel.png · 24 × 24

The paper behind the menus. It stretches to any size by repeating:

- The four 8 × 8 corners are kept as drawn.
- The edges and the middle (yellow) repeat to fill the panel, so keep them
  plain or make them tile.
- The game adds the shadow (the same shape, darkened) and the tape.

<details><summary>Guide sheet</summary>

![panel.png guide](guides/19-panel.png)
</details>

### 20 · panel-tape.png · 36 × 6

Two strips of washi tape that hold a panel up, across its top corners and
half above its edge. 2 cells of 18 × 6: left (pink), right (mint).
Semi-transparent tape looks like the real thing.

<details><summary>Guide sheet</summary>

![panel-tape.png guide](guides/20-panel-tape.png)
</details>

### 21 · buttons.png · 112 × 16

The buttons. 7 cells of 16 × 16: gold, gold hover, gold pressed, paper,
paper hover, paper pressed, disabled. Gold is for the main action, paper
for the rest.

- Like the panel, a button stretches to fit its label. The 5 × 5 corners are
  kept, and the edges and the middle (yellow) repeat. Buttons are 14 to 26
  pixels tall.
- Keep the middle plain: the label is written on top.
- The game draws a pressed button one pixel lower, and adds a shadow line
  under the others.

<details><summary>Guide sheet</summary>

![buttons.png guide](guides/21-buttons.png)
</details>

### 22 · spiral.png · 12 × 9

One loop of the notebook's wire binding. It repeats every 9 pixels down the
left edge of the page. Column 5 (red) is the page's left edge.

<details><summary>Guide sheet</summary>

![spiral.png guide](guides/22-spiral.png)
</details>

## Where the game looks for the folder

- First, an `art` folder in the folder the game was started from. If there
  isn't one, it tries an `art` folder next to the game's program file, then
  in each of the four folders above it. So an unzipped release and the
  source folder both find this folder.
- `--art FOLDER` on the command line uses another folder, for example to
  switch between two sets of art.
- `--no-art` uses only the built-in art.
- F5 reloads the folder at any time.

When a file is skipped, the game says why in the top left corner and in the
console (start the game from a terminal to see the console). The built-in
art stands in for it. The reasons are:

- `cat.png is 46x34 but must be 460x34`: the wrong size.
- `cat.png could not be read (save it as a PNG)`: the file isn't a PNG.
- `kat.png is not one of the art files`: a name the game doesn't know.
  Check the spelling against the list.
- `Cat.png: file names must be lower case (cat.png)`: rename it.

## Shipping your art with the game

Pictures in this folder go out with the game. The release packages
(`scripts/package.sh`) copy the whole `art` folder next to the program, and
the game finds it there. So once your art is saved here and committed, it
is the game's art for everyone who downloads it. Players can still swap in
their own pictures the same way.

## What can't be replaced yet

These are drawn by code, so a PNG can't replace them yet:

- The font.
- The notebook page (the paper, its ruled lines and margin). Only its wire
  binding is a picture (`spiral.png`).
- The wall beside the window.
- The little suit symbols and stars in the notebook and the menus.
- The rain, the drops and mist on the glass, the fairy lights, the glows,
  the shadows, and the sparkles and pops.

## Making the kit again

The game writes this kit itself:

```bash
52Cards --export-art art
```

This rewrites `templates/`, `current/`, `guides/` and `palette/` from the
game's own code. Your pictures in `art/` itself are never touched, but don't
keep work inside those four folders.
