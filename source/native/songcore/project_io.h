#ifndef POCKETTRACKER_SONGCORE_PROJECT_IO_H
#define POCKETTRACKER_SONGCORE_PROJECT_IO_H

// .twx / .pti: read with nlohmann/json (unknown keys ignored), written by a hand-rolled MINIFIED
// emitter — autosave rewrites the whole file every 3 s.
// ⚠️ The golden .twx files are pretty-printed by the ORIGINAL implementation; never regenerate them
// from this emitter.
// Output: keys in declaration order (model.h); a field equal to its default is omitted, except
// fixed-size arrays and fields with no default; nulls omitted; enums by NAME. Legacy values
// remain integers; optional granular settings use round-trip-safe physical-unit float numbers.

#include "../studio/fm_sysex.h"
#include "../studio/sing_text.h"
#include "../studio/synth.h"
#include "midi_map.h"
#include "model.h"
#include "../vendor/nlohmann/json.hpp"

#include <algorithm>
#include <string>
#include <vector>
#include <optional>
#include <cstdio>
#include <cstring>
#include <limits>

namespace songcore {

using nlohmann::json;

// ─── parse helpers (missing / wrong-typed key → the supplied default) ──────────────────────────

namespace detail {

inline int checked_int(const json& value, int def) {
    if (value.is_number_unsigned()) {
        const auto n = value.get<uint64_t>();
        return n <= uint64_t(std::numeric_limits<int>::max()) ? static_cast<int>(n) : def;
    }
    if (value.is_number_integer()) {
        const auto n = value.get<int64_t>();
        return n >= std::numeric_limits<int>::min() && n <= std::numeric_limits<int>::max()
                   ? static_cast<int>(n) : def;
    }
    if (value.is_number_float()) {
        const double n = value.get<double>();
        uint64_t bits;
        std::memcpy(&bits, &n, sizeof(bits));
        if ((bits & UINT64_C(0x7ff0000000000000)) == UINT64_C(0x7ff0000000000000)) return def;
        if (n >= std::numeric_limits<int>::min() && n <= std::numeric_limits<int>::max())
            return static_cast<int>(n);  // retain the legacy truncation of ordinary floats
    }
    return def;
}
// Check before conversion: floating markers may otherwise overflow int64_t inside json::get.
inline int64_t checked_int64(const json& value, int64_t def) {
    if (value.is_number_unsigned()) {
        const auto n=value.get<uint64_t>();
        return n<=uint64_t(INT64_MAX) ? static_cast<int64_t>(n) : def;
    }
    if (value.is_number_integer()) return value.get<int64_t>();
    if (value.is_number_float()) {
        const double n=value.get<double>();uint64_t bits;std::memcpy(&bits,&n,sizeof(bits));
        if ((bits&UINT64_C(0x7ff0000000000000))==UINT64_C(0x7ff0000000000000)) return def;
        // INT64_MAX rounds to 2^63 as double; the upper comparison must be exclusive.
        if (n>=-9223372036854775808.0 && n<9223372036854775808.0) return static_cast<int64_t>(n);
    }
    return def;
}
inline int get_int(const json& j, const char* k, int def) {
    auto it = j.find(k);
    return it != j.end() ? checked_int(*it, def) : def;
}

inline bool get_bool(const json& j, const char* k, bool def) {
    auto it = j.find(k);
    return (it != j.end() && it->is_boolean()) ? it->get<bool>() : def;
}
inline std::string get_str(const json& j, const char* k, const std::string& def) {
    auto it = j.find(k);
    return (it != j.end() && it->is_string()) ? it->get<std::string>() : def;
}
// Nullable string: absent or json null → nullopt.
inline std::optional<std::string> get_opt_str(const json& j, const char* k) {
    auto it = j.find(k);
    if (it != j.end() && it->is_string()) return it->get<std::string>();
    return std::nullopt;
}


struct GranularField {
    const char* name;float studio::granular::Parameters::*member;float low,high;
};
inline constexpr GranularField granularFields[]={
    {"position",&studio::granular::Parameters::position,0,1},
    {"sizeMs",&studio::granular::Parameters::sizeMs,2,1000},
    {"densityHz",&studio::granular::Parameters::densityHz,0,120},
    {"sprayMs",&studio::granular::Parameters::sprayMs,0,1000},
    {"pitchSemitones",&studio::granular::Parameters::pitchSemitones,-48,48},
    {"pitchSpraySemitones",&studio::granular::Parameters::pitchSpraySemitones,0,24},
    {"scanSpeed",&studio::granular::Parameters::scanSpeed,-4,4},
    {"panSpread",&studio::granular::Parameters::panSpread,0,1},
    {"reverseProbability",&studio::granular::Parameters::reverseProbability,0,1},
    {"windowShape",&studio::granular::Parameters::windowShape,0,1},
    {"level",&studio::granular::Parameters::level,0,2},
    {"attackMs",&studio::granular::Parameters::attackMs,0,5000},
    {"releaseMs",&studio::granular::Parameters::releaseMs,1,10000}
};
inline bool valid_granular_object(const json& j){
    if(!j.is_object())return false;
    if(j.contains("version")&&(!j["version"].is_number_integer()||j["version"]!=1))return false;
    for(const char* key:{"enabled","freeze"})if(j.contains(key)&&!j[key].is_boolean())return false;
    if(j.contains("seed")&&(!j["seed"].is_number_integer()||j["seed"]<0||j["seed"]>UINT32_MAX))return false;
    for(const auto& field:granularFields)if(j.contains(field.name)){
        if(!j[field.name].is_number())return false;
        const double value=j[field.name].get<double>();uint64_t raw;
        std::memcpy(&raw,&value,sizeof(raw));const volatile uint64_t bits=raw;
        if((bits&UINT64_C(0x7ff0000000000000))==UINT64_C(0x7ff0000000000000)||
           value<field.low||value>field.high)return false;
    }
    return true;
}
inline bool granular_has_settings(const Instrument& ins){
    if(ins.granularEnabled||ins.granularSeed!=1)return true;
    const studio::granular::Parameters defaults;
    if(ins.granularParams.freeze)return true;
    for(const auto& field:granularFields)if(ins.granularParams.*(field.member)!=defaults.*(field.member))return true;
    return false;
}
inline void parse_granular(const json& object,Instrument& ins){
    const auto it=object.find("granular");if(it==object.end()||!valid_granular_object(*it))return;
    ins.granularEnabled=get_bool(*it,"enabled",false);
    if(it->contains("seed"))ins.granularSeed=(*it)["seed"].get<uint32_t>();
    ins.granularParams.freeze=get_bool(*it,"freeze",false);
    for(const auto& field:granularFields)if(it->contains(field.name))
        ins.granularParams.*(field.member)=(*it)[field.name].get<float>();
}
inline json granular_object(const Instrument& ins){
    json j={{"version",1},{"enabled",ins.granularEnabled},{"seed",ins.granularSeed},
            {"freeze",ins.granularParams.freeze}};
    for(const auto& field:granularFields)j[field.name]=ins.granularParams.*(field.member);
    return j;
}

inline Note parse_note(const json& j) {
    Note n;
    n.pitch  = get_int(j, "pitch",  n.pitch);
    n.octave = get_int(j, "octave", n.octave);
    return n;
}

inline PhraseStep parse_phrase_step(const json& j) {
    PhraseStep s;
    auto it = j.find("note");
    if (it != j.end() && it->is_object()) s.note = parse_note(*it);
    s.instrument = get_int(j, "instrument", s.instrument);
    s.volume     = get_int(j, "volume",     s.volume);
    s.fx1Type = get_int(j, "fx1Type", s.fx1Type);  s.fx1Value = get_int(j, "fx1Value", s.fx1Value);
    s.fx2Type = get_int(j, "fx2Type", s.fx2Type);  s.fx2Value = get_int(j, "fx2Value", s.fx2Value);
    s.fx3Type = get_int(j, "fx3Type", s.fx3Type);  s.fx3Value = get_int(j, "fx3Value", s.fx3Value);
    s.fx1Off = get_bool(j, "fx1Off", s.fx1Off);
    s.fx2Off = get_bool(j, "fx2Off", s.fx2Off);
    s.fx3Off = get_bool(j, "fx3Off", s.fx3Off);
    drop_off_from_empty(s);
    return s;
}

inline Phrase parse_phrase(const json& j, int index) {
    Phrase p(get_int(j, "id", index));
    auto it = j.find("steps");
    if (it != j.end() && it->is_array()) {
        p.steps.clear();
        for (const auto& e : *it) p.steps.push_back(parse_phrase_step(e));
    }
    p.steps.resize(PHRASE_ROWS);
    return p;
}

inline std::vector<int> parse_int_array(const json& j, const char* k, const std::vector<int>& def) {
    auto it = j.find(k);
    if (it == j.end() || !it->is_array()) return def;
    std::vector<int> v;
    v.reserve(it->size());
    for (const auto& e : *it) v.push_back(checked_int(e, 0));
    return v;
}

inline Chain parse_chain(const json& j, int index) {
    Chain c(get_int(j, "id", index));
    c.phraseRefs      = parse_int_array(j, "phraseRefs",      c.phraseRefs);
    c.transposeValues = parse_int_array(j, "transposeValues", c.transposeValues);
    // ⚠️ The CHAIN editor indexes these by cursor row, and a hand-edited file can hold short ones.
    c.phraseRefs.resize(CHAIN_ROWS, -1);
    c.transposeValues.resize(CHAIN_ROWS, 0);
    return c;
}

inline TableRow parse_table_row(const json& j) {
    TableRow r;
    r.transpose = get_int(j, "transpose", r.transpose);
    r.volume    = get_int(j, "volume",    r.volume);
    r.fx1Type = get_int(j, "fx1Type", r.fx1Type);  r.fx1Value = get_int(j, "fx1Value", r.fx1Value);
    r.fx2Type = get_int(j, "fx2Type", r.fx2Type);  r.fx2Value = get_int(j, "fx2Value", r.fx2Value);
    r.fx3Type = get_int(j, "fx3Type", r.fx3Type);  r.fx3Value = get_int(j, "fx3Value", r.fx3Value);
    r.fx1Off = get_bool(j, "fx1Off", r.fx1Off);
    r.fx2Off = get_bool(j, "fx2Off", r.fx2Off);
    r.fx3Off = get_bool(j, "fx3Off", r.fx3Off);
    drop_off_from_empty(r);
    return r;
}

inline Table parse_table(const json& j, int index) {
    Table t(get_int(j, "id", index));
    t.name = get_str(j, "name", t.name);
    auto it = j.find("rows");
    if (it != j.end() && it->is_array()) {
        t.rows.clear();
        for (const auto& e : *it) t.rows.push_back(parse_table_row(e));
    }
    t.rows.resize(16);  // TABLE cursor and FX helper always address sixteen rows
    return t;
}

// One slot of an instrument's rack: [effect, on, mode, mix, knob, knob, knob, knob], or fewer; what is missing stays at
// the effect's default. The effect numbers are fxrack::Effect's, so that list only ever grows at its end. False, with
// `out` holding what could be read, when anything is not a number in its range. A track's slot (specs/track-inserts.md)
// may be COMP, and may go on to its fifth and sixth knob and the knob TK1 / TK2 move.
inline bool read_rack_slot(const json& j, fxrack::SlotSettings& out, bool track = false) {
    out = {};
    if (!j.is_array() || j.empty() || j.size() > (track ? 5 + size_t(fxrack::kKnobs) : 8)) return false;
    bool ok = true;
    const auto read = [&](size_t k, int max, int def) {
        if (k >= j.size()) return def;
        const int v = j[k].is_number_integer() ? checked_int(j[k], -1) : -1;
        if (v >= 0 && v <= max) return v;
        ok = false;
        return def;
    };
    out = fxrack::default_slot(read(0, (track ? fxrack::EFFECT_COUNT : fxrack::kInstrumentEffects) - 1, fxrack::NONE));
    out.on   = read(1, 1, 1) != 0;
    out.mode = read(2, std::max(0, fxrack::mode_count(out.effect) - 1), out.mode);
    out.mix  = read(3, 255, out.mix);
    for (int k = 0; k < fxrack::kKnobs; ++k)
        out.knob[size_t(k)] = read(4 + size_t(k), fxrack::knob_max(out.effect, k), out.knob[size_t(k)]);
    out.pick = read(4 + size_t(fxrack::kKnobs), fxrack::kKnobs, 0);
    return ok;
}
inline bool valid_rack(const json& j, bool track = false) {
    if (!j.is_array() || j.size() > size_t(track ? fxrack::kTrackSlots : fxrack::kSlots)) return false;
    fxrack::SlotSettings slot;
    return std::all_of(j.begin(), j.end(), [&](const json& s) { return read_rack_slot(s, slot, track); });
}
inline fxrack::Settings parse_rack(const json& j, bool track = false) {
    fxrack::Settings rack{};
    if (j.is_array())
        for (size_t k = 0; k < size_t(track ? fxrack::kTrackSlots : fxrack::kSlots) && k < j.size(); ++k) {
            read_rack_slot(j[k], rack[k], track);
            rack[k] = fxrack::clamped(rack[k]);
        }
    return rack;
}

inline ModSlot parse_mod_slot(const json& j) {
    ModSlot m;
    { auto it = j.find("type"); if (it != j.end() && it->is_string()) mod_type_from_name(it->get<std::string>(), m.type); }
    { auto it = j.find("dest"); if (it != j.end() && it->is_string()) mod_dest_from_name(it->get<std::string>(), m.dest); }
    m.amount      = get_int(j, "amount",      m.amount);
    m.attack      = get_int(j, "attack",      m.attack);
    m.hold        = get_int(j, "hold",        m.hold);
    m.decay       = get_int(j, "decay",       m.decay);
    m.sustain     = get_int(j, "sustain",     m.sustain);
    m.release     = get_int(j, "release",     m.release);
    m.oscShape    = get_int(j, "oscShape",    m.oscShape);
    m.lfoTrigMode = get_int(j, "lfoTrigMode", m.lfoTrigMode);
    m.lfoFreq     = get_int(j, "lfoFreq",     m.lfoFreq);
    return m;
}

inline Groove parse_groove(const json& j, int index) {
    Groove g(get_int(j, "id", index));
    g.name  = get_str(j, "name", g.name);
    g.steps = parse_int_array(j, "steps", g.steps);
    g.ticksPerStep = get_int(j, "ticksPerStep", g.ticksPerStep);
    // The GROOVE screen indexes all sixteen by cursor row; same repair as `parse_chain`.
    g.steps.resize(16, -1);
    for (int& ticks : g.steps) ticks = std::clamp(ticks, -1, 255);  // -1 ends, 0 skips
    return g;
}

inline Scale parse_scale(const json& j, int index) {
    Scale s(get_int(j, "id", index));
    s.name    = get_str(j, "name", s.name);
    s.enabled = parse_int_array(j, "enabled", s.enabled);
    s.offset  = parse_int_array(j, "offset",  s.offset);
    // A hand-edited or truncated array must not leave a 12-degree consumer reading past its end.
    s.enabled.resize(12, 1);
    s.offset.resize(12, 0);
    for (int& cents : s.offset) cents = std::clamp(cents, -SCALE_TUNE_MAX, SCALE_TUNE_MAX);
    return s;
}

// Song files are untrusted: at most CHORD_FILE_NOTES notes, each 0..CHORD_NOTE_MAX, the name cut to
// CHORD_NAME_MAX. NOTE 1 is the root, so the first note is +0. A missing list keeps the slot's.
inline Chord parse_chord(const json& j, int index) {
    Chord c(index);   // addressed by position, as CHD x is
    c.name  = studio::sing::utf8_cut(get_str(j, "name", c.name), CHORD_NAME_MAX);
    c.notes = parse_int_array(j, "notes", c.notes);
    if (c.notes.size() > static_cast<size_t>(CHORD_FILE_NOTES)) c.notes.resize(CHORD_FILE_NOTES);
    for (int& n : c.notes) n = std::clamp(n, 0, CHORD_NOTE_MAX);
    if (c.notes.empty()) c.notes.push_back(0);
    c.notes[0] = 0;
    return c;
}

inline EqBand parse_eq_band(const json& j) {
    EqBand b;
    b.type = get_int(j, "type", b.type);
    b.freq = get_int(j, "freq", b.freq);
    b.gain = get_int(j, "gain", b.gain);
    b.q    = get_int(j, "q",    b.q);
    return b;
}

inline EqPreset parse_eq_preset(const json& j, int index) {
    EqPreset e(get_int(j, "id", index));
    auto it = j.find("bands");
    if (it != j.end() && it->is_array()) {
        e.bands.clear();
        for (const auto& b : *it) e.bands.push_back(parse_eq_band(b));
    }
    return e;
}

inline Track parse_track(const json& j, int index) {
    Track t(get_int(j, "id", index));
    auto it = j.find("chainRefs");
    if (it != j.end() && it->is_array()) {
        t.chainRefs.clear();
        for (const auto& e : *it) t.chainRefs.push_back(checked_int(e, 0));
    }
    t.volume = get_int(j, "volume", t.volume);
    t.mute   = get_bool(j, "mute",  t.mute);
    t.solo   = get_bool(j, "solo",  t.solo);
    if (auto rack = j.find("rack"); rack != j.end()) t.rack = parse_rack(*rack, true);
    return t;
}

inline SFOverrides parse_sf_overrides(const json& j) {
    SFOverrides s;
    s.ampAttack  = get_int(j, "ampAttack",  s.ampAttack);
    s.ampDecay   = get_int(j, "ampDecay",   s.ampDecay);
    s.ampSustain = get_int(j, "ampSustain", s.ampSustain);
    s.ampRelease = get_int(j, "ampRelease", s.ampRelease);
    s.filterCut  = get_int(j, "filterCut",  s.filterCut);
    s.filterRes  = get_int(j, "filterRes",  s.filterRes);
    return s;
}

inline Instrument parse_instrument(const json& j, int index) {
    Instrument i(get_int(j, "id", index));
    i.name           = get_str(j, "name", i.name);
    i.sampleId       = get_int(j, "sampleId", i.sampleId);   // absent → -1 (field default), not the index
    i.volume         = get_int(j, "volume", i.volume);
    i.pan            = get_int(j, "pan", i.pan);
    { auto it = j.find("root"); if (it != j.end() && it->is_object()) i.root = parse_note(*it); }
    i.detune         = get_int(j, "detune", i.detune);
    i.drive          = get_int(j, "drive", i.drive);
    i.crush          = get_int(j, "crush", i.crush);
    i.downsample     = get_int(j, "downsample", i.downsample);
    i.filterType     = get_str(j, "filterType", i.filterType);
    i.filterCut      = get_int(j, "filterCut", i.filterCut);
    i.filterRes      = get_int(j, "filterRes", i.filterRes);
    i.sampleStart    = get_int(j, "sampleStart", i.sampleStart);
    i.sampleEnd      = get_int(j, "sampleEnd", i.sampleEnd);
    i.reverse        = get_bool(j, "reverse", i.reverse);
    i.loopMode       = get_str(j, "loopMode", i.loopMode);
    i.loopStart      = get_int(j, "loopStart", i.loopStart);
    i.loopEnd        = get_int(j, "loopEnd", i.loopEnd);
    i.sampleFilePath = get_opt_str(j, "sampleFilePath");
    parse_granular(j,i);
    if (const auto it=j.find("studioSynthParams");it!=j.end()&&it->is_array())
        for(size_t k=0;k<i.studioSynthParams.size()&&k<it->size();++k)
            if((*it)[k].is_number_integer()) {
                const auto v=checked_int((*it)[k], -2);
                if(v>=-1&&v<=255)i.studioSynthParams[k]=static_cast<int>(v);
            }
    // Big synths' settings past the 48 slots: [index, byte] pairs; an out-of-range pair is dropped, the rest kept.
    if (const auto it=j.find("studioSynthExt");it!=j.end()&&it->is_array())
        for(const auto& pr:*it)
            if(pr.is_array()&&pr.size()==2&&pr[0].is_number_integer()&&pr[1].is_number_integer()) {
                const auto k=checked_int(pr[0], -1), v=checked_int(pr[1], -1);
                if(k<0||k>=studio::kSynthExtMax||v<0||v>=studio::kExtUnset)continue;
                if(i.studioSynthExt.empty())i.studioSynthExt.assign(studio::kSynthExtMax,studio::kExtUnset);
                i.studioSynthExt[static_cast<size_t>(k)]=static_cast<uint8_t>(v);
            }
    // A voice that is not exactly 256 hex digits of 7-bit bytes is dropped, not half-read.
    if (const auto it=j.find("fmVoice");it!=j.end()&&it->is_string()) {
        studio::fm_sysex::PackedVoice v{};
        if(studio::fm_sysex::from_hex(it->get<std::string>(),v))i.fmVoice=v;
    }
    // FM SYSEX opens as the DX7, playing the same voice (specs/fm-sysex-retire.md).
    if (i.sampleFilePath) studio::fm_sysex_to_dx7(*i.sampleFilePath, i.studioSynthParams, i.fmVoice);
    if (const auto it=j.find("lyric");it!=j.end()&&it->is_string()) {
        i.lyric=it->get<std::string>();
        i.lyric=studio::sing::utf8_cut(i.lyric,120);
    }
    if (const auto it = j.find("rack"); it != j.end()) i.rack = parse_rack(*it);
    i.tableId        = get_int(j, "tableId", i.tableId);
    i.tableTicRate   = get_int(j, "tableTicRate", i.tableTicRate);
    { auto it = j.find("modSlots");
      if (it != j.end() && it->is_array()) {
          i.modSlots.clear();
          for (const auto& m : *it) i.modSlots.push_back(parse_mod_slot(m));
      } }
    i.modSlots.resize(4);  // MODS and its contextual help address four slots
    { auto it = j.find("instrumentType"); if (it != j.end() && it->is_string()) instrument_type_from_name(it->get<std::string>(), i.instrumentType); }
    i.soundfontPath  = get_opt_str(j, "soundfontPath");
    i.sfBank         = get_int(j, "sfBank", i.sfBank);
    i.sfPreset       = get_int(j, "sfPreset", i.sfPreset);
    { auto it = j.find("sfOverrides"); if (it != j.end() && it->is_object()) i.sfOverrides = parse_sf_overrides(*it); }
    i.reverbSend     = get_int(j, "reverbSend", i.reverbSend);
    i.delaySend      = get_int(j, "delaySend", i.delaySend);
    i.nna            = get_int(j, "nna", 0);
    i.dup            = get_int(j, "dup", 0);
    if (i.nna < 0 || i.nna > 3) i.nna = 0;
    if (i.dup < 0 || i.dup > 3) i.dup = 0;
    i.eqSlot         = get_int(j, "eqSlot", i.eqSlot);
    i.slicingMode    = get_int(j, "slicingMode", i.slicingMode);
    i.transposeEnabled = get_bool(j, "transposeEnabled", i.transposeEnabled);
    { auto it = j.find("sliceMarkers");
      if (it != j.end() && it->is_array())
          // Via double and clamped: a huge marker is undefined as int64 and overflows `× 255` in
          // program.h. project_damages refuses it first unless a repair was asked for.
          for (const auto& e : *it)
              i.sliceMarkers.push_back(e.is_number()
                  ? static_cast<int64_t>(std::clamp(e.get<double>(), 0.0, 2147483647.0)) : 0); }
    { auto it = j.find("sliceSettings");   // pairs: pitch, pan. Range-checked; past 256 slices unreachable.
      if (it != j.end() && it->is_array())
          for (size_t k = 0; k + 1 < it->size() && i.sliceSettings.size() < 256; k += 2) {
              const auto& p = (*it)[k];
              const auto& q = (*it)[k + 1];
              Instrument::SliceSetting ss;
              ss.pitch = p.is_number() ? static_cast<int>(std::clamp(p.get<double>(), -24.0, 24.0)) : 0;
              ss.pan   = q.is_number() ? static_cast<int>(std::clamp(q.get<double>(), -1.0, 255.0)) : -1;
              i.sliceSettings.push_back(ss);
          } }
    i.midiChannel = get_int(j, "midiChannel", i.midiChannel);
    i.midiBank    = get_int(j, "midiBank", i.midiBank);
    i.midiProgram = get_int(j, "midiProgram", i.midiProgram);
    i.midiLen     = get_int(j, "midiLen", i.midiLen);
    i.midiChordChannels = std::clamp(get_int(j, "midiChordChannels", 1), 1, 4);
    i.midiBendRange = std::clamp(get_int(j, "midiBendRange", i.midiBendRange),
                                 MIDI_BEND_RANGE_MIN, MIDI_BEND_RANGE_MAX);
    { auto it = j.find("midiCC");
      if (it != j.end() && it->is_array()) {
          // Re-sized, never appended: the slot count is a UI constant, and a newer build's file must
          // not hand this one more slots than the screen can draw.
          for (size_t s = 0; s < i.midiCC.size() && s < it->size(); ++s) {
              const json& e = (*it)[s];
              if (!e.is_object()) continue;
              i.midiCC[s].cc    = get_int(e, "cc", i.midiCC[s].cc);
              i.midiCC[s].value = get_int(e, "value", i.midiCC[s].value);
          }
      } }
    return i;
}

// ⚠️ A destination this build does not know is KEPT (greyed), so a downgrade deletes no mapping.
// Each range end is clamped separately, so an inverted range survives.
inline MidiMapping parse_midi_mapping(const json& j) {
    MidiMapping m;
    m.controller = (uint8_t)std::clamp(get_int(j, "controller", m.controller), 0, 127);
    m.dest       = (uint8_t)std::clamp(get_int(j, "dest", m.dest), 0, 255);
    m.scopeIndex = (uint8_t)std::clamp(get_int(j, "scopeIndex", m.scopeIndex), 0, 255);
    m.rangeMin   = get_int(j, "rangeMin", m.rangeMin);
    m.rangeMax   = get_int(j, "rangeMax", m.rangeMax);
    if (const MapDest* d = map_dest(m.dest)) {
        m.rangeMin = std::clamp(m.rangeMin, d->min, d->max);
        m.rangeMax = std::clamp(m.rangeMax, d->min, d->max);
    }
    // ⚠️ The scope index is not clamped: the pools are unpadded yet, and an index past the end is the
    // "destination gone" case `map_dest_present` already greys.
    return m;
}

template <class T, class F>
inline std::vector<T> parse_pool(const json& j, const char* k, F&& parse_elem) {
    std::vector<T> v;
    auto it = j.find(k);
    if (it != j.end() && it->is_array()) {
        int idx = 0;
        for (const auto& e : *it) v.push_back(parse_elem(e, idx++));
    }
    return v;  // absent/empty → normalize pads to canonical size
}

}  // namespace detail

// ─── File versions (specs/twx-format-switch.md) ─────────────────────────────────────────────────
// `version` is the format that wrote a file; a higher one than we know is refused, never damaged.
// Raise it when losing new data would change how a file sounds, plays or is arranged.
struct FileFormat { int version; };
inline constexpr FileFormat SONG_FORMAT{1};        // .twx
inline constexpr FileFormat INSTRUMENT_FORMAT{2};
inline constexpr FileFormat SCALE_FORMAT{1};
inline constexpr FileFormat GROOVE_FORMAT{1};
inline constexpr FileFormat STUDIO_PRESET_FORMAT{1};
inline constexpr FileFormat GRAIN_PRESET_FORMAT{1};
inline constexpr FileFormat CHORD_FORMAT{1};
inline constexpr double FORMAT_NUMBER_MAX = 1000000;

// The TrackWerk version saved into every versioned file as "app". The shell sets it once at boot;
// empty in the tools, and then nothing is written.
inline std::string& app_version() { static std::string v; return v; }

enum class FormatCheck { OK, DAMAGED, TOO_NEW };

inline bool valid_format_number(const json& v) {
    return v.is_number_integer() && v.get<double>() >= 0 && v.get<double>() <= FORMAT_NUMBER_MAX;
}

// A missing `version` is accepted.
inline FormatCheck check_format(const json& j, const FileFormat& supported) {
    if (!j.is_object()) return FormatCheck::DAMAGED;
    const auto v = j.find("version");
    if (v == j.end()) return FormatCheck::OK;
    if (!valid_format_number(*v)) return FormatCheck::DAMAGED;
    return v->get<int>() > supported.version ? FormatCheck::TOO_NEW : FormatCheck::OK;
}

// The refusal the screen shows for a TOO_NEW file. "app" is untrusted: shown only as a short version.
inline std::string too_new_message(const json& j) {
    const auto a = j.find("app");
    std::string app = a != j.end() && a->is_string() ? a->get<std::string>() : std::string();
    const bool shown = !app.empty() && app.size() <= 24 && std::all_of(app.begin(), app.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' ||
               c == '-' || c == '+';
    });
    if (!shown) return "MADE WITH A NEWER TRACKWERK";
    for (char& c : app) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return "MADE WITH TRACKWERK " + app + " - UPDATE TO OPEN";
}

