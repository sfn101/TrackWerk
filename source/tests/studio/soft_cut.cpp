// Soft cut after a late block, and the 10 ms glide of live synth moves (specs/soft-cut-and-smoothing.md).
// Portable, no assert: CI runs it on Linux and Windows. Usage: ptsoft-cut-check <scratch folder>
#include "audio-engine.h"
#include "songcore/host.h"
#include "songcore/wav_writer.h"
#include "studio/synth.h"
#include "studio/synth_controls.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failures;
}

struct Rig {
    std::unique_ptr<AudioEngine> engine = std::make_unique<AudioEngine>();
    std::unique_ptr<songcore::SongcoreHost> host;
    Rig(const std::string& wav) {
        host = std::make_unique<songcore::SongcoreHost>(engine.get(), 48000);
        host->load_sample(1, wav);
        auto& inst = host->edit_project().instruments[1];
        inst.loopMode = "forward"; inst.loopStart = 0; inst.loopEnd = 255;
        host->push_instrument(1);
        host->preview_instrument(1);
    }
};

// 8 blocks of 512 frames; `lateAt` >= 0 reports a dropout just before that block.
std::vector<float> run(Rig& r, int lateAt) {
    std::vector<float> out;
    float block[1024];
    for (int b = 0; b < 8; ++b) {
        if (b == lateAt) r.engine->noteLateBlock();
        r.engine->processLiveBlock(block, 512, 2, 48000);
        out.insert(out.end(), block, block + 1024);
    }
    return out;
}

void soft_cut(const std::string& wav) {
    Rig plain(wav), cut(wav);
    const auto a = run(plain, -1), b = run(cut, 4);
    const size_t at = 4 * 1024;
    check(std::equal(a.begin(), a.begin() + at, b.begin()), "before the late block the output is unchanged");
    float peak = 0;
    for (size_t i = at; i < at + 1024; ++i) peak = std::max(peak, std::fabs(a[i]));
    check(peak > 0.05f, "the test tone is sounding at the late block");
    bool ramp = true, same = true;
    for (int i = 0; i < 64; ++i)
        for (int ch = 0; ch < 2; ++ch) {
            const size_t k = at + size_t(i) * 2 + size_t(ch);
            if (std::fabs(b[k] - a[k] * float(i + 1) / 64.f) > 1e-6f) ramp = false;
        }
    for (size_t k = at + 128; k < a.size(); ++k) if (a[k] != b[k]) same = false;
    check(ramp, "the late block fades in over 64 frames from silence");
    check(same, "from frame 64 on, and in every later block, the output is bit-identical");
    float step = 0, plainStep = 0;
    for (size_t i = at + 2; i < at + 128; i += 2) {
        step = std::max(step, std::fabs(b[i] - b[i - 2]));
        plainStep = std::max(plainStep, std::fabs(a[i] - a[i - 2]));
    }
    check(std::fabs(b[at]) <= std::fabs(a[at]) / 64.f + 1e-6f && step <= plainStep + 1e-6f,
          "no jump: the first frame is 1/64 of full and no step is larger than the tone's own");
    check(run(plain, -1).size() == 8192, "no late block, no fade (the plain rig keeps running)");
}

int first_slot(int model, bool continuous) {
    for (int c = 0; c < studio::synth_control_count(model); ++c) {
        const auto k = studio::synth_control(model, c);
        if (k.slot >= 0 && (studio::synth_control_kind(model, c) == studio::ControlKind::CONTINUOUS) == continuous) return k.slot;
    }
    return -1;
}

// Renders `n` samples; returns the largest per-sample change of the played value and notes the first sample it equals `goal`.
template <class Read>
float watch(studio::Synth& s, int n, float goal, Read read, int& arrived) {
    float prev = read(), step = 0;
    arrived = -1;
    for (int i = 0; i < n; ++i) {
        s.next(220.f, 48000.f);
        const float v = read();
        step = std::max(step, std::fabs(v - prev));
        if (arrived < 0 && v == goal) arrived = i;
        prev = v;
    }
    return step;
}

