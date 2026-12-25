#pragma once
// PICO M1's cards, read from the owner's own dumps (specs/m1-cards.md, whose tables these follow): sound cards
// (multisounds, drum sounds and samples) and program cards (programs, combis and drum kits). Untrusted input: every
// count, number and address is checked. No threads, no files: rom.cpp reads those.
#include "upstream/include/m1_engine/m1_engine.h"

#include <cstdint>
#include <string>
#include <vector>

namespace tw_synth_pico_m1 {

inline constexpr int kCardWords = 0x80000;      // a sound card's most: the OS keeps 19 address bits
inline constexpr int kCardMs = 100;             // a program's multisound number of card sound 0
inline constexpr int kCardDrum = 45;            // a drum kit's instrument number of card drum 0
inline constexpr int kMaxCardDrums = 29, kMaxCardSamples = 100;
inline constexpr int kCardSample = kCardDrum + kMaxCardDrums;   // ours: a card sample itself, for a program card's kits

struct Card {
    std::vector<int16_t> pcm;                   // kCardWords and a few zeros the interpolator may touch
    std::vector<m1::Multisound> ms;             // `first` counts within `splits`
    std::vector<m1::Split> splits;
    std::vector<m1::DrumSound> drums;           // kMaxCardDrums, then kMaxCardSamples; those not on the card are silent
    int drumCount = 0;
    int bad = 0;                                // sounds left silent: they point outside the card or the file
};

enum class CardKind { None, Sound, Program };
CardKind card_kind(const uint8_t* d, size_t n); // by its first bytes; either byte order for a sound card
// A sound card's dump, or false and why not.
bool read_sound_card(const std::vector<uint8_t>& d, Card& out, std::string& why);
// A program card's dump as the unpacked ALL DATA the .syx banks use (global zero, kits, combis, programs), or empty.
std::vector<uint8_t> read_program_card(const std::vector<uint8_t>& d);

}  // namespace tw_synth_pico_m1