// From a file's text: the refusal when it is too new for `supported`, else empty.
inline std::string newer_file_message(const std::string& text, const FileFormat& supported) {
    const json j = json::parse(text, nullptr, /*allow_exceptions=*/false);
    return check_format(j, supported) == FormatCheck::TOO_NEW ? too_new_message(j) : std::string();
}

// The number and the app, for files written through nlohmann::json.
inline void stamp_format(json& j, const FileFormat& f) {
    j["version"]   = f.version;
    if (!app_version().empty()) j["app"] = app_version();
}

// Values the engine indexes or divides by, checked on the raw JSON before parse_project. Every bad
// value is one entry, worded for the log; empty = fine. A damaged song is refused unless the user asks
// for a repair, and then parse_project / normalize_project fix each one (tempo and groove steps to the
// nearest limit, short phrases padded, instrument ids from their position).
// Doubles, so a huge number can't wrap into range on its way to int.
inline std::vector<std::string> project_damages(const json& j) {
    std::vector<std::string> out;
    const auto bad = [](const json& o, const char* k, double lo, double hi) {
        auto it = o.find(k);
        return it != o.end() && it->is_number() && !(it->get<double>() >= lo && it->get<double>() <= hi);
    };
    const auto label = [](const json& e, size_t pos) {
        auto id = e.find("id");
        return std::to_string(id != e.end() && id->is_number_integer() ? id->get<long long>()
                                                                       : static_cast<long long>(pos));
    };
    const auto pool = [&j](const char* key) -> const json* {
        auto it = j.find(key);
        return it != j.end() && it->is_array() ? &*it : nullptr;
    };
    if (check_format(j, SONG_FORMAT) == FormatCheck::DAMAGED)
        out.push_back("version is not a whole number from 0 to 1000000");
    if (bad(j, "tempo", 20, 999)) out.push_back("tempo " + j["tempo"].dump() + " outside 20..999");
    if (const json* a = pool("instruments"))
        for (size_t i = 0; i < a->size(); ++i) {
            const json& e = (*a)[i];
            if (!e.is_object()) continue;
            if (bad(e, "id", 0, POOL_INSTRUMENTS - 1))
                out.push_back("instrument at position " + std::to_string(i) + " had id " + e["id"].dump());
            auto sm = e.find("sliceMarkers");
            if (sm == e.end() || !sm->is_array()) continue;
            for (size_t k = 0; k < sm->size(); ++k) {
                const json& v = (*sm)[k];
                if (v.is_number() && !(v.get<double>() >= 0 && v.get<double>() <= 2147483647.0))
                    out.push_back("instrument " + label(e, i) + " slice marker " + std::to_string(k) + " was " + v.dump());
            }
        }
    if (const json* a = pool("phrases"))
        for (size_t i = 0; i < a->size(); ++i) {
            const json& e = (*a)[i];
            if (!e.is_object()) continue;
            auto st = e.find("steps");
            if (st != e.end() && st->is_array() && st->size() < 16)
                out.push_back("phrase " + label(e, i) + " had " + std::to_string(st->size()) + " steps");
        }
    if (const json* a = pool("grooves"))
        for (size_t i = 0; i < a->size(); ++i) {
            const json& e = (*a)[i];
            if (!e.is_object()) continue;
            auto st = e.find("steps");
            if (st == e.end() || !st->is_array()) continue;
            for (size_t k = 0; k < st->size(); ++k) {
                const json& v = (*st)[k];
                if (v.is_number() && !(v.get<double>() >= -1 && v.get<double>() <= 255))
                    out.push_back("groove " + label(e, i) + " step " + std::to_string(k) + " was " + v.dump());
            }
        }
    return out;
}

