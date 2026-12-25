// Scale tuning, exact chords and SMOOTH (specs/maqam-microtones.md, specs/chord-editor.md): every sound source plays
// the scale's cents by measured pitch, a chord keeps its shape, MIDI bends, files. `data <folder>` measures
// the synths with the files in that data folder (tapes, ROMs), `only <synth> [<folder>]` one synth in detail.
#include "audio-engine.h"
#include "songcore/chords.h"
#include "songcore/effects.h"
#include "songcore/host.h"
#include "songcore/scale_bank.h"
#include "songcore/scales.h"
#include "studio/folder_synth.h"
#include "studio/synths/clavinet/synth.h"
#include "stmlib/utils/random.h"
#include "studio/synth_groups.h"
#include "ui/button_mapper.h"
#include "ui/input_dispatcher.h"
#include "ui/scale_io.h"
#include "ui/std_filesystem.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace studio;
using songcore::Note;

namespace {
constexpr int kRate = 48000;
constexpr double kPi = 3.14159265358979;
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
    failures += !ok;
}
std::string num(double v) {
    char t[32];
    std::snprintf(t, sizeof t, "%.1f", v);
    return t;
}

using Setup = std::function<void(songcore::SongcoreHost&)>;

// Phrase 0 on track 1 at 60 BPM (a row is a quarter of a second), left channel.
std::vector<float> render(const Setup& setup, float seconds, bool poly = true) {
    stmlib::Random::Seed(0x21);   // the Mutable engines share one, so every render hears the same noise
    const auto engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), kRate};
    host.new_project();
    auto& p = host.edit_project();
    p.tempo = 60;
    p.tracks[0].chainRefs = {0};
    p.chains[0].phraseRefs[0] = 0;
    p.phrases[0].steps[0].note = Note{0, 4};
    p.phrases[0].steps[0].instrument = 0;
    setup(host);
    host.push_params();
    engine->setVoiceMode(poly);
    host.sequencer().seed_rng(1);
    host.play_song(0);
    std::vector<float> out;
    float buf[512];
    for (int b = 0; b < int(seconds * kRate / 256); ++b) {
        host.poll();
        engine->renderOffline(256, buf, kRate);
        for (int i = 0; i < 256; ++i) out.push_back(buf[i * 2]);
    }
    return out;
}