void glide() {
    using namespace studio;
    const int model = 0;
    const int code0 = custom_code(model, 20, 64, 64), code1 = custom_code(model, 100, 64, 64);
    const int knob = first_slot(model, true);
    check(knob >= 0, "model 0 has a continuous knob");
    SynthParams p0 = default_synth_params(), p1 = p0;
    p0[size_t(knob)] = 40; p1[size_t(knob)] = 200;

    Synth s; s.start(code0); s.update(code0, p0, true);
    check(!s.gliding(), "the first update after start() jumps (a new note never glides)");
    for (int i = 0; i < 2000; ++i) s.next(220.f, 48000.f);
    s.update(code0, p0, true);
    check(!s.gliding(), "idle when still: the same values glide nothing");

    // Knob and macro together, 160 steps and 40 steps in 480 samples.
    s.update(code1, p1, true);
    check(s.gliding() && s.played_param(knob) == 40 && s.played_macro(0) == 10, "a live move starts a glide from the old values");
    int at = -1;
    float stepK = watch(s, 700, 200.f, [&] { return float(s.played_param(knob)); }, at);
    check(at >= 0 && s.played_param(knob) == 200, "the knob reaches its target exactly");
    check(at >= 420 && at <= 520, "and takes about 10 ms (arrived at sample " + std::to_string(at) + ")");
    check(stepK <= std::ceil(160.f / 20.f) + 1.f, "no knob step larger than the ramp allows (" + std::to_string(stepK) + ")");
    check(!s.gliding() && s.played_macro(0) == 50.f, "the macro reaches its target exactly and the glide goes idle");
    for (int i = 0; i < 100; ++i) s.next(220.f, 48000.f);
    check(s.played_param(knob) == 200 && !s.gliding(), "idle after arriving: nothing moves");

    // A macro on its own, watched sample by sample.
    Synth m; m.start(code0); m.update(code0, p0, true); for (int i = 0; i < 500; ++i) m.next(220.f, 48000.f);
    m.update(code1, p0, true);
    float stepM = watch(m, 700, 50.f, [&] { return m.played_macro(0); }, at);
    check(at >= 0 && stepM <= std::ceil(40.f / 20.f) + 1.f, "a macro glides in steps no larger than the ramp allows (" + std::to_string(stepM) + ")");

    // The same move as a song/preset value jumps.
    Synth j; j.start(code0); j.update(code0, p0); for (int i = 0; i < 500; ++i) j.next(220.f, 48000.f);
    j.update(code1, p1, false);
    check(!j.gliding() && j.played_param(knob) == 200 && j.played_macro(0) == 50.f, "without the live flag the values jump at once");

    // A control that steps or rebuilds jumps even on a live move, beside a knob that glides.
    for (int mo = 0; mo < model_count(); ++mo) {
        const int list = first_slot(mo, false), cont = first_slot(mo, true);
        if (list < 0 || cont < 0 || list == cont) continue;
        const int c = custom_code(mo, 64, 64, 64);
        SynthParams q0 = default_synth_params(), q1 = q0;
        q1[size_t(list)] = 255; q1[size_t(cont)] = 255; q0[size_t(list)] = 0; q0[size_t(cont)] = 0;
        Synth t; t.start(c); t.update(c, q0, true); for (int i = 0; i < 300; ++i) t.next(220.f, 48000.f);
        t.update(c, q1, true);
        check(t.played_param(list) == 255 && t.gliding() && t.played_param(cont) == 0,
              std::string("a list/switch control jumps while a knob glides (") + model_name(mo) + ")");
        break;
    }
}
}  // namespace

int main(int argc, char** argv) {
    const std::filesystem::path dir = argc > 1 ? argv[1] : "ptsoft-cut-check";
    std::filesystem::create_directories(dir);
    const auto wav = (dir / "tone.wav").string();
    std::vector<float> tone(4800);
    for (size_t i = 0; i < tone.size(); ++i) tone[i] = 0.6f * std::sin(0.05f * float(i)) + 0.2f * std::sin(0.31f * float(i));
    check(songcore::write_wav(wav, tone, tone, 48000, {}, 2), "wrote the test tone");
    soft_cut(wav);
    glide();
    std::printf("%s\n", failures ? "FAILED" : "all ok");
    return failures ? 1 : 0;
}