// Parse a decoded .twx object into a Project (field defaults for anything missing). Pools are taken
// verbatim; normalize_project() repairs their sizes.
inline Project parse_project(const json& j) {
    using namespace detail;
    Project p;  // scalar members hold their field defaults; pools start EMPTY
    p.name           = get_str(j, "name", p.name);
    p.tempo           = bounded_tempo(get_int(j, "tempo", p.tempo));
    p.swing           = std::clamp(get_int(j, "swing", p.swing), 50, 75);
    p.transpose       = get_int(j, "transpose", p.transpose);
    p.masterVolume    = get_int(j, "masterVolume", p.masterVolume);
    p.ottDepth        = get_int(j, "ottDepth", p.ottDepth);
    if (j.contains("kidBunkaStudio") && j["kidBunkaStudio"].is_object()) {
        const auto& ext = j["kidBunkaStudio"];
        if (get_int(ext,"version",0)==1 && ext.contains("master") && ext["master"].is_array()) {
            const auto& values=ext["master"];
            for(size_t i=0;i<p.studioMaster.size()&&i<values.size();++i)
                if(values[i].is_number_integer()) p.studioMaster[i]=std::clamp(checked_int(values[i], p.studioMaster[i]),0,255);
        }
    }
    p.m8SourceHex = get_str(j,"m8SourceHex","");
    p.m8ImportReport = get_str(j,"m8ImportReport","");
    p.masterBusFx     = get_int(j, "masterBusFx", p.masterBusFx);
    p.dustDepth       = get_int(j, "dustDepth", p.dustDepth);
    p.limiterPreGain  = get_int(j, "limiterPreGain", p.limiterPreGain);
    p.limiterMode     = get_int(j, "limiter", p.limiterMode) == 1 ? 1 : 0;
    if (const int m = get_int(j, "interp", p.interpMode); m >= 0 && m < 5) p.interpMode = m;
    p.eqPresets       = parse_pool<EqPreset>(j, "eqPresets", parse_eq_preset);
    p.reverbFeedback  = get_int(j, "reverbFeedback", p.reverbFeedback);
    p.reverbDamp      = get_int(j, "reverbDamp", p.reverbDamp);
    p.reverbWet       = get_int(j, "reverbWet", p.reverbWet);
    p.reverbInputEq   = get_int(j, "reverbInputEq", p.reverbInputEq);
    p.reverbPreDelay  = get_int(j, "reverbPreDelay", p.reverbPreDelay);
    p.reverbWidth     = get_int(j, "reverbWidth", p.reverbWidth);
    p.reverbMod       = get_int(j, "reverbMod", p.reverbMod);
    p.reverbSize      = get_int(j, "reverbSize", p.reverbSize);
    p.reverbAlgo      = get_int(j, "reverbAlgo", p.reverbAlgo);
    p.reverbPreset    = get_str(j, "reverbPreset", p.reverbPreset);
    p.delayPreset     = get_str(j, "delayPreset", p.delayPreset);
    p.delayTime       = get_int(j, "delayTime", p.delayTime);
    p.delaySync       = get_bool(j, "delaySync", p.delaySync);
    p.delayFeedback   = get_int(j, "delayFeedback", p.delayFeedback);
    p.delayWet        = get_int(j, "delayWet", p.delayWet);
    p.delayReverbSend = get_int(j, "delayReverbSend", p.delayReverbSend);
    p.delayInputEq    = get_int(j, "delayInputEq", p.delayInputEq);
    p.delayPong       = get_bool(j, "delayPong", p.delayPong);
    p.delayTone       = get_int(j, "delayTone", p.delayTone);
    p.delayWobble     = get_int(j, "delayWobble", p.delayWobble);
    p.reverbMute      = get_bool(j, "reverbMute", p.reverbMute);
    p.reverbSolo      = get_bool(j, "reverbSolo", p.reverbSolo);
    p.delayMute       = get_bool(j, "delayMute", p.delayMute);
    p.delaySolo       = get_bool(j, "delaySolo", p.delaySolo);
    p.masterEqSlot    = get_int(j, "masterEqSlot", p.masterEqSlot);
    // PERFORM: each slot read on its own; a malformed one keeps its default, the rest still load.
    if (const auto it = j.find("perform"); it != j.end() && it->is_array()) {
        for (size_t s = 0; s < p.perform.size() && s < it->size(); ++s) {
            const json& o = (*it)[s];
            if (!o.is_object() || !o.contains("type") || !o["type"].is_string()) continue;
            const std::string type = o["type"].get<std::string>();
            PerformSlot slot;
            if (type == "mute") slot.type = PerformSlot::Type::MUTE;
            else if (type == "filter") slot.type = PerformSlot::Type::FILTER;
            else if (type == "macro") slot.type = PerformSlot::Type::MACRO;
            else if (type == "empty") slot.type = PerformSlot::Type::EMPTY;
            else continue;
            slot.tracks = std::clamp(get_int(o, "tracks", 0), 0, 0xFF);
            slot.instrument = get_int(o, "instrument", -1);
            if (slot.instrument < -1 || slot.instrument >= POOL_INSTRUMENTS) slot.instrument = -1;
            slot.macro = std::clamp(get_int(o, "macro", 0), 0, 2);
            p.perform[s] = slot;
        }
    }
    p.phrases     = parse_pool<Phrase>(j, "phrases", parse_phrase);
    p.chains      = parse_pool<Chain>(j, "chains", parse_chain);
    p.tracks      = parse_pool<Track>(j, "tracks", parse_track);
    p.instruments = parse_pool<Instrument>(j, "instruments", parse_instrument);
    p.tables      = parse_pool<Table>(j, "tables", parse_table);
    p.grooves     = parse_pool<Groove>(j, "grooves", parse_groove);
    p.scales      = parse_pool<Scale>(j, "scales", parse_scale);
    p.chords      = parse_pool<Chord>(j, "chords", parse_chord);
    p.scaleKey    = get_int(j, "scaleKey", p.scaleKey);
    p.midiSyncOut           = get_int(j, "midiSyncOut", p.midiSyncOut);
    p.midiSendProgramChange = get_bool(j, "midiSendProgramChange", p.midiSendProgramChange);
    // ⚠️ Truncated at the cap: every incoming CC sweeps this list, so its length is paid on the audio
    // path. The ADD row refuses past the same number.
    { auto it = j.find("midiMappings");
      if (it != j.end() && it->is_array())
          for (const auto& e : *it) {
              if ((int)p.midiMappings.size() >= MIDI_MAP_MAX) break;
              if (e.is_object()) p.midiMappings.push_back(parse_midi_mapping(e));
          } }
    return p;
}

