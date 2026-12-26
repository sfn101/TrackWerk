// ptloudness-check: the MIXER's LUFS and true peak (specs/loudness-meter.md) on generated signals: the EBU Tech 3341
// sine, a peak between two samples, the gate, a play through the engine, and the export's numbers against its WAV.
#include "audio-engine.h"
#include "songcore/host.h"
#include "songcore/loudness.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {
int failures = 0;
void check(bool ok, const char* what, double got) {
    std::printf("%s  %s (%.2f)\n", ok ? "ok  " : "FAIL", what, got);
    failures += !ok;
}
constexpr double kPi = 3.14159265358979323846;

// `seconds` of a stereo sine at `dbfs` peak, fed to the meter in blocks.
void sine(songcore::LoudnessMeter& m, double rate, double hz, double dbfs, double seconds, double phase = 0) {
    const double amp = std::pow(10.0, dbfs / 20.0);
    float buf[512];
    const int total = int(rate * seconds);
    for (int at = 0; at < total;) {
        const int n = std::min(256, total - at);
        for (int i = 0; i < n; ++i) buf[i * 2] = buf[i * 2 + 1] = float(amp * std::sin(2 * kPi * hz * (at + i) / rate + phase));
        m.process(buf, n, 2);
        at += n;
    }
}
}  // namespace

int main() {
    songcore::LoudnessMeter m;
    for (const double rate : {44100.0, 48000.0}) {
        m.reset(rate);
        sine(m, rate, 1000, -23, 20);
        check(std::fabs(m.reading().integrated + 23) <= 0.1, "1 kHz at -23 dBFS: INT -23.0 LUFS", m.reading().integrated);
        check(std::fabs(m.reading().shortTerm + 23) <= 0.1, "1 kHz at -23 dBFS: ST -23.0 LUFS", m.reading().shortTerm);
        check(std::fabs(m.reading().truePeak + 23) <= 0.2, "1 kHz at -23 dBFS: TP -23.0 dBTP", m.reading().truePeak);
    }
    // EBU Tech 3341 test 3: the -36 dBFS ends are under the relative gate.
    m.reset(48000);
    sine(m, 48000, 1000, -36, 10);
    sine(m, 48000, 1000, -23, 60);
    sine(m, 48000, 1000, -36, 10);
    check(std::fabs(m.reading().integrated + 23) <= 0.1, "quiet ends are gated out", m.reading().integrated);
    // A quarter-rate sine at 45 degrees: every sample is 3 dB under the wave's peak.
    m.reset(48000);
    sine(m, 48000, 12000, -6, 1, kPi / 4);
    check(std::fabs(m.reading().truePeak + 6) <= 0.3, "inter-sample peak: TP -6, samples -9", m.reading().truePeak);

    // The engine: nothing before play, readings while it plays, held after stop, the export's numbers from its file.
    auto engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), 48000};
    const std::filesystem::path demos = std::filesystem::path(PT_TREE) / "content/Projects/Demos";
    if (!host.load_project_file((demos / "NIGHTBUS.twx").string(), demos.string())) { std::puts("FAIL  no demo"); return 1; }
    float buf[512];
    const auto run = [&](int blocks) {
        for (int b = 0; b < blocks; ++b) { host.poll(); engine->processLiveBlock(buf, 256, 2, 48000); }
    };
    run(400);
    check(engine->getLoudness().integrated <= songcore::kNoLoudness, "nothing before playback", engine->getLoudness().integrated);
    host.play_song(0);
    run(48000 * 8 / 256);
    const auto playing = engine->getLoudness();
    check(playing.integrated > -40 && playing.integrated < 0, "playing: INT reads", playing.integrated);
    host.stop();
    run(48000 / 256);
    check(engine->getLoudness().integrated == playing.integrated, "stopped: the value stays", engine->getLoudness().integrated);
    host.play_song(0);
    run(48000 * 1 / 256);
    check(engine->getLoudness().truePeak <= playing.truePeak, "playing again: TP starts over", engine->getLoudness().truePeak);
    host.stop();

    const std::string wav = (std::filesystem::temp_directory_path() / "ptloudness-check.wav").string();
    const songcore::RenderStats stats = host.render_song_to_wav(wav);
    std::vector<int16_t> pcm;
    uint32_t rate = 0;
    if (std::FILE* f = std::fopen(wav.c_str(), "rb")) {
        uint32_t head[11] = {};   // wav_writer's 44-byte header; the rate is at byte 24
        if (std::fread(head, 4, 11, f) == 11) rate = head[6];
        int16_t v[1024];
        for (size_t n; (n = std::fread(v, 2, 1024, f)) > 0;) pcm.insert(pcm.end(), v, v + n);
        std::fclose(f);
    }
    std::filesystem::remove(wav);
    std::vector<float> samples(pcm.size());
    for (size_t i = 0; i < pcm.size(); ++i) samples[i] = float(pcm[i]) / 32768.f;
    m.reset(rate);
    m.process(samples.data(), int(samples.size() / 2), 2);
    check(std::fabs(m.reading().integrated - stats.loudness.integrated) <= 0.1, "export INT equals its WAV", stats.loudness.integrated);
    check(std::fabs(m.reading().truePeak - stats.loudness.truePeak) <= 0.1, "export TP equals its WAV", stats.loudness.truePeak);
    // The cost on the audio thread, printed for the handheld question (no pass or fail).
    m.reset(48000);
    const auto t0 = std::chrono::steady_clock::now();
    sine(m, 48000, 997, -6, 60);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("meter: %.0f ms for 60 s of stereo at 48 kHz (%.2f %% of real time)\n", ms, ms / 600.0);
    std::printf("WAV: %u Hz, INT %.2f, TP %.2f\n", rate, m.reading().integrated, m.reading().truePeak);
    std::printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
