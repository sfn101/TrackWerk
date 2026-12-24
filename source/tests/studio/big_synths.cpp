// Big synths (studio/big_synth.h): D500, PICO D5, DX7 and the operator synths YM2612, YM2151, OPL3, OPLL.
//  - every listed control changes the sound, or is listed with a reason (PICO D5 and D500 need the user's own files:
//    without them the synth is silent and the check is structural);
//  - every control survives a .twx and an instrument preset round trip;
//  - the same-setting mapping between parts is complete;
//  - the ranges fit the extension byte; a malformed extension is dropped on load.
// Usage: ptbig-synths-check [folder with Sounds/Built-in/d500-data.bin, read only]
#include "songcore/project_io.h"
#include "studio/big_synth.h"
#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "d5_engine/d5_patch.h"
#include "synths/pico_d5/big.h"

#include <cmath>
#include <cstdio>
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

static std::vector<float> render(int model, const SynthParams& p, const std::vector<uint8_t>& ext, int frames = 14400, float hz = 220.f) {
    Synth s;
    const int code = preset_code(model, 0);
    s.start(code);
    s.update(code, p);
    s.set_extra(static_cast<int>(ext.size()) == kSynthExtMax ? ext.data() : nullptr);
    std::vector<float> out(static_cast<size_t>(frames));
    for (float& x : out) x = s.next(hz, 48000.f);
    return out;
}
static bool differs(const std::vector<float>& a, const std::vector<float>& b) {
    for (size_t i = 0; i < a.size(); ++i) if (std::fabs(a[i] - b[i]) > 1e-6f) return true;
    return false;
}
static float peak(const std::vector<float>& a) { float m = 0.f; for (float x : a) m = std::fmax(m, std::fabs(x)); return m; }

// Why a control may leave the sound unchanged, for the ones the sweep finds silent. "" = no excuse.
static const char* reason(const char* synth, const BigControl& c) {
    const std::string n = c.name, g = c.group ? c.group : "";
    if (n.find("elease") != std::string::npos) return "release: the check holds the note and never lets go";
    if (!std::strcmp(synth, "YM2151") && n == "Noise frequency") return "noise runs only with Noise (op 4) switched on";
    if (!std::strcmp(synth, "OPL3") && (g == "Algorithm" || g == "Op 3" || g == "Op 4")) return "operators 3 and 4 and the 4-op algorithm count only in the OPL3's 4-operator mode";
    if (!std::strcmp(synth, "OPLL") && (n == "Chip" || n == "Mod decay" || n == "Mod envelope")) return "the chip type changes only the ROM instruments; a held sustained envelope skips its decay";
    if (!std::strcmp(synth, "DX7") && (n == "Legato" || g == "Envelope")) return "legato needs a second note; envelope stages 2-4 follow the held first stage, rate 4 and level 4 are the release";
    if (!std::strcmp(synth, "PICO D5") && (g == "Wave" || g == "Filter")) return "the default sound's partials use PCM waves or an open filter: heard only on a synth-wave partial or a closed filter; the write itself is checked structurally";
    if (n == "Release" || n == "end" || n == "sustain" || n == "Filter end" || n == "Filter sustain" || n == "Amp sustain" ||
        n.find("time 5") != std::string::npos || n.find("time 4") != std::string::npos || n.find("time 3") != std::string::npos || n == "level 3")
        return "a late envelope stage or the release: the check holds the note for 4 s without releasing it";
    if (n == "Bank" || n == "Split point" || n == "Bend range" || n == "Sample" || n == "P1 sample" || n == "P2 sample")
        return "needs a second bank, a split, a pitch bend or a PCM partial";
    if (!std::strcmp(synth, "PICO D5") && (g.find("LFO") != std::string::npos || g.find("P-env") != std::string::npos || n == "P-env mode" || n == "Env depth key follow" || n == "Filter pitch follow"))
        return "an LFO, the pitch envelope or a key follow acts only where the patch routes it (depth, mode)";
    if (n == "Bender" || n == "Glide") return "performance control: no pitch bend or second note in the check";
    if (!std::strcmp(synth, "D500")) {
        if (n.find("LFO") != std::string::npos || g.find("LFO") != std::string::npos) return "an LFO acts only where a partial's LFO depth routes it";
        if (n == "Sample" || n == "Wave" || n == "PW velocity" || n == "Pulse width" || n == "PW LFO" || n == "PW LFO depth") return "a synth-wave setting is heard only on a partial of type S";
        if (n.find("P-env") != std::string::npos || g.find("P-env") != std::string::npos || n == "Pitch env") return "the pitch envelope is heard only with a partial's pitch env switched on";
        if (n == "Bias point" || n == "Bias level" || n == "Bias") return "bias acts only on keys past its point";
        if (n == "Split point" || n == "Key mode") return "splits need two tones played apart by key";
        if (n == "Portamento" || n == "Porta time" || n == "Wheel vibrato" || n == "Aftertouch vibrato" || n == "Bend range") return "performance controls: no mod wheel, bend or second note in the check";
        if (n == "Structure" || n == "Ring mix on" || n == "Ring mix") return "ring modulation is heard only in a ring structure";
        if (n.find("time key") != std::string::npos || n.find("key follow") != std::string::npos || n == "Filter velocity" || n == "Velocity") return "a key or velocity follow acts only away from the check's key and velocity";
        if (n == "Filter") return "filter switch: heard only when the partial is a synth partial";
        return "";
    }
    if (!std::strcmp(synth, "DX7")) {
        if (g == "LFO" || n.find("LFO") != std::string::npos) return "the LFO acts only with a pitch or amp depth";
        if (g == "Pitch env") return "the pitch envelope is heard only when its levels are away from 50";
        if (g == "Scaling" || n == "Rate scaling" || n == "Velocity sens" || n == "Amp mod sens") return "scaling and sensitivities act away from the check's key and velocity";
        if (n == "Osc key sync") return "key sync acts only on a repeated note";
        return "";
    }
    if (n.find("key scale") != std::string::npos || n.find("velocity") != std::string::npos || n.find("tremolo") != std::string::npos || n.find("vibrato") != std::string::npos) return "acts only with key scaling, velocity or the chip's LFO";
    return "";
}

