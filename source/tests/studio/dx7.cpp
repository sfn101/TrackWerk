// DX7 (Studio folder synth 129, studio/synths/dx7/): factory voices render non-silent, finite audio; a voice the
// instrument keeps plays exactly as the same factory voice; damaged voice bytes and out-of-range Bank/Voice
// values stay finite; the song keeps the voice through save and load; FM SYSEX still plays. Portable, no
// assert: CI runs it on Linux and Windows. Usage: ptdx7-check [output folder, unused]
#include "songcore/model.h"
#include "songcore/project_io.h"
#include "studio/dx7_factory.h"
#include "studio/folder_synth.h"
#include "studio/fm_sysex.h"
#include "studio/synth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace studio;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failures;
}

constexpr float kRate = 48000.f;

std::vector<float> render(int code, const SynthParams& params, const uint8_t* voice, float hz, int frames) {
    Synth s;
    s.start(code);
    s.set_fm_voice(voice);
    s.update(code, params);
    std::vector<float> out(static_cast<size_t>(frames));
    for (auto& v : out) v = s.next(hz, kRate);
    return out;
}
struct Stats { bool finite = true; double rms = 0, peak = 0; };
Stats stats(const std::vector<float>& x) {
    Stats st;
    double sum = 0;
    for (float v : x) {
        if (!std::isfinite(v)) st.finite = false;
        sum += double(v) * v;
        st.peak = std::max(st.peak, double(std::fabs(v)));
    }
    st.rms = std::sqrt(sum / double(x.empty() ? 1 : x.size()));
    return st;
}
uint32_t fnv(const std::vector<float>& x) {
    uint32_t h = 2166136261u;
    for (float v : x) {
        uint32_t b;
        std::memcpy(&b, &v, 4);
        for (int i = 0; i < 4; ++i) h = (h ^ ((b >> (8 * i)) & 255u)) * 16777619u;
    }
    return h;
}
SynthParams bank_voice(int bank, int voice) {
    SynthParams p = default_synth_params();
    p[fm_bank_param(kDx7Model)] = fm_index_value(bank);
    p[fm_voice_param(kDx7Model)] = fm_index_value(voice);
    return p;
}
}  // namespace