inline InstrumentPreset parse_instrument_preset(const json& j) {
    InstrumentPreset ip;
    ip.version = detail::get_int(j, "version", ip.version);
    auto it = j.find("instrument");
    if (it != j.end() && it->is_object()) ip.instrument = detail::parse_instrument(*it, ip.instrument.id);
    auto tr = j.find("tableRows");
    if (tr != j.end() && tr->is_array()) {
        std::vector<TableRow> rows;
        for (const auto& e : *tr) rows.push_back(detail::parse_table_row(e));
        ip.tableRows = std::move(rows);
    }
    return ip;
}

// Repair, don't reject: truncate over-long pools, pad short ones. True if anything changed.
inline bool normalize_project(Project& p) {
    // A pooled instrument is addressed by its position everywhere in the UI and
    // scheduler. A file's stray id must not route it to another instrument (or
    // outside the routing arrays). sampleId is a separate source reference.
    bool repairedIds = false;
    for (size_t i = 0; i < p.instruments.size() && i < POOL_INSTRUMENTS; ++i) {
        if (p.instruments[i].id != static_cast<int>(i)) {
            p.instruments[i].id = static_cast<int>(i);
            repairedIds = true;
        }
    }
    if ((int)p.phrases.size() == POOL_PHRASES && (int)p.chains.size() == POOL_CHAINS &&
        (int)p.tracks.size() == POOL_TRACKS && (int)p.instruments.size() == POOL_INSTRUMENTS &&
        (int)p.tables.size() == POOL_TABLES && (int)p.grooves.size() == POOL_GROOVES &&
        (int)p.eqPresets.size() == POOL_EQPRESETS && (int)p.scales.size() == POOL_SCALES &&
        (int)p.chords.size() == POOL_CHORDS) {
        return repairedIds;
    }
    Project d = make_default_project();
    auto fix = [](auto& pool, auto& def, int n) {
        std::decay_t<decltype(pool)> out;
        out.reserve(n);
        for (int i = 0; i < n; ++i) out.push_back(i < (int)pool.size() ? pool[i] : def[i]);
        pool = std::move(out);
    };
    fix(p.phrases,     d.phrases,     POOL_PHRASES);
    fix(p.chains,      d.chains,      POOL_CHAINS);
    fix(p.tracks,      d.tracks,      POOL_TRACKS);
    fix(p.instruments, d.instruments, POOL_INSTRUMENTS);
    fix(p.tables,      d.tables,      POOL_TABLES);
    fix(p.grooves,     d.grooves,     POOL_GROOVES);
    fix(p.eqPresets,   d.eqPresets,   POOL_EQPRESETS);
    fix(p.scales,      d.scales,      POOL_SCALES);
    fix(p.chords,      d.chords,      POOL_CHORDS);
    return true;
}