int main(int argc, char** argv) {
    set_data_root(argc > 1 ? argv[1] : "no-such-folder");
    load_user_files();
    static const char* const synths[] = {"D500", "PICO D5", "DX7", "YM2612", "YM2151", "OPL3", "OPLL"};
    for (const char* name : synths) {
        const int model = model_of(name);
        const BigSynth* big = model >= 0 ? big_synth(model) : nullptr;
        CHECK(big, "%s: no big synth lists", name);
        if (!big) continue;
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

        // Each control changes the sound.
        SynthParams base = default_synth_params();
        std::vector<uint8_t> baseExt;
        if (!std::strcmp(name, "D500")) {}
        if (!std::strcmp(name, "D500"))   // both tones sound: key mode Dual
            for (int i = 0; i < big->controlCount; ++i)
                if (!std::strcmp(big->controls[i].name, "Key mode")) big_set(big->controls[i], base, baseExt, 1);
        for (int i = 0; i < big->controlCount; ++i)   // a stored voice or ROM instrument overrides the knobs: start from "knobs"
            if (big->controls[i].part < 0 && (!std::strcmp(big->controls[i].name, "Voice") || !std::strcmp(big->controls[i].name, "Instrument")))
                big_set(big->controls[i], base, baseExt, big->controls[i].min);
        const std::vector<float> ref = render(model, base, baseExt);
        if (!std::strcmp(name, "PICO D5")) {
            // Each setting writes exactly its own field of the patch.
            d5::PatchSpec s0;
            tw_synth_pico_d5::Counter cnt;
            struct Dump {
                std::vector<double> v;
                void u8(uint8_t& f, const tw_synth_pico_d5::Meta&) { v.push_back(f); }
                void in(int& f, const tw_synth_pico_d5::Meta&) { v.push_back(f); }
                void fl(float& f, const tw_synth_pico_d5::Meta&, float) { v.push_back(f); }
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
                CHECK(changed <= 1 && (changed == 1 || d0.v[static_cast<size_t>(i)] == d1.v[static_cast<size_t>(i)] || false), "PICO D5: %s writes %d fields", c->name, changed);
                CHECK(changed == 1 || c->def == c->max, "PICO D5: %s (byte %d) changes no field", c->name, i);
            }
        }
        if (peak(ref) < 1e-4f) {
            std::printf("  silent here (needs the user's own files): sound checks skipped; structure checked\n");
            continue;
        }
        if (std::getenv("TW_DBG")) std::printf("  ref peak %.4f\n", peak(ref));
        int silent = 0, excused = 0;
        for (int i = 0; i < big->controlCount; ++i) {
            const BigControl& c = big->controls[i];
            bool changed = false;
            for (int val : {c.min, c.max, (c.min + c.max) / 2}) {
                SynthParams p = base;
                std::vector<uint8_t> e = baseExt;
                big_set(c, p, e, val);
                if (differs(ref, render(model, p, e))) { changed = true; break; }
            }
            // A slow envelope stage or a release is reached only later: the same sweep over 4 s.
            for (int val : {c.min, c.max}) {
                if (changed) break;
                SynthParams p = base;
                std::vector<uint8_t> e = baseExt;
                big_set(c, p, e, val);
                changed = differs(render(model, base, baseExt, 192000), render(model, p, e, 192000));
            }
            if (false) { SynthParams p = base; std::vector<uint8_t> e = baseExt; big_set(c, p, e, c.max); std::printf("  dbg %s slot %d ext %d min %d max %d p=%d peak %.4f vs %.4f\n", c.name, c.slot, c.ext, c.min, c.max, c.slot >= 0 ? p[c.slot] : -9, peak(render(model, p, e)), peak(ref)); }
            if (changed) continue;
            const char* why = reason(name, c);
            if (*why) ++excused;
            else { ++silent; std::printf("  NO CHANGE, no reason: %s / %s\n", c.group, c.name); }
        }
        CHECK(silent == 0, "%s: %d controls change nothing and have no reason", name, silent);
        std::printf("  %d controls change the sound, %d listed with a reason\n", big->controlCount - silent - excused, excused);
    }
    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
