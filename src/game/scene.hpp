// The 2.5D scene both screens sit in: a table by a rainy window at night,
// seen from the chair. A candle, a mug of tea and a sleeping cat share the
// table with the cards.
//
// The table is drawn in perspective: a point on it is given in table units
// as X (left to right, 0 in the middle) and Z (depth, 0 at the nearest row of
// cards, growing towards the window), plus a height above it. The cards lie
// in a 4 x 13 grid, Hearts on the far row and Spades on the near one. Cards
// at rest are drawn from sprites made at each row's size, so their pixels
// stay crisp; cards in the air are scaled freely.
#pragma once
#include "dealer.hpp"
#include "raylib.h"
#include "ui.hpp"

namespace scene {

constexpr int kSidebarW = 184;  // the notebook down the right-hand side
constexpr int kRows = 4, kCols = 13;
constexpr int kSizes = 5;       // sprite sizes: the four rows, far to near, then one for the deck
constexpr float kBackZ = 200.0f;  // the table's back edge, against the wall

void load();    // after font::load() and artkit::load(): builds the card sprites
void unload();
void reloadArt();  // after artkit::load() again: rebuilds whatever replacement art changes

// Lays the scene out in the left `width` pixels of a canvas `height` tall.
// Cheap when nothing changed; re-bakes the table and sky when it did.
void layout(int width, int height);

int width();
int height();
int tableY();       // where the table meets the wall, under the sill
int sillY();        // top of the window sill
int glassBottom();  // bottom of the window glass
int frontY();       // top of the strip in front of the cards, for the controls
ui::Rect centrePane();  // the middle pane of the window
ui::Rect mistRect();    // the misted patch on it, where things are written

float scaleAt(float z);
Vector2 project(float x, float z, float height = 0);
int rowOf(int pos);
Vector2 slotWorld(int pos);  // X, Z of a slot's centre
ui::Rect slotRect(int pos);  // a card at rest on its slot
int spriteW(int size);
int spriteH(int size);
ui::Rect deckRect();         // the top card of a full deck
Vector2 deckWorld();

// The window: sky, city and rain behind the glass, then (after anything
// written on the glass) the frame, the sill and the fairy lights.
void drawWindow(double t, bool still);
void drawFog(ui::Rect r);  // a patch of misted glass to write on
void drawWindowFrame(double t, bool still);
void drawTable();

// Mochi, the cat on the table. Mochi sleeps through most deals but wakes for
// the good ones: a twitch in a dream, a look round for a record, and sitting
// up, delighted, for a perfect deck. Strokes start a purr.
enum class CatMood { Asleep, Stir, Peek, Cheer };
struct Cat {
    CatMood mood = CatMood::Asleep;
    float t = 0;                       // seconds into the reaction
    float petted = 0;                  // seconds of purring left
    float asleepFor = 99;              // seconds since falling back asleep
    float stirRest = 0, peekRest = 0;  // seconds before it reacts again
    bool still = false;                // reduced motion: sleeps through everything
    const char* why = "";              // what woke it, for the tooltip

    void update(float dt);
    // Starts a reaction. A smaller one never cuts into a bigger one, and a
    // cat that has just looked round only twitches. True if it started.
    bool react(CatMood m, const char* reason = "");
    bool pet();  // true when the stroke starts a purr
    const char* name() const;  // "asleep", "stir", "peek" or "cheer"
    const char* tip() const;
};

// Candle, mug and cat.
void drawProps(double t, bool still, const Cat& cat);
ui::Rect catRect();  // the sleeping cat, for clicks and tooltips

// Cards. A pose is where a card is and how it is turned: its centre on
// screen, its size, how far it has turned over (0 face down, 1 face up; the
// card is edge-on at 0.5) and how high it is off the table.
struct Pose {
    float x = 0, y = 0;      // centre on screen
    float w = 0, h = 0;      // size flat on the table at this depth
    float lift = 0;          // height above the table, in table units
    float turn = 1;          // 0 face down .. 1 face up
    float rot = 0;           // spin in degrees
    float groundX = 0, groundY = 0;  // the point under the card (for its shadow)
};
Pose restPose(int pos);
Pose flipPose(int pos, float k);                     // turning face up on its slot, k 0..1
Pose flightPose(const Dealer::Flyer& f, int deckCount);  // between the deck and a slot
void drawPose(int card, const Pose& p, float alpha = 1.0f);
// A card lying still: crisp sprite, a soft shadow and its edge.
void drawRest(int card, bool faceUp, int pos, int dy = 0, Color tint = WHITE);
void drawGhost(int pos);  // the faint card that marks an empty slot
// The deck: `count` cards stacked, split and riffled while `riffle` runs 0..1.
void drawDeck(int count, float riffle, bool riffling);

// For the art kit (artkit.hpp): the built-in art for a file (an artkit::Id),
// laid out the way a replacement would be. The table and the view lay the
// scene out at its biggest, 776 x 540, to draw it.
Image builtinArt(int id);
Vector2 propBase(int which);  // where the candle (0), mug (1) and cat (2) stand
Rectangle matArea();          // the built-in mat, in table units: x is X, y is Z
// Where the parts of a card face go on a card w x h, from its top left: the
// rank's 11 x 9 box, the suit symbol's 16 x 16 box and the 7 x 6 court mark
// of Jacks, Queens and Kings.
struct FaceLayout {
    ui::Rect rank, pip, court;
};
FaceLayout faceLayout(int w, int h);

}  // namespace scene