// ─── writer ─────────────────────────────────────────────────────────────────────────────────────

// Same schema either way. No default: MINIFIED for .twx/.pti, PRETTY for hand-editable .ptt themes.
enum class JsonLayout { Minified, Pretty };

// ⚠️ The JSON reader refuses the WHOLE file over one ill-formed byte, so a name with half a letter
// (a cut file name, a Latin-1 card) must never reach a file. 0 = not a well-formed sequence.
inline size_t utf8_sequence_length(const char* s, size_t n) {
    const auto b = [&](size_t k) { return (unsigned char)s[k]; };
    const auto cont = [&](size_t k) { return k < n && (b(k) & 0xC0) == 0x80; };
    const unsigned char b0 = b(0);
    if (b0 >= 0xC2 && b0 <= 0xDF) return cont(1) ? 2 : 0;
    if (b0 >= 0xE0 && b0 <= 0xEF) {
        if (!cont(1) || !cont(2)) return 0;
        if (b0 == 0xE0 && b(1) < 0xA0) return 0;   // overlong
        if (b0 == 0xED && b(1) > 0x9F) return 0;   // a surrogate
        return 3;
    }
    if (b0 >= 0xF0 && b0 <= 0xF4) {
        if (!cont(1) || !cont(2) || !cont(3)) return 0;
        if (b0 == 0xF0 && b(1) < 0x90) return 0;   // overlong
        if (b0 == 0xF4 && b(1) > 0x8F) return 0;   // past U+10FFFF
        return 4;
    }
    return 0;
}

// Each byte that is not part of a whole letter becomes U+FFFD; well-formed text comes back unchanged.
inline std::string repair_utf8(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size();) {
        const auto c = (unsigned char)in[i];
        const size_t len = c < 0x80 ? 1 : utf8_sequence_length(in.data() + i, in.size() - i);
        if (len) { out.append(in, i, len); i += len; }
        else     { out += "\xEF\xBF\xBD"; ++i; }
    }
    return out;
}

class JsonWriter {
public:
    std::string out;

    explicit JsonWriter(JsonLayout layout) : pretty_(layout == JsonLayout::Pretty) {}

    void begin_object() { out += '{'; stack_.push_back(true); ++depth_; }
    void end_object()   { close('}'); }
    void begin_array()  { out += '['; stack_.push_back(true); ++depth_; }
    void end_array()    { close(']'); }