// ── Pitch, from the whole spectrum: how far one sound's partials lie from another's ──
constexpr int kFft = 1 << 16;
constexpr int kLow = 60, kCents = 8400;   // seven octaves from 60 Hz
std::vector<double> spectrum(const std::vector<float>& x) {
    std::vector<std::complex<double>> a(kFft);
    const size_t n = std::min(x.size(), size_t(kFft));
    for (size_t i = 0; i < n; ++i) a[i] = x[i] * (.5 - .5 * std::cos(2 * kPi * i / n));
    for (int i = 1, j = 0; i < kFft; ++i) {
        int bit = kFft >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (int len = 2; len <= kFft; len <<= 1) {
        const auto w = std::polar(1., -2 * kPi / len);
        for (int i = 0; i < kFft; i += len) {
            std::complex<double> t = 1;
            for (int k = 0; k < len / 2; ++k, t *= w) {
                const auto u = a[i + k], v = a[i + k + len / 2] * t;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
            }
        }
    }
    std::vector<double> out(kCents);
    for (int c = 0; c < kCents; ++c) {
        const double bin = kLow * std::exp2(c / 1200.) * kFft / kRate;
        const int i = int(bin);
        out[c] = std::sqrt(std::abs(a[i]) * (1 - (bin - i)) + std::abs(a[i + 1]) * (bin - i));
    }
    return out;
}
double shift(const std::vector<double>& from, const std::vector<double>& to) {
    constexpr int kMost = 200;
    double score[2 * kMost + 1] = {};
    int best = 0;
    for (int s = -kMost; s <= kMost; ++s) {
        double& v = score[s + kMost];
        for (int c = kMost; c < kCents - kMost; ++c) v += from[c] * to[c + s];
        if (v > score[best]) best = s + kMost;
    }
    if (best == 0 || best == 2 * kMost) return best - kMost;
    const double a = score[best - 1], b = score[best], c = score[best + 1];
    return best - kMost + .5 * (a - c) / (a - 2 * b + c);
}

// The strongest frequency near `semis` above `root`, in semitones above it, and how strong.
struct Peak { double semis, level; };
Peak peak(const float* x, size_t n, double root, double semis) {
    Peak best{semis, 0};
    for (double cents = -24; cents <= 24; cents += 1) {
        const double w = 2 * kPi * root * std::exp2((semis + cents / 100) / 12) / kRate;
        const std::complex<double> turn = std::polar(1., w), fade = std::polar(1., 2 * kPi / n);
        std::complex<double> sum = 0, t = 1, f = 1;
        for (size_t i = 0; i < n; ++i, t *= turn, f *= fade) sum += double(x[i]) * (.5 - .5 * f.real()) * t;
        if (std::abs(sum) / n > best.level) best = {semis + cents / 100, std::abs(sum) / n};
    }
    return best;
}
// `want` all there, `not_` at a tenth of them at most. The root's frequency: a C-4. A synth's own detuning (P CHORD's
// voices lie 7 cents apart, DCO POLY has a chorus) is not an error, so with `plain`, the same sound untuned, each note
// is held to within 2 cents of `want` from its own untuned pitch (the whole semitone above), else from `want` itself.
void sounds(const std::string& what, const std::vector<float>& x, double root, const std::vector<double>& want,
            const std::vector<double>& not_, const std::vector<float>* plain = nullptr, double from = .1, double to = 1.3) {
    const size_t at = size_t(from * kRate), n = size_t((to - from) * kRate);
    double least = 1e9, stray = 0;
    bool ok = true;
    std::string said;
    for (double w : want) {
        const Peak p = peak(x.data() + at, n, root, w);
        const double own = plain ? peak(plain->data() + at, n, root, std::ceil(w)).semis - std::ceil(w) : 0;
        said += " " + num(p.semis * 100) + (plain ? " (" + num(own * 100) + ")" : "");
        least = std::min(least, p.level);
        ok &= std::fabs(p.semis - own - w) <= .02 && std::fabs(own) <= .1;
    }
    for (double w : not_) stray = std::max(stray, peak(x.data() + at, n, root, w).level);
    check(ok && least > 1e-5 && stray < .1 * least, what + ":" + said + " cents (others at " + num(100 * stray / least) + " %)");
}

void tune(songcore::Project& p, int degree, int cents) { p.scales[0].offset[size_t(degree)] = cents; }
void rast(songcore::Project& p) { tune(p, 4, -50); tune(p, 11, -50); }
void major(songcore::Project& p, int row = 0) {
    p.chords[0x20].notes = {0, 4, 7};
    p.phrases[0].steps[size_t(row)].fx1Type = songcore::FX_CH3;
    p.phrases[0].steps[size_t(row)].fx1Value = 0;
}

int model_named(const std::string& name) {
    for (int m = 0; m < model_count(); ++m) if (name == model_name(m)) return m;
    for (int i = 0; i < folder_built_count(); ++i) if (name == model_name(folder_built_model(i))) return folder_built_model(i);
    check(false, "no synth is called " + name);
    return 0;
}
Setup synth(int model) {
    const int preset = std::strcmp(model_name(model), "SHAKERS") ? 0 : 15;   // Tuned Bamboo: the others ignore the note
    return [=](songcore::SongcoreHost& h) { h.load_sample(0, uri(preset_code(model, preset))); };
}

// A note, the same with -50 cents on its degree, and the note a semitone down as the ruler: a synth whose ruler does
// not read -100 has no pitch to measure.
int measured = 0;
void every_synth(const char* only) {
    std::vector<int> all;
    for (int m = 0; m < model_count(); ++m) all.push_back(m);
    for (int i = 0; i < folder_built_count(); ++i) all.push_back(folder_built_model(i));
    std::string exact, missing;
    for (int m : all) {
        if (only && std::strcmp(only, model_name(m))) continue;
        std::fprintf(stderr, "%s, ", model_name(m));   // where it was, if it is stopped
        if (const char* why = folder_missing(m)) { missing += std::string(" / ") + model_name(m) + ": " + why; continue; }
        const auto raw = [&](int semis, int cents) {
            return render([&](songcore::SongcoreHost& h) {
                synth(m)(h);
                auto& p = h.edit_project();
                p.phrases[0].steps[0].note = Note{(9 + semis) % 12, 4};
                tune(p, 9, cents);
            }, 1.4f, false);
        };
        const auto play = [&](int semis, int cents) { return spectrum(raw(semis, cents)); };
        const auto plain = play(0, 0);
        const double ruler = shift(plain, play(-1, 0)), got = shift(plain, play(0, -50));
        if (only) {
            std::printf("%s: a semitone down %.1f, tuned", model_name(m), ruler);
            for (int c : {-10, -25, -50, -75, -100, 50}) std::printf("  %d: %.1f", c, shift(plain, play(0, c)));
            std::printf("\n");
        }
        const std::string name = model_name(m);
        // Braids holds this noise's clock to whole samples, 63 cents apart at A-4, to keep it clean.
        if (name == "B CLOCKED NOISE") continue;
        // These chips' own pitch steps are 7 cents apart at A-4: the nearest one is within half a step at each end.
        const bool steps = name == "NES" || name == "AY-3-8910" || name == "SN76489";
        if (std::fabs(ruler + 100) > 3 || std::fabs(got + 50) > (steps ? 7 : 2)) {
            // Noise, grains and the like, too unsteady to read: -100 cents must be the very sound of the semitone down,
            // and -50 neither that nor the note itself.
            const auto down = raw(-1, 0), note = raw(0, 0), half = raw(0, -50), full = raw(0, -100);
            const auto apart = [&](const std::vector<float>& a, const std::vector<float>& b) {
                float most = 0, loud = 1e-4f;
                for (size_t i = 0; i < a.size(); ++i) loud = std::max(loud, std::fabs(a[i])), most = std::max(most, std::fabs(a[i] - b[i]));
                return most / loud;
            };
            if (apart(down, full) < .01f && apart(half, note) > .01f && apart(half, down) > .01f) { exact += std::string(" / ") + model_name(m); continue; }
            check(false, name + ": -50 cents plays " + num(got) + ", a semitone down " + num(ruler));
            continue;
        }
        ++measured;
    }
    check(measured > 0 || only, std::to_string(measured) + " of " + std::to_string(all.size()) + " synths follow a quarter tone within 2 cents");
    std::printf("too unsteady to read, but -100 cents is the semitone down to 1 %% and -50 lies between:%s\n", exact.c_str());
    std::printf("no file here, not measured:%s\n", missing.c_str());
}

struct Notes : songcore::IMidiConsumer {
    std::vector<songcore::Event> events;
    void consume(const songcore::Event& e) override { if (e.type == songcore::EV_NOTE_ON) events.push_back(e); }
    void on_play(const std::string&, const std::string&, int64_t, int, int) override {}
    void on_stop() override {}
};
struct Port : songcore::IMidiOut {
    std::vector<std::vector<uint8_t>> sent;
    int device_count() override { return 1; }
    std::string device_name(int) override { return "TEST"; }
    bool open(int) override { return true; }
    void close() override {}
    bool is_open() const override { return true; }
    void send(const uint8_t* d, int n) override { sent.emplace_back(d, d + n); }
    // The wheel each channel stands at when a note goes on, in cents at the default 2 semitones.
    std::string notes() const {
        double wheel[16] = {};
        std::string out;
        for (const auto& m : sent) {
            const int ch = m[0] & 15;
            if ((m[0] & 0xF0) == 0xE0) wheel[ch] = ((m[1] | m[2] << 7) - 8192) * 200. / 8192;
            if ((m[0] & 0xF0) == 0x90 && m[2]) out += std::to_string(ch + 1) + ":" + std::to_string(m[1]) + std::string(wheel[ch] < 0 ? "" : "+") + num(wheel[ch]) + " ";
        }
        return out;
    }
};
std::string midi(int channels, bool chord) {
    songcore::SongcoreHost host{nullptr, kRate};
    Port port;
    host.new_project();
    auto& p = host.edit_project();
    p.tracks[0].chainRefs = {0};
    p.chains[0].phraseRefs[0] = 0;
    p.instruments[0].instrumentType = songcore::InstrumentType::EXTERNAL;
    p.instruments[0].midiBendRange = 2;
    p.instruments[0].midiChordChannels = channels;
    auto& s = p.phrases[0].steps[0];
    s.instrument = 0;
    s.note = Note{chord ? 0 : 4, 4};
    rast(p);
    if (chord) major(p);
    host.push_params();
    host.set_midi_out(&port);
    host.schedule_song_range(0, 0, nullptr);
    host.midi_out().pump(kRate / 100);
    std::string out = port.notes();
    host.set_midi_out(nullptr);
    return out;
}

// SMOOTH as it is pressed: A held and up on the command opens the helper, B asks for it.
void smooth_button(bool above) {
    using namespace pt::ui;
    auto engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), kRate};
    AppState s;
    StdFileSystem fs(std::filesystem::temp_directory_path().string());   // nothing is saved here
    InputDispatcher dispatch(s, host, fs);
    host.new_project();
    auto& p = host.edit_project();
    s.project = &p;
    s.currentScreen = ScreenType::PHRASE;
    s.cursorRow = 4;
    s.cursorColumn = 4;
    p.chords[0x20].notes = {0, 4, 7};
    auto& from = p.phrases[0].steps[0];
    auto& to = p.phrases[0].steps[4];
    from.note = Note{0, 4};
    to.note = Note{5, 4};
    from.instrument = to.instrument = 0;
    if (above) from.fx1Type = songcore::FX_CH3;
    to.fx1Type = songcore::FX_CH3;
    to.fx1Value = 0x05;
    MapperState mapper;
    uint64_t now = 1000;
    ButtonMods held{};
    const auto send = [&](Button b, ButtonAction a) {
        dispatch.set_now(static_cast<long long>(now += 400));
        handle_button(ButtonEvent{b, a, held}, dispatch, mapper, now);
    };
    held.a = true;
    send(Button::A, ButtonAction::PRESSED);
    send(Button::DPAD_UP, ButtonAction::PRESSED);
    send(Button::DPAD_UP, ButtonAction::RELEASED);
    const bool opened = s.fxHelper.isOpen && s.fxHelper.selected_effect_code() == songcore::FX_CH3;
    send(Button::B, ButtonAction::PRESSED);
    send(Button::B, ButtonAction::RELEASED);
    held.a = false;
    send(Button::A, ButtonAction::RELEASED);
    const int y = songcore::smooth_layout(songcore::chord_shape(p.chords[0x20]), 0, 60, songcore::chord_shape(p.chords[0x20]), 65);
    check(opened && !s.fxHelper.isOpen && to.fx1Type == songcore::FX_CH3 && to.fx1Value == (above ? y : 5) && from.fx1Value == 0,
          above ? "SMOOTH: B in the effect helper writes layout " + std::to_string(y) : std::string("SMOOTH: with no chord above it changes nothing"));
    if (!above) return;
    int notes[4];
    songcore::chord_notes(songcore::chord_shape(p.chords[0x20]), y, notes);
    check(notes[0] == -5 && notes[1] == 0 && notes[2] == 4, "SMOOTH: C E G goes to C F A (" + std::to_string(notes[0]) + " " + std::to_string(notes[1]) + " " + std::to_string(notes[2]) + ")");
}
}  // namespace

