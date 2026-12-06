#pragma once
// A Standard MIDI File (type 0 or 1) read into one time-ordered list of channel messages, in
// seconds. For the Lab's MIDI file player. The file is untrusted: every length is checked.

#include <cstdint>
#include <string>
#include <vector>

namespace lab {

struct MidiEvent {
    double  seconds = 0;
    uint8_t status = 0, d1 = 0, d2 = 0;   // a channel message: 0x80-0xEF
};

struct MidiPart {
    int channel = 0;
    int program = -1;   // the first program change, -1 = none
    int notes = 0;
};

struct MidiFile {
    std::vector<MidiEvent> events;
    std::vector<MidiPart>  parts;   // channels that play notes, in channel order
    double length = 0;
    double loopAt = 0;   // > 0: loops exactly here (the SEQ tab's loop), not after two seconds of tails
};

// False (and `out` cleared) for anything that is not a readable SMF.
bool read_midi_file(const std::string& path, MidiFile& out);
bool parse_midi(const std::vector<uint8_t>& data, MidiFile& out);

}  // namespace lab