    // In an object: emit the separator + `"key":` prefix (`"key": ` when pretty). Follow with a
    // value_* call or a nested begin_object/begin_array.
    void key(const char* k) {
        separator();
        out += '"'; escape_into(k); out += pretty_ ? "\": " : "\":";
    }
    // In an array: emit the separator before an element value.
    void element() { separator(); }

    void value_int(long long v)          { out += std::to_string(v); }
    void value_bool(bool b)              { out += b ? "true" : "false"; }
    void value_string(const std::string& s) { out += '"'; escape_into(s.c_str(), s.size()); out += '"'; }

    void field_int(const char* k, long long v)          { key(k); value_int(v); }
    void field_bool(const char* k, bool v)              { key(k); value_bool(v); }
    void field_string(const char* k, const std::string& v) { key(k); value_string(v); }

private:
    std::vector<bool> stack_;  // per open container: still empty? (true = no members yet)
    int depth_ = 0;
    bool pretty_;

    // The comma before every member except a container's first, and — pretty only — the newline and
    // indent. With key()'s colon, the only places layout is emitted.
    void separator() {
        if (!stack_.back()) out += ',';
        stack_.back() = false;
        newline_indent();
    }
    // An empty container stays `{}` / `[]` on one line, with or without pretty-printing.
    void close(char brace) {
        const bool had = !stack_.back();
        stack_.pop_back();
        --depth_;
        if (had) newline_indent();
        out += brace;
    }
    void newline_indent() {
        if (!pretty_) return;
        out += '\n';
        out.append((size_t)depth_ * 4, ' ');
    }

    void escape_into(const char* s) { escape_into(s, std::char_traits<char>::length(s)); }
    void escape_into(const char* s, size_t n) {
        for (size_t i = 0; i < n; ++i) {
            unsigned char c = (unsigned char)s[i];
            switch (c) {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b";  break;
                case '\t': out += "\\t";  break;
                case '\n': out += "\\n";  break;
                case '\f': out += "\\f";  break;
                case '\r': out += "\\r";  break;
                default:
                    if (c < 0x20) { char buf[8]; std::snprintf(buf, sizeof buf, "\\u%04x", c); out += buf; }
                    else if (c < 0x80) out += (char)c;
                    else if (const size_t len = utf8_sequence_length(s + i, n - i)) {
                        out.append(s + i, len);
                        i += len - 1;
                    } else {
                        out += "\xEF\xBF\xBD";   // U+FFFD for a byte that is not whole UTF-8
                    }
            }
        }
    }
};

// stamp_format, for files written through JsonWriter.
inline void emit_format(JsonWriter& w, const FileFormat& f) {
    w.field_int("version", f.version);
    if (!app_version().empty()) w.field_string("app", app_version());
}

