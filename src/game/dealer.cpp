#include "dealer.hpp"

#include <algorithm>

void Dealer::start(const fc::Arrangement& at, const fc::DealTiming& timing, bool reducedMotion) {
    at_ = at;
    timing_ = timing;
    instant_ = reducedMotion;
    flyers_.clear();
    phaseT_ = clock_ = 0;
    launched_ = 0;
    announced_ = false;
    // Sweep any cards on the table back to the deck.
    bool any = false;
    for (int p = 0; p < fc::kCards; ++p) {
        Slot& s = slots_[p];
        if (s.state == SlotState::Empty) continue;
        any = true;
        if (!instant_) {
            // Cards nearest the deck arrive first, so the row sweeps up from the left.
            const float stagger = 0.55f + 0.45f * static_cast<float>(p) / (fc::kCards - 1);
            flyers_.push_back(Flyer{p, s.card, 0, static_cast<float>(timing_.gather) * stagger, true});
        } else {
            ++inDeck_;
        }
        s = Slot{};
    }
    if (instant_) inDeck_ = fc::kCards;
    phase_ = (any && !instant_) ? Phase::Gather : Phase::Riffle;
}

void Dealer::clearTable() {
    slots_.fill(Slot{});
    flyers_.clear();
    inDeck_ = fc::kCards;
    phase_ = Phase::Idle;
}

// With reduced motion the cards appear without flying or flipping, so the
// riffle waits for that time instead and a deal takes exactly as long.
float Dealer::riffleTime() const {
    const double t = instant_ ? timing_.gather + timing_.riffle + timing_.flight + timing_.flip : timing_.riffle;
    return static_cast<float>(t);
}

float Dealer::phaseProgress() const {
    if (phase_ == Phase::Gather) return std::min(1.0f, phaseT_ / std::max(0.001f, static_cast<float>(timing_.gather)));
    if (phase_ == Phase::Riffle) return std::min(1.0f, phaseT_ / std::max(0.001f, riffleTime()));
    return 0;
}

float Dealer::dealProgress() const {
    switch (phase_) {
    case Phase::Gather:
    case Phase::Riffle: return 0;
    case Phase::Deal: {
        int up = 0;
        for (const Slot& s : slots_) up += s.revealed ? 1 : 0;
        return static_cast<float>(up) / fc::kCards;
    }
    default: return 1;
    }
}

void Dealer::bounce(int from, int to, float stagger) {
    for (int p = std::max(0, from); p < std::min(fc::kCards, to); ++p) slots_[p].bounce = -stagger * (p - from);
}

void Dealer::launch(int pos, float overshoot, Events& ev) {
    --inDeck_;
    Slot& s = slots_[pos];
    s = Slot{};
    s.card = at_[pos];
    s.state = SlotState::Incoming;
    ev.onLaunch(pos);
    if (instant_ || timing_.flight <= 0) {
        land(pos, 0, ev);
        return;
    }
    flyers_.push_back(Flyer{pos, s.card, overshoot, static_cast<float>(timing_.flight), false});
}

void Dealer::land(int pos, float overshoot, Events& ev) {
    Slot& s = slots_[pos];
    s.state = SlotState::Flipping;
    s.t = overshoot;
    ev.onLand(pos);
    if (instant_) {
        s.state = SlotState::Up;
        s.revealed = true;
        s.flash = 1.0f;
        ev.onReveal(pos);
    }
}

void Dealer::update(float dt, Events& ev) {
    for (Slot& s : slots_) {
        s.flash = std::max(0.0f, s.flash - dt * 3.0f);
        if (s.bounce > -100) {
            s.bounce += dt;
            if (s.bounce > 0.35f) s.bounce = -1000;
        }
    }

    switch (phase_) {
    case Phase::Gather: {
        phaseT_ += dt;
        for (Flyer& f : flyers_) f.t += dt;
        const size_t before = flyers_.size();
        flyers_.erase(std::remove_if(flyers_.begin(), flyers_.end(), [](const Flyer& f) { return f.t >= f.dur; }),
                      flyers_.end());
        inDeck_ += static_cast<int>(before - flyers_.size());
        if (!announced_) {
            announced_ = true;
            ev.onGather();
        }
        if (flyers_.empty() && phaseT_ >= timing_.gather * 0.98f) {
            inDeck_ = fc::kCards;
            phase_ = Phase::Riffle;
            phaseT_ = 0;
            announced_ = false;
        }
        break;
    }
    case Phase::Riffle:
        if (!announced_) {
            announced_ = true;
            ev.onRiffle();
        }
        phaseT_ += dt;
        if (phaseT_ >= riffleTime()) {
            phase_ = Phase::Deal;
            clock_ = phaseT_ - riffleTime();
            launched_ = 0;
        }
        break;
    case Phase::Deal: {
        clock_ += dt;
        const float interval = static_cast<float>(timing_.interval);
        while (launched_ < fc::kCards && clock_ >= launched_ * interval) {
            const int p = launched_++;
            launch(p, clock_ - p * interval, ev);
        }
        // Flights.
        for (size_t i = 0; i < flyers_.size();) {
            Flyer& f = flyers_[i];
            f.t += dt;
            if (f.t >= f.dur) {
                const int pos = f.pos;
                const float over = f.t - f.dur;
                flyers_.erase(flyers_.begin() + static_cast<long>(i));
                land(pos, over, ev);
            } else {
                ++i;
            }
        }
        // Flips.
        const float flip = static_cast<float>(timing_.flip);
        bool allUp = launched_ == fc::kCards;
        for (int p = 0; p < fc::kCards; ++p) {
            Slot& s = slots_[p];
            if (s.state == SlotState::Flipping) {
                s.t += dt;
                if (!s.revealed && s.t >= flip * 0.5f) {
                    s.revealed = true;
                    s.flash = 1.0f;
                    ev.onReveal(p);
                }
                if (s.t >= flip) {
                    s.state = SlotState::Up;
                    s.t = 0;
                }
            }
            if (s.state != SlotState::Up) allUp = false;
        }
        if (allUp) {
            phase_ = Phase::Done;
            ev.onFinish();
        }
        break;
    }
    default:
        break;
    }
}

void Dealer::finishNow(Events& ev) {
    if (!busy()) return;
    flyers_.clear();
    for (int p = 0; p < fc::kCards; ++p) {
        Slot& s = slots_[p];
        if (s.revealed) {
            s.state = SlotState::Up;
            continue;
        }
        s.card = at_[p];
        s.state = SlotState::Up;
        s.revealed = true;
        ev.onReveal(p);
    }
    inDeck_ = 0;
    phase_ = Phase::Done;
    ev.onFinish();
}
