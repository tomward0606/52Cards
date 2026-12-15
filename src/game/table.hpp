// The main screen: the row of 52 slots, the deck, the shuffle button, the
// upgrade panels and everything that celebrates a good deal.
#pragma once
#include <array>
#include <string>
#include <vector>

#include "../core/facts.hpp"
#include "../core/rng.hpp"
#include "../core/rules.hpp"
#include "../core/stickers.hpp"
#include "dealer.hpp"
#include "fx.hpp"
#include "ui.hpp"

struct App;

class TableScreen : public Dealer::Events {
public:
    explicit TableScreen(App& app);

    void enter();          // a game was just loaded or started
    void settle();         // finish a deal in progress at once (before saving or leaving)
    void frame(float dt);  // update, then draw
    void refresh();        // levels changed: recompute odds and expectations
    void celebrateSeal(int seals);  // a deck was just sealed: fresh table and a ceremony
    bool dealing() const { return dealer_.busy(); }

    // Hooks for test scripts.
    void scriptDeal() { wantDeal_ = true; }
    void scriptForcePerfect() { forcePerfect_ = true; }

    // Dealer::Events
    void onGather() override;
    void onRiffle() override;
    void onLaunch(int pos) override;
    void onLand(int pos) override;
    void onReveal(int pos) override;
    void onFinish() override;

private:
    struct Expect {
        double exact = 0;   // exact cards per deal
        double points = 0;  // points per deal
    };
    struct Layout {
        int W = 640, H = 360;
        int barH = 32;
        int tableTop = 32, tableBottom = 194;
        int rowX = 4, rowY = 130;
        int deckX = 10, deckY = 54;
        ui::Rect shuffle, autoSw, pack, menu;
        int sumX = 150, sumY = 44;
        int oddsRight = 636;
        int panelY = 202, panelH = 152, panelW = 204;
        int panelX[3] = {8, 218, 428};
    };

    void computeLayout();
    void handleKeys();
    void update(float dt);
    void startDeal();
    void tryBuy(int u);
    void setAuto(bool on);
    Expect expectFor(const fc::Levels& lv) const;
    const Expect& nextExpect(int u);
    double cycleSeconds() const;
    std::string hint() const;
    void nextFact();  // pick a new comparison for the odds readout

    // Stickers.
    void openPack();                    // buy or open a pack, then show the offer
    void placeAt(int slot);             // stick the held sticker on a slot
    void wiggleType(int type);          // the stickers of a type do a little hop
    void previewAt(int slot);           // odds if the held sticker went on this slot

    int slotX(int p) const;
    Vector2 deckTop() const;

    void drawTopBar();
    void drawTable();
    void drawRow();
    void drawDeck();
    void drawFlyers();
    void drawControls();
    void drawSummary();
    void drawOdds();
    void drawPanels();
    void drawUpgrade(int u, int x, int y, int w);
    void drawUpgradeIcon(int u, int x, int y);
    void drawRecords(int x, int y, int w, int h);
    void drawStickers();
    void drawPackButton();
    void drawPlacing();
    void upgradeTip(int u);
    void slotTip(int p);

    App& app_;
    Dealer dealer_;
    Fx fx_;
    fc::Rng dealRng_, fxRng_, packRng_;
    fc::DealResult deal_{};
    bool shown_ = false;  // deal_ is (or is being) shown on the table

    // Running totals of the deal being revealed.
    double liveGain_ = 0;
    int liveExact_ = 0, liveSuit_ = 0, liveRank_ = 0, liveRun_ = 0, liveBestRun_ = 0;
    std::array<int, fc::kSuits> liveSection_{};

    float autoTimer_ = -1;  // counts down to the next automatic deal
    float winTimer_ = -1;   // counts down to the "perfect deck" screen
    bool wantDeal_ = false, forcePerfect_ = false;
    bool firstSuitShown_ = false;  // the "first full suit" banner has played
    int bestBefore_ = 0;

    double odds_ = 0, oddsLogShown_ = -68;
    fc::DealOdds dealOdds_{};  // per-card chances with this deck's stickers

    // Stickers: the one in hand, where it came from (-1 = from a pack), the
    // odds preview while choosing a slot, and little hops when they work.
    int heldFrom_ = -1;
    int previewSlot_ = -2;
    double previewP_ = 0;
    fc::DealOdds previewOdds_{};
    std::array<float, fc::kCards> wiggle_{};
    float packDenied_ = 0, placeDenied_ = 0, throwArmed_ = 0;

    // The comparison under the odds ("Same odds as ..."), and when to change it.
    fc::FactPicker facts_;
    fc::Comparison fact_;
    std::vector<std::string> factLines_;
    float factTimer_ = 0, factAge_ = 0;
    double factOdds_ = 0;
    Expect expect_;
    std::array<Expect, fc::kUpgradeCount> next_{};
    std::array<bool, fc::kUpgradeCount> nextValid_{};
    std::array<float, fc::kUpgradeCount> flash_{}, denied_{};
    std::array<float, fc::kCards> shimmer_{};
    float gainBump_ = 0;

    // Points earned over the last 20 seconds, for the rate shown by the score.
    std::array<double, 20> rateBuckets_{};
    int rateIndex_ = 0;
    float rateClock_ = 0;
    double rate_ = 0;

    Layout L;
};