namespace detail {

inline void emit_note(JsonWriter& w, const Note& n) {
    w.begin_object();
    w.field_int("pitch",  n.pitch);
    w.field_int("octave", n.octave);
    w.end_object();
}

inline void emit_phrase_step(JsonWriter& w, const PhraseStep& s) {
    w.begin_object();
    if (s.note != Note::EMPTY())  { w.key("note"); emit_note(w, s.note); }
    if (s.instrument != 0x00)     w.field_int("instrument", s.instrument);
    if (s.volume     != 0x7F)     w.field_int("volume",     s.volume);
    if (s.fx1Type  != 0x00)       w.field_int("fx1Type",  s.fx1Type);
    if (s.fx1Value != 0x00)       w.field_int("fx1Value", s.fx1Value);
    if (s.fx2Type  != 0x00)       w.field_int("fx2Type",  s.fx2Type);
    if (s.fx2Value != 0x00)       w.field_int("fx2Value", s.fx2Value);
    if (s.fx3Type  != 0x00)       w.field_int("fx3Type",  s.fx3Type);
    if (s.fx3Value != 0x00)       w.field_int("fx3Value", s.fx3Value);
    if (s.fx1Off && s.fx1Type != 0x00) w.field_bool("fx1Off", true);
    if (s.fx2Off && s.fx2Type != 0x00) w.field_bool("fx2Off", true);
    if (s.fx3Off && s.fx3Type != 0x00) w.field_bool("fx3Off", true);
    w.end_object();
}

inline void emit_int_array(JsonWriter& w, const char* key, const std::vector<int>& a) {
    w.key(key);
    w.begin_array();
    for (int v : a) { w.element(); w.value_int(v); }
    w.end_array();
}

inline void emit_phrase(JsonWriter& w, const Phrase& p) {
    w.begin_object();
    w.field_int("id", p.id);
    w.key("steps");
    w.begin_array();
    for (const auto& s : p.steps) { w.element(); emit_phrase_step(w, s); }
    w.end_array();
    w.end_object();
}

inline void emit_chain(JsonWriter& w, const Chain& c) {
    w.begin_object();
    w.field_int("id", c.id);
    emit_int_array(w, "phraseRefs",      c.phraseRefs);
    emit_int_array(w, "transposeValues", c.transposeValues);
    w.end_object();
}

inline void emit_table_row(JsonWriter& w, const TableRow& r) {
    w.begin_object();
    if (r.transpose != 0x00) w.field_int("transpose", r.transpose);
    if (r.volume    != -1)   w.field_int("volume",    r.volume);
    if (r.fx1Type  != 0x00)  w.field_int("fx1Type",  r.fx1Type);
    if (r.fx1Value != 0x00)  w.field_int("fx1Value", r.fx1Value);
    if (r.fx2Type  != 0x00)  w.field_int("fx2Type",  r.fx2Type);
    if (r.fx2Value != 0x00)  w.field_int("fx2Value", r.fx2Value);
    if (r.fx3Type  != 0x00)  w.field_int("fx3Type",  r.fx3Type);
    if (r.fx3Value != 0x00)  w.field_int("fx3Value", r.fx3Value);
    if (r.fx1Off && r.fx1Type != 0x00) w.field_bool("fx1Off", true);
    if (r.fx2Off && r.fx2Type != 0x00) w.field_bool("fx2Off", true);
    if (r.fx3Off && r.fx3Type != 0x00) w.field_bool("fx3Off", true);
    w.end_object();
}

inline void emit_table(JsonWriter& w, const Table& t) {
    w.begin_object();
    w.field_int("id", t.id);
    if (t.name != default_table_name(t.id)) w.field_string("name", t.name);
    w.key("rows");
    w.begin_array();
    for (const auto& r : t.rows) { w.element(); emit_table_row(w, r); }
    w.end_array();
    w.end_object();
}

inline void emit_mod_slot(JsonWriter& w, const ModSlot& m) {
    w.begin_object();
    if (m.type != ModType::NONE) w.field_string("type", mod_type_name(m.type));
    if (m.dest != ModDest::NONE) w.field_string("dest", mod_dest_name(m.dest));
    if (m.amount      != 0xFF) w.field_int("amount",      m.amount);
    if (m.attack      != 0x00) w.field_int("attack",      m.attack);
    if (m.hold        != 0x00) w.field_int("hold",        m.hold);
    if (m.decay       != 0x00) w.field_int("decay",       m.decay);
    if (m.sustain     != 0x80) w.field_int("sustain",     m.sustain);
    if (m.release     != 0x00) w.field_int("release",     m.release);
    if (m.oscShape    != 0x00) w.field_int("oscShape",    m.oscShape);
    if (m.lfoTrigMode != 0x00) w.field_int("lfoTrigMode", m.lfoTrigMode);
    if (m.lfoFreq     != 0x40) w.field_int("lfoFreq",     m.lfoFreq);
    w.end_object();
}

inline void emit_groove(JsonWriter& w, const Groove& g) {
    w.begin_object();
    w.field_int("id", g.id);
    if (!g.name.empty()) w.field_string("name", g.name);
    // ⚠️ `steps` is never default-guarded: every project on disk writes all sixteen, so old blank
    // grooves load back blank whatever a fresh Groove is born with.
    emit_int_array(w, "steps", g.steps);
    if (g.ticksPerStep != 12) w.field_int("ticksPerStep", g.ticksPerStep);
    w.end_object();
}

inline void emit_scale(JsonWriter& w, const Scale& s) {
    w.begin_object();
    w.field_int("id", s.id);
    if (!s.name.empty()) w.field_string("name", s.name);
    if (s.enabled != std::vector<int>(12, 1)) emit_int_array(w, "enabled", s.enabled);
    if (s.offset  != std::vector<int>(12, 0)) emit_int_array(w, "offset",  s.offset);
    w.end_object();
}

inline void emit_chord(JsonWriter& w, const Chord& c) {
    w.begin_object();
    w.field_int("id", c.id);
    w.field_string("name", c.name);
    emit_int_array(w, "notes", c.notes);
    w.end_object();
}

// Has any chord left its built-in shape? Only then does the song save `chords`.
inline bool chords_authored(const Project& p) {
    if ((int)p.chords.size() != POOL_CHORDS) return !p.chords.empty();
    for (int i = 0; i < POOL_CHORDS; ++i) {
        const Chord d(i);
        const Chord& c = p.chords[static_cast<size_t>(i)];
        if (c.name != d.name || c.notes != d.notes) return true;
    }
    return false;
}

inline void emit_eq_band(JsonWriter& w, const EqBand& b) {
    w.begin_object();
    if (b.type != 0)    w.field_int("type", b.type);
    if (b.freq != 0x80) w.field_int("freq", b.freq);
    if (b.gain != 120)  w.field_int("gain", b.gain);
    if (b.q    != 0x80) w.field_int("q",    b.q);
    w.end_object();
}

inline void emit_eq_preset(JsonWriter& w, const EqPreset& e) {
    w.begin_object();
    w.field_int("id", e.id);
    w.key("bands");
    w.begin_array();
    for (const auto& b : e.bands) { w.element(); emit_eq_band(w, b); }
    w.end_array();
    w.end_object();
}

// Up to the last slot that holds an effect; none, no field.
inline void emit_rack(JsonWriter& w, const fxrack::Settings& rack, bool track) {
    size_t n = size_t(track ? fxrack::kTrackSlots : fxrack::kSlots);
    while (n > 0 && rack[n - 1].effect == fxrack::NONE) --n;
    if (n == 0) return;
    w.key("rack");
    w.begin_array();
    for (size_t k = 0; k < n; ++k) {
        const fxrack::SlotSettings s = fxrack::clamped(rack[k]);
        const int all[] = {s.effect, s.on ? 1 : 0, s.mode, s.mix, s.knob[0], s.knob[1], s.knob[2], s.knob[3], s.knob[4], s.knob[5], s.pick};
        const int count = !track ? 8 : s.pick ? 11 : s.effect == fxrack::COMP ? 10 : 8;
        w.element();
        w.begin_array();
        for (int v = 0; v < count; ++v) { w.element(); w.value_int(all[v]); }
        w.end_array();
    }
    w.end_array();
}

inline void emit_track(JsonWriter& w, const Track& t) {
    w.begin_object();
    w.field_int("id", t.id);
    if (!t.chainRefs.empty()) {
        w.key("chainRefs");
        w.begin_array();
        for (int v : t.chainRefs) { w.element(); w.value_int(v); }
        w.end_array();
    }
    if (t.volume != 0xFF) w.field_int("volume", t.volume);
    if (t.mute)           w.field_bool("mute", t.mute);
    if (t.solo)           w.field_bool("solo", t.solo);
    emit_rack(w, t.rack, true);
    w.end_object();
}

inline void emit_sf_overrides(JsonWriter& w, const SFOverrides& s) {
    w.begin_object();
    if (s.ampAttack  != -1) w.field_int("ampAttack",  s.ampAttack);
    if (s.ampDecay   != -1) w.field_int("ampDecay",   s.ampDecay);
    if (s.ampSustain != -1) w.field_int("ampSustain", s.ampSustain);
    if (s.ampRelease != -1) w.field_int("ampRelease", s.ampRelease);
    if (s.filterCut  != -1) w.field_int("filterCut",  s.filterCut);
    if (s.filterRes  != -1) w.field_int("filterRes",  s.filterRes);
    w.end_object();
}

inline void emit_instrument(JsonWriter& w, const Instrument& i) {
    w.begin_object();
    w.field_int("id", i.id);
    if (i.name != default_instrument_name(i.id)) w.field_string("name", i.name);
    if (i.sampleId != -1)   w.field_int("sampleId", i.sampleId);
    if (i.volume != 0xFF)   w.field_int("volume", i.volume);
    if (i.pan != 0x80)      w.field_int("pan", i.pan);
    if (i.root != Note::C4()) { w.key("root"); emit_note(w, i.root); }
    if (i.detune != 0x80)   w.field_int("detune", i.detune);
    if (i.drive != 0x00)    w.field_int("drive", i.drive);
    if (i.crush != 0x0)     w.field_int("crush", i.crush);
    if (i.downsample != 0x0) w.field_int("downsample", i.downsample);
    if (i.filterType != "off") w.field_string("filterType", i.filterType);
    if (i.filterCut != 0x00) w.field_int("filterCut", i.filterCut);
    if (i.filterRes != 0x00) w.field_int("filterRes", i.filterRes);
    if (i.sampleStart != 0x00) w.field_int("sampleStart", i.sampleStart);
    if (i.sampleEnd != 0xFF) w.field_int("sampleEnd", i.sampleEnd);
    if (i.reverse)          w.field_bool("reverse", i.reverse);
    if (i.loopMode != "off") w.field_string("loopMode", i.loopMode);
    if (i.loopStart != 0x00) w.field_int("loopStart", i.loopStart);
    if (i.loopEnd != 0xFF)  w.field_int("loopEnd", i.loopEnd);
    if (i.sampleFilePath)   w.field_string("sampleFilePath", *i.sampleFilePath);
    if (std::any_of(i.studioSynthParams.begin(),i.studioSynthParams.end(),[](int v){return v!=-1;})) {
        // 16 slots as always, more only when a hidden knob past them is set: files stay as they were.
        size_t n=i.studioSynthParams.size();
        while(n>studio::kSynthParamsWrittenAlways&&i.studioSynthParams[n-1]==-1)--n;
        w.key("studioSynthParams");w.begin_array();
        for(size_t k=0;k<n;++k){w.element();w.value_int(std::clamp(i.studioSynthParams[k],-1,255));}
        w.end_array();
    }
    if (i.studioSynthExt.size()==static_cast<size_t>(studio::kSynthExtMax)&&
        std::any_of(i.studioSynthExt.begin(),i.studioSynthExt.end(),[](uint8_t b){return b!=studio::kExtUnset;})) {
        w.key("studioSynthExt");w.begin_array();
        for(size_t k=0;k<i.studioSynthExt.size();++k)
            if(i.studioSynthExt[k]!=studio::kExtUnset){w.element();w.begin_array();w.element();w.value_int(static_cast<int>(k));w.element();w.value_int(i.studioSynthExt[k]);w.end_array();}
        w.end_array();
    }
    if (i.fmVoice) w.field_string("fmVoice", studio::fm_sysex::to_hex(*i.fmVoice));
    if (!i.lyric.empty()) w.field_string("lyric", i.lyric);
    if(granular_has_settings(i)){w.key("granular");w.out+=granular_object(i).dump();}
    emit_rack(w, i.rack, false);
    if (i.tableId != -1)    w.field_int("tableId", i.tableId);
    if (i.tableTicRate != 0x06) w.field_int("tableTicRate", i.tableTicRate);
    w.key("modSlots");
    w.begin_array();
    for (const auto& m : i.modSlots) { w.element(); emit_mod_slot(w, m); }
    w.end_array();
    if (i.instrumentType != InstrumentType::SAMPLER) w.field_string("instrumentType", instrument_type_name(i.instrumentType));
    if (i.soundfontPath)    w.field_string("soundfontPath", *i.soundfontPath);
    if (i.sfBank != 0)      w.field_int("sfBank", i.sfBank);
    if (i.sfPreset != 0)    w.field_int("sfPreset", i.sfPreset);
    if (i.sfOverrides != SFOverrides{}) { w.key("sfOverrides"); emit_sf_overrides(w, i.sfOverrides); }
    if (i.reverbSend != 0x00) w.field_int("reverbSend", i.reverbSend);
    if (i.delaySend != 0x00) w.field_int("delaySend", i.delaySend);
    if (i.nna != 0)         w.field_int("nna", i.nna);
    if (i.dup != 0)         w.field_int("dup", i.dup);
    if (i.eqSlot != -1)     w.field_int("eqSlot", i.eqSlot);
    if (i.slicingMode != 0) w.field_int("slicingMode", i.slicingMode);
    // ⚠️ Defaults to TRUE, so the guard is inverted: the field appears only once turned OFF.
    if (!i.transposeEnabled) w.field_bool("transposeEnabled", i.transposeEnabled);
    if (!i.sliceMarkers.empty()) {
        w.key("sliceMarkers");
        w.begin_array();
        for (int64_t v : i.sliceMarkers) { w.element(); w.value_int(v); }
        w.end_array();
    }
    {   // Up to the last slice that differs from the defaults; none, no field.
        size_t n = i.sliceSettings.size();
        while (n > 0 && i.sliceSettings[n - 1] == Instrument::SliceSetting{}) --n;
        if (n > 0) {
            w.key("sliceSettings");
            w.begin_array();
            for (size_t k = 0; k < n; ++k) {
                w.element(); w.value_int(i.sliceSettings[k].pitch);
                w.element(); w.value_int(i.sliceSettings[k].pan);
            }
            w.end_array();
        }
    }
    // EXTERNAL: every field default-guarded; `midiCC` whole-or-nothing, so others grow no "{}".
    if (i.midiChannel != 0)  w.field_int("midiChannel", i.midiChannel);
    if (i.midiBank != -1)    w.field_int("midiBank", i.midiBank);
    if (i.midiProgram != -1) w.field_int("midiProgram", i.midiProgram);
    if (i.midiLen != 0)      w.field_int("midiLen", i.midiLen);
    if (i.midiChordChannels != 1) w.field_int("midiChordChannels", i.midiChordChannels);
    if (i.midiBendRange != MIDI_BEND_RANGE_DEFAULT) w.field_int("midiBendRange", i.midiBendRange);
    if (i.midiCC != std::vector<MidiCcSlot>(MIDI_CC_SLOTS)) {
        w.key("midiCC");
        w.begin_array();
        for (const auto& s : i.midiCC) {
            w.element();
            w.begin_object();
            if (s.cc != -1)    w.field_int("cc", s.cc);
            if (s.value != -1) w.field_int("value", s.value);
            w.end_object();
        }
        w.end_array();
    }
    w.end_object();
}

template <class T, class F>
inline void emit_pool(JsonWriter& w, const char* key, const std::vector<T>& pool, F&& emit_elem) {
    w.key(key);
    w.begin_array();
    for (const auto& e : pool) { w.element(); emit_elem(w, e); }
    w.end_array();
}

}  // namespace detail

