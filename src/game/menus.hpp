// The title screen and the menus drawn over the game: pause, settings,
// how to play, "start over?" and the perfect-deck screen.
#pragma once
#include "../core/rng.hpp"
#include "../core/rules.hpp"
#include "dealer.hpp"

struct App;

class TitleScreen : public Dealer::Events {
public:
    explicit TitleScreen(App& app);
    void enter();
    void frame(float dt);

    void onFinish() override;

private:
    void drawAttractRow(int rowX, int rowY);

    App& app_;
    Dealer dealer_;
    fc::Rng rng_;
    fc::DealResult deal_{};
    float wait_ = 0.6f;  // until the next demo deal
};

namespace menus {
// Draws and runs whichever menu is open (if any), on top of the screen.
void frame(App& app);
} // namespace menus
