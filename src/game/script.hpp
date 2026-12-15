// Test scripts: plain text files that drive the game frame by frame, so
// screenshots and smoke tests are repeatable (run with --script FILE).
//
//   wait N            run N frames
//   move X Y          move the mouse (canvas pixels)
//   click X Y         click at a point
//   key NAME          press a key: SPACE ENTER ESCAPE A S UP DOWN LEFT RIGHT TAB F5 F11 0-9
//   shot FILE [S]     save the canvas as a PNG, scaled up S times (default 1)
//   window W H        resize the window
//   points N          set the points
//   level NAME N      set an upgrade level (hearts ... aces, speed, sort, auto)
//   auto on|off       switch auto-deal
//   deal              start a deal
//   finish            finish the current deal at once
//   perfect           make the next deal perfect
//   stat NAME N       set a record: deals, best, run, suits, time, perfects
//   seals N           set the unspent Seals
//   talent NAME N     set a talent: old-habits, big-tips, bulk-discount, warm-hands,
//                     sticky-fingers
//   sticker NAME SLOT [foil]  stick a sticker on the row (names in lower case,
//                     hyphens for spaces: magnet, favourite-suit, twelves-enough)
//   packs N           set the found packs waiting to be opened
//   offer NAME ...    open a pack offering these stickers
//   rule NAME         pick the House Rule for the next sealed deck:
//                     none, court-holiday, tight-budget, low-ceiling, hands-on, slow-hands
//   setting NAME N    music, sfx, rain, shake, motion (reduced motion)
//   go play|new|title open the game, start a new one or go to the title
//   menu NAME         open pause, settings, help, confirm, win, seal, workshop, collection,
//                     pack or album
//   cat stir|peek|cheer  wake Mochi as a deal would
//   log TEXT          print a line
//   expect WHAT ...   check the game state; a failed check makes the run
//                     exit with code 2. WHAT is one of:
//                       screen title|table    overlay none|pause|settings|help|confirm|win|
//                                             seal|workshop|collection|pack|album
//                       level NAME N          deals N    points-at-least N    auto on|off
//                       seals N    decks N    talent NAME N    rule NAME    back N
//                       stickers N (on the row)    held yes|no    offer N    waiting N
//                       album N (kinds kept)    sticker-at SLOT NAME|none
//                       cat asleep|stir|peek|cheer
//   quit              end the run
#pragma once
#include <sstream>
#include <string>
#include <vector>

struct App;
class TableScreen;

class Script {
public:
    bool load(const std::string& path);
    bool active() const { return loaded_; }
    // Runs commands up to the next wait; call once per frame before input.
    void step(App& app, TableScreen& table);
    // A screenshot requested this frame: file name and scale ("" if none).
    bool takeShot(std::string& file, int& scale);
    bool failed() const { return failed_; }
    int checks() const { return checks_; }

private:
    std::vector<std::string> lines_;
    std::vector<int> lineNo_;  // where each command is in the file
    size_t pc_ = 0;
    int wait_ = 0;
    bool loaded_ = false, failed_ = false;
    bool releasePending_ = false;
    int checks_ = 0;
    void expect(App& app, TableScreen& table, std::istringstream& ss);
    std::string shot_;
    int shotScale_ = 1;
};