// Serialize a Project to its .twx bytes (minified, no trailing newline).
inline std::string serialize_project(const Project& p) {
    using namespace detail;
    JsonWriter w{JsonLayout::Minified};
    w.begin_object();
    // This app's numbers, never the file's: whatever a newer file held beyond them is gone.
    emit_format(w, SONG_FORMAT);
    if (p.name != "UNTITLED")   w.field_string("name", p.name);
    if (p.tempo != 128)         w.field_int("tempo", p.tempo);
    if (p.swing != 50)          w.field_int("swing", std::clamp(p.swing, 50, 75));
    if (p.transpose != 0)       w.field_int("transpose", p.transpose);
    if (p.masterVolume != 0xFF) w.field_int("masterVolume", p.masterVolume);
    if (p.ottDepth != 0)        w.field_int("ottDepth", p.ottDepth);
    if (p.masterBusFx != 0)     w.field_int("masterBusFx", p.masterBusFx);
    if (p.dustDepth != 0)       w.field_int("dustDepth", p.dustDepth);
    if (p.limiterPreGain != 0)  w.field_int("limiterPreGain", p.limiterPreGain);
    if (p.limiterMode != 0)     w.field_int("limiter", p.limiterMode);
    if (p.interpMode != 1)      w.field_int("interp", p.interpMode);
    if(!p.m8SourceHex.empty())w.field_string("m8SourceHex",p.m8SourceHex);
    if(!p.m8ImportReport.empty())w.field_string("m8ImportReport",p.m8ImportReport);
    w.key("kidBunkaStudio");w.begin_object();w.field_int("version",1);
    w.key("master");w.begin_array();for(int value:p.studioMaster){w.element();w.value_int(value);}w.end_array();w.end_object();
    emit_pool(w, "eqPresets", p.eqPresets, emit_eq_preset);
    if (p.reverbFeedback != 0x60) w.field_int("reverbFeedback", p.reverbFeedback);
    if (p.reverbDamp != 0x80)     w.field_int("reverbDamp", p.reverbDamp);
    if (p.reverbWet != 0x80)      w.field_int("reverbWet", p.reverbWet);
    if (p.reverbInputEq != -1)    w.field_int("reverbInputEq", p.reverbInputEq);
    if (p.reverbPreDelay != 0)    w.field_int("reverbPreDelay", p.reverbPreDelay);
    if (p.reverbWidth != 0x80)    w.field_int("reverbWidth", p.reverbWidth);
    if (p.reverbMod != 0x10)      w.field_int("reverbMod", p.reverbMod);
    if (p.reverbSize != 0x60)     w.field_int("reverbSize", p.reverbSize);
    if (p.reverbAlgo != 0)        w.field_int("reverbAlgo", p.reverbAlgo);
    if (!p.reverbPreset.empty())  w.field_string("reverbPreset", p.reverbPreset);
    if (!p.delayPreset.empty())   w.field_string("delayPreset", p.delayPreset);
    if (p.delayTime != 0x40)      w.field_int("delayTime", p.delayTime);
    if (p.delaySync)              w.field_bool("delaySync", p.delaySync);
    if (p.delayFeedback != 0x60)  w.field_int("delayFeedback", p.delayFeedback);
    if (p.delayWet != 0x80)       w.field_int("delayWet", p.delayWet);
    if (p.delayReverbSend != 0)   w.field_int("delayReverbSend", p.delayReverbSend);
    if (p.delayInputEq != -1)     w.field_int("delayInputEq", p.delayInputEq);
    if (p.delayPong)              w.field_bool("delayPong", p.delayPong);
    if (p.delayTone != 0xFF)      w.field_int("delayTone", p.delayTone);
    if (p.delayWobble != 0)       w.field_int("delayWobble", p.delayWobble);
    if (p.reverbMute)             w.field_bool("reverbMute", p.reverbMute);
    if (p.reverbSolo)             w.field_bool("reverbSolo", p.reverbSolo);
    if (p.delayMute)              w.field_bool("delayMute", p.delayMute);
    if (p.delaySolo)              w.field_bool("delaySolo", p.delaySolo);
    if (p.masterEqSlot != -1)     w.field_int("masterEqSlot", p.masterEqSlot);
    if (p.perform != default_perform_slots()) {
        w.key("perform");
        w.begin_array();
        for (const PerformSlot& s : p.perform) {
            w.element();
            w.begin_object();
            using T = PerformSlot::Type;
            w.field_string("type", s.type == T::MUTE ? "mute" : s.type == T::FILTER ? "filter" : s.type == T::MACRO ? "macro" : "empty");
            if (s.type == T::MUTE) w.field_int("tracks", s.tracks);
            if (s.type == T::MACRO) { w.field_int("instrument", s.instrument); w.field_int("macro", s.macro); }
            w.end_object();
        }
        w.end_array();
    }
    emit_pool(w, "phrases",     p.phrases,     emit_phrase);
    emit_pool(w, "chains",      p.chains,      emit_chain);
    emit_pool(w, "tracks",      p.tracks,      emit_track);
    emit_pool(w, "instruments", p.instruments, emit_instrument);
    emit_pool(w, "tables",      p.tables,      emit_table);
    emit_pool(w, "grooves",     p.grooves,     emit_groove);
    // ⚠️ The scale pool is omitted WHOLE when nothing was authored (every other pool is always
    // written): absent and default both mean chromatic, and older files stay byte-identical.
    {
        bool anyAuthored = (int)p.scales.size() != POOL_SCALES;
        for (const Scale& s : p.scales)
            if (!s.name.empty() || s.enabled != std::vector<int>(12, 1) ||
                s.offset != std::vector<int>(12, 0)) { anyAuthored = true; break; }
        if (anyAuthored) emit_pool(w, "scales", p.scales, emit_scale);
    }
    if (p.scaleKey != 0) w.field_int("scaleKey", p.scaleKey);
    // ⚠️ Omitted whole while every chord is its built-in shape, like the scales above.
    if (chords_authored(p)) emit_pool(w, "chords", p.chords, emit_chord);
    // MIDI. ⚠️ `midiSendProgramChange` defaults to TRUE: inverted guard.
    if (p.midiSyncOut != 0)          w.field_int("midiSyncOut", p.midiSyncOut);
    if (!p.midiSendProgramChange)    w.field_bool("midiSendProgramChange", p.midiSendProgramChange);
    // ⚠️ Omitted whole when empty, so a song that never mapped a knob gains no byte. Fields inside are
    // guarded against their struct defaults: the usual row is `{"controller":74,"dest":5}`.
    if (!p.midiMappings.empty()) {
        w.key("midiMappings");
        w.begin_array();
        for (const MidiMapping& m : p.midiMappings) {
            w.element();
            w.begin_object();
            if (m.controller != 0)  w.field_int("controller", m.controller);
            if (m.dest != 0)        w.field_int("dest", m.dest);
            if (m.scopeIndex != 0)  w.field_int("scopeIndex", m.scopeIndex);
            if (m.rangeMin != 0)    w.field_int("rangeMin", m.rangeMin);
            if (m.rangeMax != 255)  w.field_int("rangeMax", m.rangeMax);
            w.end_object();
        }
        w.end_array();
    }
    w.end_object();
    return std::move(w.out);
}

// Serialize an InstrumentPreset (.pti).
inline std::string serialize_instrument_preset(const InstrumentPreset& ip) {
    using namespace detail;
    JsonWriter w{JsonLayout::Minified};
    w.begin_object();
    emit_format(w, INSTRUMENT_FORMAT);
    w.key("instrument");
    emit_instrument(w, ip.instrument);
    if (ip.tableRows) {
        w.key("tableRows");
        w.begin_array();
        for (const auto& r : *ip.tableRows) { w.element(); emit_table_row(w, r); }
        w.end_array();
    }
    w.end_object();
    return std::move(w.out);
}

}  // namespace songcore

#endif  // POCKETTRACKER_SONGCORE_PROJECT_IO_H
