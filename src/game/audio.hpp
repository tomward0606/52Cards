// Sound: every effect, the music loop and the rain on the window are
// synthesised at start-up, so the game ships with no audio files. If no audio device exists, all calls are
// silently ignored.
#pragma once

namespace audio {

enum Sfx {
    Deal,       // a card leaves the deck
    Land,       // a card touches the table
    Flip,       // a card turns over
    SuitHit,    // right suit
    RankHit,    // right rank
    Exact,      // exact card (pitched up the scale with the run)
    SuitDone,   // a whole suit exact
    Buy,        // upgrade bought
    Denied,     // can't afford
    Click,      // menu click
    Hover,      // focus moves
    Riffle,     // the deck is shuffled
    Gather,     // cards swept back to the deck
    Perfect,    // the perfect deck fanfare
    Toggle,     // a switch flipped
    Purr,       // the cat, stroked
    Mrrp,       // the cat, woken by a good deal
    SfxCount
};

void init();
void shutdown();
void update(float dt);  // feeds the music stream; call every frame
bool ready();

void play(Sfx s, float gain = 1.0f, float pitch = 1.0f);
void playExact(int run);  // climbs a pentatonic scale as a run of exact cards grows
void setVolumes(float music, float sfx, float rain);  // 0..1 each

// Writes every effect and the music loop as WAV files into `dir`, to check
// the mix outside the game. Works without an audio device.
bool exportAll(const char* dir);

} // namespace audio
