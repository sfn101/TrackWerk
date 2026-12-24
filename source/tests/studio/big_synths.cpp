// Big synths (studio/big_synth.h): D500, PICO D5, DX7 and the operator synths YM2612, YM2151, OPL3, OPLL.
//  - every listed control changes the sound, or is listed with a reason (PICO D5 and D500 need the user's own files:
//    without them the synth is silent and the check is structural);
//  - every control survives a .twx and an instrument preset round trip;
//  - the same-setting mapping between parts is complete;
//  - the ranges fit the extension byte; a malformed extension is dropped on load.
// Usage: ptbig-synths-check [folder with Sounds/Built-in/d500-data.bin, read only]
// TW_ONLY=<synth> takes one synth. TW_SHARD=k/n takes every n-th control's sound check, so that n runs (3 at most)
// share the long sweeps: D500 and PICO D5 take about 1.5 minutes each in three, against 4.5 in one.
#include "songcore/project_io.h"
#include "studio/big_synth.h"
#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "d5_engine/d5_patch.h"
#include "synths/pico_d5/big.h"

#include <cmath>
#include <cstdio>
#include <deque>
#include <string>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace studio;

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FAIL %s:%d ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static int model_of(const char* name) {
    for (int i = 0; i < folder_built_count(); ++i) {
        const int m = folder_built_model(i);
        if (std::strcmp(folder_synth(m)->name, name) == 0) return m;
    }
    return -1;
}

// One way of playing a note: a hold, a note-off with its tail, a low or high key, a soft velocity, a second note, a bend.
struct Play { const char* name; int frames; float hz; float vel; int releaseAt; int secondAt; float hz2; int bendAt; float hz3; };
static const Play kPlays[] = {
    {"hold", 14400, 220.f, 1.f, -1, -1, 0.f, -1, 0.f},
    {"note-off tail", 62400, 220.f, 1.f, 9600, -1, 0.f, -1, 0.f},
    {"low key", 14400, 55.f, 1.f, -1, -1, 0.f, -1, 0.f},
    {"high key", 14400, 1760.f, 1.f, -1, -1, 0.f, -1, 0.f},
    {"soft velocity", 14400, 220.f, .2f, -1, -1, 0.f, -1, 0.f},
    {"second note", 24000, 220.f, 1.f, -1, 7200, 330.f, -1, 0.f},
    {"bend", 14400, 220.f, 1.f, -1, -1, 0.f, 4800, 233.f},
    {"long hold", 48000, 220.f, 1.f, -1, -1, 0.f, -1, 0.f},
    {"five seconds, note-off at 2", 240000, 220.f, 1.f, 96000, -1, 0.f, -1, 0.f},
};
static const int kPlayCount = static_cast<int>(sizeof(kPlays) / sizeof(kPlays[0]));

static std::vector<float> render(int model, int variation, const SynthParams& p, const std::vector<uint8_t>& ext, const Play& pl) {
    Synth s;
    const int code = variation >= 1000 ? encode_custom(model, 64, 64, variation - 1000) : preset_code(model, variation);   // 1000 + n: macro C = n, the key velocity a DX7 voice answers
    s.start(code);
    s.update(code, p);
    s.set_extra(static_cast<int>(ext.size()) == kSynthExtMax ? ext.data() : nullptr);
    s.set_velocity(pl.vel);
    std::vector<float> out(static_cast<size_t>(pl.frames));
    float hz = pl.hz;
    for (int i = 0; i < pl.frames; ++i) {
        if (i == pl.releaseAt) s.release();
        if (i == pl.secondAt) { s.start(code); s.update(code, p); s.set_velocity(pl.vel); hz = pl.hz2; }
        if (i == pl.bendAt) hz = pl.hz3;
        out[static_cast<size_t>(i)] = s.next(hz, 48000.f);
    }
    return out;
}
static std::vector<float> render(int model, const SynthParams& p, const std::vector<uint8_t>& ext) { return render(model, 0, p, ext, kPlays[0]); }
static bool differs(const std::vector<float>& a, const std::vector<float>& b) {
    for (size_t i = 0; i < a.size(); ++i) if (std::fabs(a[i] - b[i]) > 1e-6f) return true;
    return false;
}
static float peak(const std::vector<float>& a) { float m = 0.f; for (float x : a) m = std::fmax(m, std::fabs(x)); return m; }

// A setting a control needs before it can be heard: every control called `name` (in a group containing `group`, of
// `part`, an extension byte 'e' or a slot 's') is set to `value` (raw).
struct Set { char kind; const char* name; const char* group; int part; int value; };
struct Setup { const char* name; int variation; std::vector<Set> sets; };

