// Runs the animation of a deal: the old cards sweep back to the deck, the
// deck is riffled, then cards leave one at a time, fly to their slots and
// flip face up. It only tracks timing; the table screen draws it and reacts
// to the events (sounds, points, effects).
#pragma once
#include <array>
#include <vector>

#include "../core/rules.hpp"

class Dealer {
public:
    enum class Phase { Idle, Gather, Riffle, Deal, Done };
    enum class SlotState { Empty, Incoming, Flipping, Up };

    struct Slot {
        int card = -1;
        SlotState state = SlotState::Empty;
        float t = 0;          // time in the current state
        bool revealed = false;
        float flash = 0;      // 1 -> 0 after the reveal
        float bounce = -1;    // >= 0 while bouncing (celebrations)
    };
    struct Flyer {
        int pos;
        int card;
        float t, dur;
        bool gather;  // true: slot -> deck, false: deck -> slot
    };
    struct Events {
        virtual ~Events() = default;
        virtual void onGather() {}
        virtual void onRiffle() {}
        virtual void onLaunch(int) {}
        virtual void onLand(int) {}
        virtual void onReveal(int) {}
        virtual void onFinish() {}
    };

    void start(const fc::Arrangement& at, const fc::DealTiming& timing, bool reducedMotion);
    void update(float dt, Events& ev);
    void finishNow(Events& ev);  // reveal everything at once (e.g. before quitting)
    void clearTable();           // empty row, full deck

    bool busy() const { return phase_ == Phase::Gather || phase_ == Phase::Riffle || phase_ == Phase::Deal; }
    Phase phase() const { return phase_; }
    float phaseProgress() const;  // 0..1 through gather or riffle
    float dealProgress() const;   // share of cards revealed
    int inDeck() const { return inDeck_; }
    const Slot& slot(int p) const { return slots_[p]; }
    const std::vector<Flyer>& flyers() const { return flyers_; }
    const fc::DealTiming& timing() const { return timing_; }
    void bounce(int from, int to, float stagger);  // a little wave over slots [from, to)

private:
    void launch(int pos, float overshoot, Events& ev);
    void land(int pos, float overshoot, Events& ev);
    float riffleTime() const;

    Phase phase_ = Phase::Idle;
    std::array<Slot, fc::kCards> slots_{};
    std::vector<Flyer> flyers_;
    fc::Arrangement at_{};
    fc::DealTiming timing_{};
    float phaseT_ = 0, clock_ = 0;
    int launched_ = 0;
    int inDeck_ = fc::kCards;
    bool instant_ = false;
    bool announced_ = false;  // gather/riffle sound sent for this phase
};