int main() {
    // The model: a built folder synth with the number registry.txt gave it, three macros; Bank, Voice, Engine and Glide shown (batch 11).
    const FolderSynthInfo* f = folder_synth(kDx7Model);
    check(f != nullptr && std::string(model_name(kDx7Model)) == "DX7", "folder synth 129 is DX7");
    if (!f) { std::printf("%d failure(s)\n", failures); return 1; }
    check(macro_count(kDx7Model) == 3 && std::string(macro_name(kDx7Model, 0)) == "Brightness" &&
              synth_param_count(kDx7Model) == 4 && !synth_needs_strike(kDx7Model),
          "three macros, four shown knobs (Bank, Voice, Engine, Glide), held (not struck)");
    check(fm_factory_banks(kDx7Model) == kDx7FactoryBanks && fm_factory_banks(kFmSysexModel) == kFmFactoryBanks &&
              fm_bank_param(kFmSysexModel) == kFmBankParam && fm_voice_param(kFmSysexModel) == kFmVoiceParam,
          "FM SYSEX keeps its three built-in banks and its parameter slots");
    {
        fm_sysex::PackedVoice pv{};
        dx7_factory_voice(0, 10, pv.data());
        check(fm_sysex::voice_name(pv) == "E.PIANO 1", "ROM1A voice 11 is E.PIANO 1");
        const auto named = fm_preset_voice(kDx7Model, 0);
        check(named[0] == 0 && named[1] == 10, "named sound 1 is ROM1A E.PIANO 1");
    }

    // Factory voices: one second at A3 each, non-silent and finite.
    const int custom = custom_code(kDx7Model, 128, 128, 200);
    const int picks[][2] = {{0, 10}, {0, 0}, {0, 14}, {0, 25}, {1, 0}, {3, 22}, {6, 13}, {7, 31}};
    double epianoRms = 0;
    for (const auto& pick : picks) {
        const Stats st = stats(render(custom, bank_voice(pick[0], pick[1]), nullptr, 220.f, 48000));
        if (pick[0] == 0 && pick[1] == 10) epianoRms = st.rms;
        char what[160];
        std::snprintf(what, sizeof(what), "%s voice %d renders (rms %.4f, peak %.3f)", dx7_factory_bank_name(pick[0]),
                      pick[1] + 1, st.rms, st.peak);
        check(st.finite && st.rms > 1e-3 && st.peak <= 2.0, what);
    }
    // Every named sound, through its preset code.
    for (int v = 0; v < f->presetCount; ++v) {
        const Stats st = stats(render(preset_code(kDx7Model, v), default_synth_params(), nullptr, 220.f, 24000));
        check(st.finite && st.rms > 1e-3, std::string("named sound ") + f->presets[v].name + " renders");
    }

    // A voice the instrument keeps plays bit for bit as the same factory voice chosen by Bank and Voice.
    {
        uint8_t v[128];
        dx7_factory_voice(2, 5, v);
        const auto kept = render(custom, bank_voice(9, 0), v, 220.f, 24000);
        const auto factory = render(custom, bank_voice(2, 5), nullptr, 220.f, 24000);
        check(kept == factory, "a kept voice plays exactly as the factory voice it copies");
    }
    // Damaged bytes (every bit set) and out-of-range values: finite, no crash.
    {
        uint8_t junk[128];
        std::memset(junk, 0xFF, sizeof(junk));
        const Stats a = stats(render(custom, default_synth_params(), junk, 220.f, 24000));
        SynthParams wild = default_synth_params();
        wild[0] = 255;
        wild[1] = 255;
        const Stats b = stats(render(custom, wild, nullptr, 8.f, 24000));
        const Stats c = stats(render(custom, bank_voice(0, 0), nullptr, 12000.f, 24000));
        check(a.finite && b.finite && c.finite && a.peak <= 2.0 && b.peak <= 2.0 && c.peak <= 2.0,
              "damaged voice bytes and extreme values stay finite");
    }
    // Brightness changes the sound.
    {
        const auto mid = render(custom, bank_voice(0, 10), nullptr, 220.f, 24000);
        const auto bright = render(custom_code(kDx7Model, 255, 128, 200), bank_voice(0, 10), nullptr, 220.f, 24000);
        check(mid != bright, "Brightness changes the sound");
    }

    // The song keeps the voice: an instrument with DX7 and a kept voice, saved and loaded.
    {
        songcore::Project p = songcore::make_default_project();
        auto& ins = p.instruments[3];
        ins.sampleFilePath = custom_uri(kDx7Model, 128, 128, 200);
        ins.studioSynthParams = bank_voice(8, 4);
        std::array<uint8_t, 128> v{};
        dx7_factory_voice(4, 7, v.data());
        ins.fmVoice = v;
        const std::string text = songcore::serialize_project(p);
        const auto j = songcore::json::parse(text, nullptr, false);
        bool same = false;
        if (!j.is_discarded()) {
            const songcore::Project back = songcore::parse_project(j);
            same = back.instruments.size() > 3 && back.instruments[3].fmVoice && *back.instruments[3].fmVoice == v &&
                   back.instruments[3].sampleFilePath == ins.sampleFilePath &&
                   back.instruments[3].studioSynthParams[0] == ins.studioSynthParams[0] &&
                   uri_code(back.instruments[3].sampleFilePath->c_str()) == custom;
        }
        check(same, "save and load keep DX7, its Bank/Voice and the kept voice");
    }

    // FM SYSEX still plays; its hash is printed to compare builds by hand.
    {
        const auto fm = render(preset_code(kFmSysexModel, 1), default_synth_params(), nullptr, 220.f, 48000);
        const Stats st = stats(fm);
        std::printf("FM SYSEX Electric Piano: rms %.4f hash %08x; DX7 E.PIANO 1 rms %.4f\n", st.rms, fnv(fm), epianoRms);
        check(st.finite && st.rms > 1e-3, "FM SYSEX renders");
    }

    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
