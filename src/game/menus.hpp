// The title screen and the menus drawn over the game: pause, settings,
// how to play, "start over?" and the perfect-deck screen.
//
// The title shows the same room as the game: the name written in the mist on
// the window, a demo deal on the table and the menu on the notebook's cover.
#pragma once
#include "../core/rng.hpp"
#include "../core/rules.hpp"
#include "dealer.hpp"
#include "scene.hpp"
#include "ui.hpp"

struct App;

class TitleScreen : public Dealer::Events {
public:
    explicit TitleScreen(App& app);
    void enter();
    void frame(float dt);

    void onFinish() override;

private:
    void drawAttract();               // the demo deal on the table
    void drawLogo(ui::Rect mist);     // written in the misted window
    void drawCover(int x, int w, int h);  // the notebook's cover, with the menu on it
    void drawIntro(int x, int y, int w);  // in front of the cards: what the game is, or the save

    App& app_;
    Dealer dealer_;
    fc::Rng rng_;
    fc::DealResult deal_{};
    float wait_ = 0.6f;   // until the next demo deal
    double t_ = 0;        // scene clock
    scene::Cat cat_;      // Mochi, asleep on the table here too
};

namespace menus {
// Draws and runs whichever menu is open (if any), on top of the screen.
void frame(App& app);
} // namespace menus