int main(int argc, char** argv) {
    {   // CLAVINET's bank ships with the app.
        std::ifstream in(PT_TREE "/content/clav.bank", std::ios::binary);
        const std::vector<std::uint8_t> bank((std::istreambuf_iterator<char>(in)), {});
        check(tw_synth_clavinet::set_bank(bank), "CLAVINET's bank loads");
    }
    const bool only = argc > 2 && !std::strcmp(argv[1], "only"), data = argc > 2 && !std::strcmp(argv[1], "data");
    if (data || (only && argc > 3)) { set_data_root(argv[only ? 3 : 2]); load_user_files(); }
    if (only || data) { every_synth(only ? argv[2] : nullptr); return failures != 0; }

    const auto dir = std::filesystem::temp_directory_path() / "ptscale-tuning-check";
    std::filesystem::create_directories(dir);
    // A sine three seconds long.
    const std::string wav = (dir / "sine.wav").string(), font = (dir / "tone.sf2").string();
    {
        std::vector<char> b;
        const auto put = [&](uint32_t v, int n) { for (int i = 0; i < n; ++i) b.push_back(char(v >> 8 * i)); };
        const auto tag = [&](const char* t) { b.insert(b.end(), t, t + 4); };
        const int frames = 3 * kRate;
        tag("RIFF"); put(36 + frames * 2, 4); tag("WAVE"); tag("fmt "); put(16, 4); put(1, 2); put(1, 2);
        put(kRate, 4); put(kRate * 2, 4); put(2, 2); put(16, 2); tag("data"); put(frames * 2, 4);
        for (int i = 0; i < frames; ++i) put(uint32_t(int(12000 * std::sin(2 * kPi * 440 * i / kRate))) & 0xFFFF, 2);
        std::ofstream(wav, std::ios::binary).write(b.data(), std::streamsize(b.size()));
        // The repo's sine font is a blip: its sample comes before its loop and release, which a reader then skips.
        // Here the sample is last, as the format has it, looped through a release of two seconds.
        std::ifstream in(std::filesystem::path(__FILE__).parent_path() / "fixtures/tone.sf2", std::ios::binary);
        std::vector<char> f((std::istreambuf_iterator<char>(in)), {});
        check(f.size() == 1020 && f[912] == 38, "the tone font is the one this check edits");
        if (failures) return 1;
        const uint8_t zone[16] = {54, 0, 1, 0, 34, 0, 0x20, 0xD1, 38, 0, 1200 & 255, 1200 >> 8, 53, 0, 0, 0};
        std::copy(zone, zone + 16, f.begin() + 900);
        std::ofstream(font, std::ios::binary).write(f.data(), std::streamsize(f.size()));
    }
    const Setup sample = [&](songcore::SongcoreHost& h) { if (!h.load_sample(0, wav)) check(false, "the sine loads"); };
    const Setup soundfont = [&](songcore::SongcoreHost& h) { if (!h.load_soundfont(0, font)) check(false, "the font loads"); };
    struct Source { const char* name; Setup load; };
    const std::vector<Source> sources = {{"sample", sample}, {"SoundFont", soundfont},
                                         {"DCO POLY", synth(model_named("DCO POLY"))}, {"P CHORD", synth(model_named("P CHORD"))}};
    const auto with = [](const Setup& a, const std::function<void(songcore::Project&)>& b) {
        return Setup([=](songcore::SongcoreHost& h) { a(h); b(h.edit_project()); });
    };
    for (const Source& src : sources) {
        const std::string name = src.name;
        const bool one = name == "P CHORD";   // its own chord engine; the plain note is a chord too
        const auto play = [&](const std::function<void(songcore::Project&)>& f, bool tuned) {
            return render(with(src.load, [&](auto& p) { if (tuned) rast(p); f(p); }), 1.4f);
        };
        // Where a C-4 sounds, from the source itself.
        double root = 0, most = 0;
        const auto plain = play([&](auto& p) { if (one) { major(p); p.chords[0x20].notes = {0}; } }, false);
        const auto all = spectrum(plain);
        const double strongest = kLow * std::exp2((std::max_element(all.begin(), all.end()) - all.begin()) / 1200.);
        for (double hz : {130.8128, 261.6256, 440., 523.2511, strongest}) {
            const Peak at = peak(plain.data() + 4800, 57600, hz, 0);
            if (at.level > most) { most = at.level; root = hz * std::exp2(at.semis / 12); }
        }
        check(most > 1e-4, name + ": a C-4 is at " + num(root) + " Hz");
        if (most <= 1e-4) continue;
        const auto tuned = [&](const char* what, const std::function<void(songcore::Project&)>& f, const std::vector<double>& want,
                               const std::vector<double>& not_, double from = .1, double to = 1.3) {
            const auto flat = play(f, false);
            sounds(name + ": " + what, play(f, true), root, want, not_, &flat, from, to);
        };
        tuned("MAJOR on C in Rast", [](auto& p) { major(p); }, {0, 3.5, 7}, {4, 3});
        tuned("MAJOR on D in C major is D F# A", [](auto& p) {
            p.scales[0].enabled = {1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1};
            p.phrases[0].steps[0].note = Note{2, 4};
            major(p);
        }, {2, 6, 9}, {5});
        if (one) continue;
        tuned("a table's +4 lands on the tuned E", [](auto& p) {
            p.instruments[0].tableId = 0;
            for (auto& r : p.tables[0].rows) r.transpose = 4;
        }, {3.5}, {4, 0});
        tuned("CHD on a table", [](auto& p) {
            p.instruments[0].tableId = 0;
            p.instruments[0].tableTicRate = 0;   // a table's CHD plays in a column that steps per note
            p.chords[0x20].notes = {0, 4, 7};
            for (auto& r : p.tables[0].rows) r.fx1Type = songcore::FX_CH3;
        }, {0, 3.5, 7}, {4});
        tuned("TRANSPOSE off is not tuned", [](auto& p) {
            p.phrases[0].steps[0].note = Note{4, 4};
            p.instruments[0].transposeEnabled = false;
        }, {4}, {3.5});
        if (name != "SoundFont") continue;
        // The E is let go and dies away; its tail is still a quarter tone flat.
        tuned("a release tail keeps its tuning", [](auto& p) {
            p.phrases[0].steps[0].note = Note{4, 4};
            p.phrases[0].steps[1].note = Note::OFF();
        }, {3.5}, {4}, .4, 1.0);
    }

    // A chord engine under a table that moves up while it sounds: the interval sizes change with the tuning.
    for (const char* name : {"P CHORD", "P STRING MACHINE", "B WAVE PARAPHONIC", "E CHORD"}) {
        const auto moved = [&](bool held, bool tuned) {
            return render(with(synth(model_named(name)), [&](auto& p) {
                if (tuned) rast(p);
                major(p);
                p.instruments[0].tableId = 0;
                p.instruments[0].tableTicRate = 12;
                for (auto& r : p.tables[0].rows) r.transpose = 4;
                if (held) p.tables[0].rows[0].transpose = 0;
            }), 1.4f);
        };
        const auto flat = moved(true, false);
        sounds(std::string(name) + ": a table moves C E G up to E G# B", moved(true, true), 261.6256, {3.5, 8, 10.5}, {}, &flat, .4, 1.3);
    }

    {   // The events: every pitch class, the key worked in, switched-off degrees too.
        songcore::SongcoreHost host{nullptr, kRate};
        Notes heard;
        host.new_project();
        auto& p = host.edit_project();
        p.tracks[0].chainRefs = {0};
        p.chains[0].phraseRefs[0] = 0;
        p.phrases[0].steps[0].note = Note{2, 4};
        p.phrases[0].steps[0].instrument = 0;
        p.scaleKey = 2;
        tune(p, 1, 30);
        p.scales[0].enabled[1] = 0;
        host.push_params();
        host.router().add_consumer(&heard);
        host.schedule_song_range(0, 0, nullptr);
        check(!heard.events.empty() && heard.events[0].noteOn.tune[3] == 30 && heard.events[0].noteOn.tune[1] == 0, "key D, second degree +30: it is D#, on or off");
    }

    const std::string note = midi(1, false), shared = midi(1, true), spread = midi(4, true);
    check(note == "1:64-50.0 ", "MIDI: one E, bent (" + note + ")");
    check(shared == "1:60+0.0 1:64+0.0 1:67+0.0 1:72+0.0 ", "MIDI: a chord on one channel takes its root's bend (" + shared + ")");
    check(spread == "1:60+0.0 2:64-50.0 3:67+0.0 4:72+0.0 ", "MIDI: a chord on its own channels (" + spread + ")");

    smooth_button(true);
    smooth_button(false);

    {   // Song and scale files, honest and hostile.
        auto p = songcore::make_default_project();
        p.scales[3].offset[4] = -50;
        p.instruments[2].midiChordChannels = 4;
        const std::string text = songcore::serialize_project(p);
        const auto back = songcore::parse_project(songcore::json::parse(text));
        check(back.scales[3].offset[4] == -50 && back.instruments[2].midiChordChannels == 4 && songcore::serialize_project(back) == text, "a song keeps its tuning and CHORD CHANNELS");
        auto j = songcore::json::parse(text);
        j["scales"][3]["offset"] = {2000000000, -2000000000, 5};
        j["instruments"][2]["midiChordChannels"] = 99;
        const auto bad = songcore::parse_project(j);
        bool in = bad.scales[3].offset.size() == 12;
        for (int c : bad.scales[3].offset) in &= std::abs(c) <= songcore::SCALE_TUNE_MAX;
        check(in && bad.instruments[2].midiChordChannels == 4, "a song with wild tuning is pulled into range");
        songcore::Scale s = p.scales[3], got;
        const bool read = pt::ui::parse_scale_text(pt::ui::serialize_scale(s), got);
        check(read && got.offset == s.offset, "a scale file keeps its tuning");
    }

    every_synth(nullptr);
    std::filesystem::remove_all(dir);
    return failures != 0;
}