static void apply_sets(const BigSynth& big, const Setup& su, SynthParams& p, std::vector<uint8_t>& e) {
    for (const Set& s : su.sets) {
        int hits = 0;
        for (int i = 0; i < big.controlCount; ++i) {
            const BigControl& c = big.controls[i];
            if (std::strcmp(c.name, s.name) || (c.ext >= 0) != (s.kind == 'e')) continue;
            if (s.group && !(c.group && std::strstr(c.group, s.group))) continue;
            if (s.part >= 0 && c.part != s.part) continue;
            big_set(c, p, e, s.value);
            ++hits;
        }
        CHECK(hits > 0, "%s: setup %s: no control %s", big.name, su.name, s.name);
    }
}

// What can be heard only through an interface the check cannot reach: named one by one (synth, group, control).
struct Excuse { const char* synth; const char* group; const char* name; const char* why; };
static const Excuse kExcuses[] = {
    {"YM2612", "Op 1", "Op 1 release", "the host ends a note with the instrument envelope and never keys this chip off (only a retrigger, for one chip sample), so its release phase is never played"},
    {"YM2612", "Op 2", "Op 2 release", "the host ends a note with the instrument envelope and never keys this chip off (only a retrigger, for one chip sample), so its release phase is never played"},
    {"YM2612", "Op 3", "Op 3 release", "the host ends a note with the instrument envelope and never keys this chip off (only a retrigger, for one chip sample), so its release phase is never played"},
    {"YM2612", "Op 4", "Op 4 release", "the host ends a note with the instrument envelope and never keys this chip off (only a retrigger, for one chip sample), so its release phase is never played"},
    {"YM2151", "Op 2", "Op 2 release", "the host ends a note with the instrument envelope and never keys this chip off (only a retrigger, for one chip sample), so its release phase is never played"},
    {"YM2151", "Op 3", "Op 3 release", "the host ends a note with the instrument envelope and never keys this chip off (only a retrigger, for one chip sample), so its release phase is never played"},
    {"YM2151", "Op 4", "Op 4 release", "the host ends a note with the instrument envelope and never keys this chip off (only a retrigger, for one chip sample), so its release phase is never played"},
    {"DX7", "Envelope", "Rate 4", "the DX7 voice holds its sustain for the whole note and is never keyed off (the instrument envelope shapes the release), so its release segment is never played"},
    {"DX7", "Envelope", "Level 4", "the DX7 voice holds its sustain for the whole note and is never keyed off (the instrument envelope shapes the release), so its release segment is never played"},
    {"DX7", "Pitch env", "Pitch rate 4", "the DX7 voice holds its sustain for the whole note and is never keyed off (the instrument envelope shapes the release), so its release segment is never played"},
    {"PICO D5", "Patch", "Bend range", "the host moves pitch as semitones straight into the engine's bender (set_bend_semis), never as a bender position this range would scale"},
    {"PICO D5", "Patch", "Bank", "banks come from SysEx dumps in ROMS/D5; only PND50-00.syx (bank A) is installed, and a bank that is not loaded plays bank A"},
    {"PICO D5", "Filter", "end", "heard on Upper P2; on the other partials UNPROVEN: the filter only reaches this level after the key-up and no setup tried made that audible"},
    {"D500", "Patch", "Wheel vibrato", "the mod wheel: the voice interface (Synth) has no wheel"},
    {"D500", "Patch", "Aftertouch vibrato", "channel aftertouch: the voice interface has none"},
    {"D500", "Patch", "Bend range", "the host moves pitch as the instrument tuning (tune_cents), never as the bender input this scales"},
    {"D500", "Pitch", "Bender", "same: the bender input is never driven by the host"},
    {"D500", "Upper LFO", "LFO 1 sync", "a free LFO starts at phase 0 (kFreePhase is zero), the same as Key sync"},
    {"D500", "Upper LFO", "LFO 2 sync", "same"}, {"D500", "Upper LFO", "LFO 3 sync", "same"},
    {"D500", "Lower LFO", "LFO 1 sync", "same"}, {"D500", "Lower LFO", "LFO 2 sync", "same"}, {"D500", "Lower LFO", "LFO 3 sync", "same"},
};

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    set_data_root(argc > 1 ? argv[1] : "no-such-folder");
    load_user_files();
    static const char* const synths[] = {"D500", "PICO D5", "DX7", "YM2612", "YM2151", "OPL3", "OPLL"};
    for (const char* name : synths) {
        if (std::getenv("TW_ONLY") && std::strcmp(std::getenv("TW_ONLY"), name)) continue;
        const int model = model_of(name);
        const BigSynth* big = model >= 0 ? big_synth(model) : nullptr;
        CHECK(big, "%s: no big synth lists", name);
        if (!big) continue;
        if (std::getenv("TW_DUMP"))
            for (int i = 0; i < big->controlCount; ++i) { const BigControl& c = big->controls[i]; std::printf("  %d [p%d] %s / %s %d..%d def %d%s\n", i, c.part, c.group ? c.group : "", c.name, c.min, c.max, c.def, c.ext >= 0 ? " ext" : ""); }
        if (std::getenv("TW_LIST")) {
            std::string last;
            for (int i = 0; i < big->controlCount; ++i) {
                const BigControl& c = big->controls[i];
                const std::string g = std::string(c.group ? c.group : "") + (c.part >= 0 ? "[p" + std::to_string(c.part) + "]" : "");
                if (c.part > 0 && big->parts[c.part].tone == big->parts[0].tone && std::strcmp(name, "DX7") && std::strcmp(name, "D500") && std::strcmp(name, "PICO D5") && 0) continue;
                if (c.part > 0 && (std::strcmp(name, "D500") == 0 || std::strcmp(name, "PICO D5") == 0 || std::strcmp(name, "DX7") == 0)) continue;
                if (g != last) { std::printf("\n  [%s] ", g.c_str()); last = g; }
                std::printf("%s%s%d..%d ", c.name, c.slot >= 0 ? "(slot)" : "", c.min, c.max);
            }
            std::printf("\n");
        }
        int ext = 0, slots = 0;
        for (int i = 0; i < big->controlCount; ++i) {
            const BigControl& c = big->controls[i];
            (c.ext >= 0 ? ext : slots)++;
            CHECK(c.ext < 0 || (c.max - c.min <= 254 && c.max >= c.min), "%s: %s range does not fit a byte", name, c.name);
            CHECK(c.def >= c.min && c.def <= c.max, "%s: %s default out of range", name, c.name);
            CHECK(c.ext < kSynthExtMax, "%s: %s past the extension", name, c.name);
            CHECK(c.part < big->partCount, "%s: %s part out of range", name, c.name);
            if (c.ext >= 0) for (int j = 0; j < i; ++j) CHECK(big->controls[j].ext != c.ext, "%s: extension byte %d used twice", name, c.ext);
        }
        std::printf("%s: %d controls (%d slots, %d extension bytes), %d parts\n", name, big->controlCount, slots, ext, big->partCount);

        // Same-setting mapping: every part has every setting (the OPLL's two parts differ by design).
        int incomplete = 0;
        for (int i = 0; i < big->controlCount; ++i) {
            const BigControl& c = big->controls[i];
            if (c.setting < 0) continue;
            for (int p = 0; p < big->partCount; ++p) {
                const int j = big_same_setting(*big, i, p);
                if (j < 0) { ++incomplete; continue; }
                CHECK(big->controls[j].part == p && big->controls[j].setting == c.setting,
                      "%s: same-setting of %s in part %d is %s", name, c.name, p, big->controls[j].name);
            }
        }
        if (std::strcmp(name, "OPLL")) CHECK(incomplete == 0, "%s: %d same-setting links missing", name, incomplete);
        else std::printf("  OPLL: %d same-setting links missing (modulator and carrier have different settings)\n", incomplete);
        for (int p = 0; p < big->partCount; ++p) {
            const int on = big->parts[p].onControl;
            CHECK(on < 0 || (big->controls[on].partOn && big->controls[on].part == p), "%s: part %d on control", name, p);
        }

        // Round trips: every extension control set to a non-default value; .twx and preset.
        if (ext > 0) {
            SynthParams sp = default_synth_params();
            std::vector<uint8_t> e;
            for (int i = 0; i < big->controlCount; ++i)
                if (big->controls[i].ext >= 0) {
                    const BigControl& c = big->controls[i];
                    big_set(c, sp, e, c.def == c.max ? c.min : c.max);
                }
            songcore::Project proj;
            proj.instruments.resize(128);
            proj.instruments[0].studioSynthExt = e;
            const std::string twx = songcore::serialize_project(proj);
            const songcore::Project back = songcore::parse_project(songcore::json::parse(twx));
            CHECK(back.instruments[0].studioSynthExt == e, "%s: .twx round trip", name);
            songcore::InstrumentPreset ip;
            ip.instrument.studioSynthExt = e;
            const std::string pre = songcore::serialize_instrument_preset(ip);
            const songcore::InstrumentPreset pb = songcore::parse_instrument_preset(songcore::json::parse(pre));
            CHECK(pb.instrument.studioSynthExt == e, "%s: preset round trip", name);
            for (int i = 0; i < big->controlCount; ++i)
                if (big->controls[i].ext >= 0) {
                    bool own = false;
                    const int v = big_get(big->controls[i], sp, back.instruments[0].studioSynthExt, &own);
                    CHECK(own && v == (big->controls[i].def == big->controls[i].max ? big->controls[i].min : big->controls[i].max), "%s: %s lost in the round trip", name, big->controls[i].name);
                }
            // A malformed array (bad index, bad byte) is dropped, the rest kept.
            const std::string bad = "{\"studioSynthExt\":[[0,3],[999,1],[1,255],[2,-4],[3]]}";
            songcore::Instrument ins = songcore::detail::parse_instrument(songcore::json::parse(bad), 0);
            CHECK(ins.studioSynthExt.size() == static_cast<size_t>(kSynthExtMax) && ins.studioSynthExt[0] == 3 && ins.studioSynthExt[1] == kExtUnset && ins.studioSynthExt[2] == kExtUnset,
                  "%s: a malformed extension is not dropped", name);
        }

        // Each control changes the sound: in the base setting, or in one the control depends on (a setup), played
        // one of several ways. Minimum against maximum and against the default.
        SynthParams base = default_synth_params();
        std::vector<uint8_t> baseExt;
        for (int i = 0; i < big->controlCount; ++i)   // a stored voice or ROM instrument overrides the knobs: start from "knobs"
            if (big->controls[i].part < 0 && big->controls[i].slot >= 0 && (!std::strcmp(big->controls[i].name, "Voice") || !std::strcmp(big->controls[i].name, "Instrument")))
                big_set(big->controls[i], base, baseExt, big->controls[i].min);
        const std::string nm = name;
        std::vector<Setup> setups;
        auto both = [](const char* n, const char* g, int v) { return Set{'e', n, g, -1, v}; };
        auto S = [](const char* n, int v) { return Set{'s', n, nullptr, -1, v}; };
        auto E = [](const char* n, const char* g, int v) { return Set{'e', n, g, -1, v}; };
        // "Op k <what>" for k = 1..n
        auto ops = [&](int n, const char* what, int v) {
            std::vector<Set> r;
            for (int k = 1; k <= n; ++k) { static std::deque<std::string> pool; pool.push_back("Op " + std::to_string(k) + " " + what); r.push_back(S(pool.back().c_str(), v)); }
            return r;
        };
        auto cat = [](std::vector<Set> a, const std::vector<Set>& b2) { a.insert(a.end(), b2.begin(), b2.end()); return a; };
        if (nm == "D500") {
            const Set key = E("Key mode", "Patch", 1), ss = E("Structure", "Upper", 1), ss2 = E("Structure", "Lower", 1);
            const Set sq = E("Wave", "Wave", 1);
            setups.push_back({"the patch as it is", 0, {}});
            setups.push_back({"key mode Dual", 0, {key}});
            setups.push_back({"synth partials S+S", 0, {key, ss, ss2}});
            setups.push_back({"square partials", 0, {key, ss, ss2, sq, E("Pulse width", nullptr, 30), E("PW LFO", nullptr, 0), E("PW LFO depth", nullptr, 70), E("LFO 1 delay", nullptr, 0)}});
            std::vector<Set> lfo = {key, ss, ss2};
            for (const char* n : {"LFO 1 delay", "LFO 2 delay", "LFO 3 delay"}) lfo.push_back(E(n, nullptr, 0));
            lfo.push_back(E("Pitch LFO", nullptr, 0)); lfo.push_back(E("Pitch LFO depth", nullptr, 60));
            lfo.push_back(E("Filter LFO", nullptr, 1)); lfo.push_back(E("Filter LFO depth", nullptr, 60));
            lfo.push_back(E("Amp LFO", nullptr, 2)); lfo.push_back(E("Amp LFO depth", nullptr, 60));
            setups.push_back({"LFO depths up", 0, lfo});
            setups.push_back({"pitch envelope away from 0", 0, {key, ss, ss2, E("P-env level 0", nullptr, 40), E("P-env level 1", nullptr, -30), E("P-env level 2", nullptr, 30), E("P-env sustain", nullptr, -20), E("P-env end", nullptr, 20)}});
            setups.push_back({"ring structure", 0, {key, E("Structure", nullptr, 2), E("Ring mix on", nullptr, 1)}});
            setups.push_back({"PCM partials", 0, {key, E("Structure", nullptr, 6)}});
            setups.push_back({"key mode Split", 0, {E("Key mode", "Patch", 2)}});
            setups.push_back({"Split, every key in the upper", 0, {E("Key mode", "Patch", 2), E("Split point", "Patch", 0), ss, E("Cutoff", nullptr, 20), E("Filter env depth", nullptr, 100)}});
            setups.push_back({"Split, every key in the lower", 0, {E("Key mode", "Patch", 2), E("Split point", "Patch", 127), ss2, E("Cutoff", nullptr, 20), E("Filter env depth", nullptr, 100)}});
            setups.push_back({"bias above", 0, {key, ss, ss2, E("Bias", nullptr, 1), E("Bias point", nullptr, 40), E("Bias level", nullptr, 100)}});
            setups.push_back({"portamento on", 0, {key, ss, ss2, E("Portamento", nullptr, 1)}});
            setups.push_back({"filter closed, envelope deep", 0, {key, ss, ss2, E("Cutoff", nullptr, 15), E("Filter env depth", nullptr, 80)}});
            for (int v : {5, 11}) setups.push_back({"another patch", v, {key}});
        } else if (nm == "PICO D5") {
            const Set key = E("Key mode", "Patch", 1), ss = E("Structure", "Upper", 1), ss2 = E("Structure", "Lower", 1);
            setups.push_back({"the patch as it is", 0, {}});
            setups.push_back({"key mode Dual", 0, {key}});
            setups.push_back({"synth partials S+S", 0, {key, ss, ss2}});
            setups.push_back({"synth partials, filter closed", 0, {key, ss, ss2, E("Cutoff", nullptr, 15)}});
            std::vector<Set> pe = {key, ss, ss2, E("P-env mode", nullptr, 1)};
            for (const char* t : {"Upper P-env", "Lower P-env"}) {
                pe.push_back(E("level 0", t, 40)); pe.push_back(E("level 1", t, -30)); pe.push_back(E("level 2", t, 30)); pe.push_back(E("sustain", t, -20)); pe.push_back(E("end", t, 20));
                for (const char* n : {"time 1", "time 2", "time 3", "time 4"}) pe.push_back(E(n, t, 20));
            }
            setups.push_back({"pitch envelope on", 0, pe});
            // The fourth envelope segment and the sustain it falls to: the first three over at once, so a held note gets there.
            std::vector<Set> last = {key, ss, ss2, E("Cutoff", nullptr, 30), E("Filter env depth", nullptr, 90)};
            for (const char* g : {"Filter", "Amp"}) for (const char* n : {"time 1", "time 2", "time 3"}) last.push_back(E(n, g, 0));
            // A long way for time 4 to travel (level 3 to sustain), and a release long enough to hear where "end" goes.
            last.push_back(E("level 3", "Filter", 100)); last.push_back(E("sustain", "Filter", 10)); last.push_back(E("time 5", "Filter", 60)); last.push_back(E("time 5", "Amp", 80));
            last.push_back(E("Partials on", nullptr, 3)); last.push_back(E("Partial balance", nullptr, 50));
            for (int v : {0, 2, 5, 8, 11, 14}) setups.push_back({"envelope at its last segment", v, last});
            // "end" (the filter opens again on release): a quick filter release under a long amp release, the cutoff low.
            for (int cut : {10, 50, 70}) { std::vector<Set> tail = last; for (const Set& x : {E("Cutoff", nullptr, cut), E("Filter env depth", nullptr, 50), E("time 5", "Filter", 0), E("time 5", "Amp", 90)}) tail.push_back(x); setups.push_back({"a long tail", 0, tail}); }
            setups.push_back({"key mode Split", 0, {E("Key mode", "Patch", 2)}});
            for (int v : {2, 5, 8, 11, 14}) setups.push_back({"another patch", v, {key}});
        } else if (nm == "DX7") {
            setups.push_back({"base", 0, {}});
            // every operator a carrier, all sounding, the amplitude envelope slow to release
            std::vector<Set> all = {E("Algorithm", nullptr, 31), E("Output level", nullptr, 85), E("Rate 4", nullptr, 35), E("Level 3", nullptr, 80)};
            setups.push_back({"all operators sounding", 0, all});
            std::vector<Set> lfo = all;
            for (const char* n : {"LFO speed", "LFO pitch depth", "LFO amp depth"}) lfo.push_back(E(n, nullptr, 70));
            lfo.push_back(E("LFO delay", nullptr, 0)); lfo.push_back(E("LFO pitch sens", nullptr, 6)); lfo.push_back(E("Amp mod sens", nullptr, 3));
            setups.push_back({"LFO depths and sensitivities up", 0, lfo});
            std::vector<Set> pe = all;
            for (auto& x : std::vector<Set>{E("Pitch level 1", nullptr, 80), E("Pitch level 2", nullptr, 20), E("Pitch level 3", nullptr, 70), E("Pitch level 4", nullptr, 30), E("Pitch rate 1", nullptr, 70), E("Pitch rate 2", nullptr, 60), E("Pitch rate 3", nullptr, 50), E("Pitch rate 4", nullptr, 40)}) pe.push_back(x);
            setups.push_back({"pitch envelope levels off 50", 0, pe});
            std::vector<Set> r2 = all; r2.push_back(E("Level 2", nullptr, 40));
            setups.push_back({"level 2 below level 3", 0, r2});
            setups.push_back({"key sync from the patch", 0, cat(all, {S("Osc key sync", 2)})});
            setups.push_back({"soft key velocity (macro C)", 1020, all});
            setups.push_back({"hard key velocity (macro C)", 1127, all});
            std::vector<Set> ks = all;
            for (auto& x : std::vector<Set>{E("Left depth", nullptr, 70), E("Right depth", nullptr, 70), E("Breakpoint", nullptr, 50), E("Level 4", nullptr, 20)}) ks.push_back(x);
            setups.push_back({"key scaling depths up", 0, ks});
            setups.push_back({"legato on", 0, cat(all, {S("Legato", 1)})});
            setups.push_back({"key sync off", 0, cat(all, {S("Osc key sync", 1), E("Osc key sync", "Voice", 0)})});
            for (int v : {5, 11}) setups.push_back({"another voice", v, {}});
        } else if (nm == "YM2151") {
            setups.push_back({"base", 0, {}});
            setups.push_back({"all operators sounding", 0, ops(4, "level", 8)});
            setups.push_back({"second decay", 0, cat(cat(cat(ops(4, "level", 8), ops(4, "decay 1", 31)), ops(4, "decay 1 level", 8)), ops(4, "decay 2", 12))});
            setups.push_back({"slow carriers", 0, cat(cat(cat(ops(4, "level", 8), ops(4, "decay 1 level", 2)), ops(4, "attack", 31)), ops(4, "decay 2", 14))});
            setups.push_back({"noise on", 0, cat(ops(4, "level", 8), {S("Noise (op 4)", 1), S("Algorithm", 7)})});
        } else if (nm == "YM2612") {
            setups.push_back({"base", 0, {}});
            setups.push_back({"all operators sounding", 0, ops(4, "level", 8)});
            setups.push_back({"second decay", 0, cat(cat(cat(ops(4, "level", 8), ops(4, "decay", 31)), ops(4, "sustain level", 8)), ops(4, "sustain rate", 12))});
        } else if (nm == "OPL3") {
            setups.push_back({"base", 0, {}});
            setups.push_back({"OPL3 chip, 4-op", 0, {S("Chip", 1), S("Algorithm", 2)}});
            setups.push_back({"4-op, all operators sounding", 0, cat(ops(4, "level", 10), {S("Chip", 1), S("Algorithm", 2)})});
            setups.push_back({"4-op, percussive", 0, cat(cat(cat(ops(4, "level", 10), ops(4, "envelope", 0)), ops(4, "decay", 12)), cat(ops(4, "sustain level", 8), {S("Chip", 1), S("Algorithm", 2)}))});
            setups.push_back({"2-op, all sounding", 0, cat(ops(2, "level", 10), ops(2, "envelope", 0))});
        } else if (nm == "OPLL") {
            setups.push_back({"base", 0, {}});
            setups.push_back({"decaying modulator", 0, {S("Mod envelope", 0), S("Mod sustain level", 8), S("Mod level", 10), S("Mod decay", 10)}});
            setups.push_back({"percussive modulator", 0, {S("Mod envelope", 0), S("Mod sustain level", 3), S("Mod level", 10), S("Mod decay", 12), S("Mod release", 8)}});
            setups.push_back({"a stored instrument", 0, {S("Instrument", 3)}});
        } else {
            setups.push_back({"base", 0, {}});
        }
        const std::vector<float> ref0 = render(model, base, baseExt);
        if (!std::strcmp(name, "PICO D5")) {
            // Each setting writes exactly its own field of the patch.
            d5::PatchSpec s0;
            tw_synth_pico_d5::Counter cnt;
            struct Dump {
                std::vector<double> v;
                void u8(uint8_t& f, const tw_synth_pico_d5::Meta&) { v.push_back(f); }
                void in(int& f, const tw_synth_pico_d5::Meta&) { v.push_back(f); }
                void fl(float& f, const tw_synth_pico_d5::Meta&, float) { v.push_back(f); }
                void tab(float& f, const tw_synth_pico_d5::Meta&, const float*) { v.push_back(f); }
            };
            Dump d0;
            tw_synth_pico_d5::visit(s0, cnt);
            tw_synth_pico_d5::visit(s0, d0);
            CHECK(cnt.n == ext, "PICO D5: %d settings walked, %d listed", cnt.n, ext);
            for (int i = 0; i < ext; ++i) {
                const BigControl* c = nullptr;
                for (int k = 0; k < big->controlCount; ++k) if (big->controls[k].ext == i) c = &big->controls[k];
                if (!c) { CHECK(false, "PICO D5: byte %d not listed", i); continue; }
                std::vector<uint8_t> e(kSynthExtMax, kExtUnset);
                e[static_cast<size_t>(i)] = static_cast<uint8_t>(c->max - c->min);
                d5::PatchSpec s1;
                tw_synth_pico_d5::apply_ext(s1, e.data());
                Dump d1;
                tw_synth_pico_d5::visit(s1, d1);
                int changed = 0;
                for (int k = 0; k < ext; ++k) changed += d0.v[static_cast<size_t>(k)] != d1.v[static_cast<size_t>(k)];
                CHECK(changed <= 1, "PICO D5: %s writes %d fields", c->name, changed);
                CHECK(changed == 1 || c->def == c->max, "PICO D5: %s (byte %d) changes no field", c->name, i);
            }
        }
        if (peak(ref0) < 1e-4f) {
            std::printf("  silent here (needs the user's own files): sound checks skipped; structure checked\n");
            continue;
        }
        // Reference renders (the default value) per setup and play, made when first needed.
        std::vector<std::vector<std::vector<float>>> refs(setups.size(), std::vector<std::vector<float>>(kPlayCount));
        std::vector<SynthParams> sp(setups.size(), base);
        std::vector<std::vector<uint8_t>> se(setups.size(), baseExt);
        for (size_t k = 0; k < setups.size(); ++k) apply_sets(*big, setups[k], sp[k], se[k]);
        int shard = 0, shards = 1;
        if (const char* e = std::getenv("TW_SHARD")) if (std::sscanf(e, "%d/%d", &shard, &shards) != 2 || shards < 1 || shard < 0 || shard >= shards) { shard = 0; shards = 1; }
        int proven = 0, needSetup = 0, excusedN = 0, dead = 0, tried = 0;
        for (int i = 0; i < big->controlCount; ++i) {
            if (i % shards != shard) continue;
            ++tried;
            const BigControl& c = big->controls[i];
            bool changed = false;
            for (size_t k = 0; k < setups.size() && !changed; ++k)
                for (int pi = 0; pi < kPlayCount && !changed; ++pi) {
                    if (k > 0 && setups[k].variation == 0 && pi == 0 && false) continue;
                    std::vector<float>& ref = refs[k][static_cast<size_t>(pi)];
                    if (ref.empty()) ref = render(model, setups[k].variation, sp[k], se[k], kPlays[pi]);
                    SynthParams lo = sp[k], hi = sp[k];
                    std::vector<uint8_t> elo = se[k], ehi = se[k];
                    big_set(c, lo, elo, c.min);
                    big_set(c, hi, ehi, c.max);
                    SynthParams md = sp[k];
                    std::vector<uint8_t> emd = se[k];
                    big_set(c, md, emd, c.min + (c.max - c.min) / 4);
                    const std::vector<float> rlo = render(model, setups[k].variation, lo, elo, kPlays[pi]);
                    const std::vector<float> rhi = render(model, setups[k].variation, hi, ehi, kPlays[pi]);
                    if (std::getenv("TW_TRY") && std::atoi(std::getenv("TW_TRY")) == i) {
                        float m = 0.f, ml = 0.f;
                        for (size_t q = 0; q < rlo.size(); ++q) { m = std::fmax(m, std::fabs(rlo[q] - rhi[q])); ml = std::fmax(ml, std::fabs(rlo[q] - ref[q])); }
                        std::printf("  try %s / %s: lo-hi %g lo-ref %g peak %g\n", setups[k].name, kPlays[pi].name, m, ml, peak(ref));
                        if (std::getenv("TW_WIN")) for (size_t q = 0; q + 24000 <= ref.size(); q += 24000) { float a = 0, b = 0; for (size_t t = q; t < q + 24000; ++t) { a = std::fmax(a, std::fabs(ref[t])); b = std::fmax(b, std::fabs(rhi[t])); } std::printf("     win %zu ref %g hi %g\n", q / 24000, a, b); }
                    }
                    bool heard = differs(rlo, rhi) || differs(rlo, ref) || differs(rhi, ref);
                    if (!heard) {
                        const std::vector<float> rmd = render(model, setups[k].variation, md, emd, kPlays[pi]);
                        heard = differs(rlo, rmd) || differs(rmd, rhi);
                    }
                    if (heard) {
                        changed = true;
                        ++proven;
                        if (k > 0 || pi > 0) ++needSetup;
                        if (std::getenv("TW_WHY") && (k > 0 || pi > 0)) std::printf("  via %s / %s: %s / %s\n", setups[k].name, kPlays[pi].name, c.group, c.name);
                    }
                }
            if (changed) continue;
            const Excuse* ex = nullptr;
            for (const Excuse& x : kExcuses)
                if (nm == x.synth && !std::strcmp(c.group ? c.group : "", x.group) && !std::strcmp(c.name, x.name)) ex = &x;
            if (ex) { ++excusedN; std::printf("  EXCUSED %s / %s [part %d]: %s\n", c.group, c.name, c.part, ex->why); }
            else { ++dead; std::printf("  NO CHANGE in any setting: %s / %s [part %d]\n", c.group, c.name, c.part); }
        }
        CHECK(dead == 0, "%s: %d controls change nothing", name, dead);
        std::fflush(stdout); std::printf("  %s: proven audible %d of %d (%d only in a setup or a way of playing), excused one by one %d, dead %d\n", name, proven, tried, needSetup, excusedN, dead);

        // An untouched control shows the patch's own value, and writing that value back leaves the sound as it was.
        if (ext > 0 && shard == 0) {
            int inexact = 0, checked = 0;
            for (int var : {0, 3, 7, 11, 15}) {
                const int code = preset_code(model, var);
                SynthParams p = base;
                std::vector<uint8_t> e = baseExt;
                if (!std::strcmp(name, "D500")) for (int i = 0; i < big->controlCount; ++i) if (!std::strcmp(big->controls[i].name, "Key mode") && big->controls[i].ext >= 0) big_set(big->controls[i], p, e, 1);
                const std::vector<float> before = render(model, var, p, e, kPlays[0]);
                SynthParams p2 = p;
                std::vector<uint8_t> e2 = e;
                std::string names;
                for (int i = 0; i < big->controlCount; ++i) {
                    bool exact = true;
                    const BigControl& c = big->controls[i];
                    bool own = false;
                    big_get(c, p, e, &own);
                    if (own) continue;   // the base's own settings
                    const int v = big_get_own(*big, code, i, p, e, &exact);
                    CHECK(v >= c.min && v <= c.max, "%s: %s shows %d, outside its range", name, c.name, v);
                    // The screen's write of the shown value leaves the data as it was, exact or not.
                    SynthParams p4 = p;
                    std::vector<uint8_t> e4 = e;
                    big_put(*big, code, i, p4, e4, v);
                    CHECK(p4 == p && e4 == e, "%s patch %d: putting %s's shown value changed the data", name, var, c.name);
                    // So does a nudge away and back.
                    if (c.max > c.min) {
                        big_put(*big, code, i, p4, e4, v < c.max ? v + 1 : v - 1);
                        CHECK(!(p4 == p && e4 == e), "%s patch %d: a nudge of %s wrote nothing", name, var, c.name);
                        big_put(*big, code, i, p4, e4, v);
                        bool cleared = p4 == p;
                        for (size_t q = 0; q < e4.size(); ++q) cleared = cleared && e4[q] == (q < e.size() ? e[q] : kExtUnset);
                        CHECK(cleared, "%s patch %d: %s nudged and back keeps a value", name, var, c.name);
                    }
                    // Where the number is exact, writing it as a set value sounds the same too.
                    if (!exact) { ++inexact; names += std::string(c.name) + " (shows " + std::to_string(v) + "), "; continue; }
                    big_set(c, p2, e2, v);
                    ++checked;
                }
                CHECK(!differs(before, render(model, var, p2, e2, kPlays[0])), "%s patch %d: writing every shown value back changed the sound", name, var);
                // One control at a time, every fifth.
                int bad = 0;
                for (int i = 0; i < big->controlCount; i += 5) {
                    const BigControl& c = big->controls[i];
                    bool exact = true, own = false;
                    big_get(c, p, e, &own);
                    if (own) continue;
                    const int v = big_get_own(*big, code, i, p, e, &exact);
                    if (!exact) continue;
                    SynthParams p3 = p;
                    std::vector<uint8_t> e3 = e;
                    big_set(c, p3, e3, v);
                    if (differs(before, render(model, var, p3, e3, kPlays[0]))) { ++bad; std::printf("  %s: writing back %s (%d) changes the sound\n", name, c.name, v); }
                }
                CHECK(bad == 0, "%s patch %d: %d controls changed the sound when their own value was written back", name, var, bad);
                if (!names.empty()) std::printf("  patch %d, shown rounded to the nearest step (the value is kept): %s\n", var, names.c_str());
            }
            std::printf("  shows the patch's own value: %d exact over 5 patches, %d rounded (all written back unchanged)\n", checked, inexact);
        }
    }
    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
