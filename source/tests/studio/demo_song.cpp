// demo-song: the demo songs, built in code and rendered to a WAV to listen to.
//   demo-song audition <pack folder> <note, e.g. A-1 or root>   measure every sound in a folder
//   demo-song song <new output directory>                       build, save .ptp, render mix + stems
// Sounds come from the factory pack.
#include "audio-engine.h"
#include "audio-decoders.h"
#include "songcore/effects.h"
#include "songcore/host.h"
#include "songcore/project_io.h"
#include "songcore/scale_bank.h"
#include "ui/sound_browser.h"
#include "ui/std_filesystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

#ifndef PT_TREE
#error "PT_TREE must name the source tree (for the factory presets)"
#endif

namespace fsys = std::filesystem;
using pt::ui::StdFileSystem;
using songcore::Note;
using songcore::Project;

namespace {

const std::string PACK = std::string(PT_TREE) + "/factory/Presets/Instruments/PocketStudio_MegaPack/";

struct Stats {
    double peakDb = -200, rmsDb = -200, decayMs = 0, zcrHz = 0, lowShare = 0;
};

double db(double x) { return x > 1e-12 ? 20 * std::log10(x) : -200; }

// `mono` at 48 kHz from the note's start.
Stats measure(const std::vector<float>& mono) {
    Stats s;
    double peak = 0;
    size_t peakAt = 0;
    for (size_t i = 0; i < mono.size(); ++i)
        if (std::fabs(mono[i]) > peak) { peak = std::fabs(mono[i]); peakAt = i; }
    s.peakDb = db(peak);
    const size_t n300 = std::min<size_t>(mono.size(), 48000 * 3 / 10);
    double sum = 0, low = 0, lp = 0;
    const double a = 1 - std::exp(-2 * 3.14159265 * 150.0 / 48000);
    for (size_t i = 0; i < n300; ++i) {
        sum += double(mono[i]) * mono[i];
        lp += a * (mono[i] - lp);
        low += lp * lp;
    }
    s.rmsDb = db(std::sqrt(sum / std::max<size_t>(1, n300)));
    s.lowShare = sum > 0 ? low / sum : 0;
    const size_t n200 = std::min<size_t>(mono.size(), 48000 / 5);
    int z = 0;
    for (size_t i = 1; i < n200; ++i) z += (mono[i - 1] < 0) != (mono[i] < 0);
    s.zcrHz = z / 2.0 / (n200 / 48000.0);
    // The 10 ms envelope falls 30 dB below the peak.
    const size_t win = 480;
    s.decayMs = mono.size() / 48.0;
    for (size_t i = peakAt; i + win < mono.size(); i += win) {
        double m = 0;
        for (size_t k = 0; k < win; ++k) m = std::max(m, double(std::fabs(mono[i + k])));
        if (db(m) < s.peakDb - 30) { s.decayMs = (i - peakAt) / 48.0; break; }
    }
    return s;
}

Note parse_note(const std::string& t) {
    static const char* names[] = {"C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"};
    for (int p = 0; p < 12; ++p)
        if (t.rfind(names[p], 0) == 0) return Note{p, std::stoi(t.substr(2))};
    return Note::EMPTY();
}

struct Rig {
    std::unique_ptr<AudioEngine> engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), 48000};
    Project& p() { return host.edit_project(); }
};

int audition(const std::string& folder, const std::string& noteText) {
    Rig r;
    std::vector<fsys::path> files;
    for (const auto& e : fsys::recursive_directory_iterator(PACK + folder))
        if (e.path().extension() == ".pti") files.push_back(e.path());
    std::sort(files.begin(), files.end());
    std::printf("%-44s %7s %7s %8s %7s %5s\n", "sound", "peak", "rms", "decay", "zcr", "low");
    for (const auto& f : files) {
        r.host.new_project();
        if (!r.host.load_instrument_preset(0, f.string())) { std::printf("%s: no load\n", f.filename().string().c_str()); continue; }
        Project& p = r.p();
        p.tempo = 60;   // one bar lasts 4 s: the note rings out before the loop comes round
        p.tracks[0].chainRefs = {0};
        p.chains[0].phraseRefs[0] = 0;
        auto& st = p.phrases[0].steps[0];
        st.note = noteText == "root" ? p.instruments[0].root : parse_note(noteText);
        st.instrument = 0;
        st.volume = 0x7F;
        r.host.play_song(0);
        std::vector<float> mono;
        float buf[1024];
        for (int b = 0; b < 140; ++b) {   // ~1.5 s
            r.host.poll();
            r.engine->processLiveBlock(buf, 512, 2, 48000);
            for (int i = 0; i < 512; ++i) mono.push_back(0.5f * (buf[2 * i] + buf[2 * i + 1]));
        }
        r.host.stop();
        float flush[1024];
        for (int b = 0; b < 40; ++b) r.engine->processLiveBlock(flush, 512, 2, 48000);
        const Stats s = measure(mono);
        std::printf("%-44s %7.1f %7.1f %8.0f %7.0f %5.2f\n", f.filename().string().c_str(), s.peakDb, s.rmsDb,
                    s.decayMs, s.zcrHz, s.lowShare);
    }
    return 0;
}

// ── The song ─────────────────────────────────────────────────────────────────────────────────────

struct Builder {
    Project& p;
    int nextPhrase = 0, nextChain = 0;
    int phrase() { return nextPhrase++; }
    void put(int ph, int row, int inst, Note n, int vol = 0x7F) {
        auto& st = p.phrases[static_cast<size_t>(ph)].steps[static_cast<size_t>(row)];
        st.note = n;
        st.instrument = inst;
        st.volume = vol;
    }
    void fx(int ph, int row, int slot, int code, int value) {
        auto& st = p.phrases[static_cast<size_t>(ph)].steps[static_cast<size_t>(row)];
        (slot == 1 ? st.fx1Type : slot == 2 ? st.fx2Type : st.fx3Type) = code;
        (slot == 1 ? st.fx1Value : slot == 2 ? st.fx2Value : st.fx3Value) = value;
    }
    // A chain of four bars: `phrases` row by row, each with its transpose.
    int chain(std::vector<int> phrases, std::vector<int> tsp = {0, 0, 0, 0}) {
        const int c = nextChain++;
        for (size_t r = 0; r < phrases.size(); ++r) {
            p.chains[static_cast<size_t>(c)].phraseRefs[r] = phrases[r];
            p.chains[static_cast<size_t>(c)].transposeValues[r] = r < tsp.size() ? tsp[r] : 0;
        }
        return c;
    }
};

// Sounds: slot, pack file, and a level in dB under full scale for the measured RMS (gain staging).
struct Sound {
    int slot;
    const char* file;
};

int song(const fsys::path& out) {
    fsys::create_directories(out);
    Rig r;
    r.host.new_project();
    Project& p = r.p();
    p.name = "DEEPHOUSE";
    p.tempo = 122;
    p.swing = 56;
    p.scaleKey = 9;
    songcore::scale_apply_bank(p.scales[0], songcore::scale_bank_index_by_mask(0x05ADu));
    p.delaySync = true;
    p.delayTime = 10;          // a dotted eighth
    p.delayFeedback = 0x58;
    p.reverbSize = 0x90;
    p.reverbFeedback = 0x70;

    enum { KICK, CLAP, CHAT, OHAT, SHAKE, BASS, KEYS, PLUCK, PAD };
    const Sound sounds[] = {
        {KICK, "Drums/01_Kicks-Sub/Punch_Kick/Punch_Kick_Deep.pti"},
        {CLAP, "Drums/03_Claps-Snaps/Clap_Cloud/Clap_Cloud_Dark.pti"},
        {CHAT, "Drums/04_Closed-Hats/Tight_Hat/Tight_Hat_Short.pti"},
        {OHAT, "Drums/05_Open-Hats/Loose_Hat/Loose_Hat_Short.pti"},
        {SHAKE, "Drums/10_Shakers-Tambourines/Sand_Shake/Sand_Shake_Soft.pti"},
        {BASS, "Synths/01_Bass/Round_Analog/Round_Analog_Core_Tight.pti"},
        {KEYS, "Synths/04_Keys/FM_Electric/FM_Electric_Velvet_Open.pti"},
        {PLUCK, "Synths/05_Plucks/FM_Pluck/FM_Pluck_Core_Tight.pti"},
        {PAD, "Synths/03_Pads/String_Cloud/String_Cloud_Velvet_Open.pti"},
    };
    for (const auto& s : sounds)
        if (!r.host.load_instrument_preset(s.slot, PACK + s.file)) { std::cerr << "missing " << s.file << "\n"; return 1; }
    // The mix: instrument volumes (FF = 0 dB) and sends.
    const int vol[] = {0xC8, 0xFF, 0xD0, 0xC0, 0xA0, 0xE0, 0xE0, 0xD0, 0xFF};
    for (int i = 0; i <= PAD; ++i) p.instruments[static_cast<size_t>(i)].volume = vol[i];
    p.instruments[CLAP].reverbSend = 0x40;
    p.instruments[KEYS].reverbSend = 0x50;
    p.instruments[KEYS].delaySend = 0x30;
    p.instruments[PLUCK].delaySend = 0x60;
    p.instruments[PLUCK].reverbSend = 0x40;
    p.instruments[PAD].reverbSend = 0x80;

    Builder b{p};
    const Note A1{9, 1}, A2{9, 2}, G1{7, 1}, C2{0, 2};
    const Note A3{9, 3}, A4{9, 4}, C5{0, 5}, D5{2, 5}, E5{4, 5}, G4{7, 4};

    // ── Phrases (one bar each) ──
    const int rest = b.phrase();
    b.p.phrases[static_cast<size_t>(rest)].steps[0].note = Note::OFF();
    const int kick = b.phrase();
    for (int row = 0; row < 16; row += 4) b.put(kick, row, KICK, p.instruments[KICK].root);
    const int clap = b.phrase();
    b.put(clap, 4, CLAP, p.instruments[CLAP].root);
    b.put(clap, 12, CLAP, p.instruments[CLAP].root);
    const int clapRoll = b.phrase();   // the bar before the drop: claps on the last beat, rolled
    b.put(clapRoll, 4, CLAP, p.instruments[CLAP].root);
    b.put(clapRoll, 12, CLAP, p.instruments[CLAP].root, 0x50);
    b.fx(clapRoll, 12, 1, songcore::FX_REPEAT, 0x30);
    b.fx(clapRoll, 12, 2, songcore::FX_VOLUME, 0x40);
    b.fx(clapRoll, 12, 3, songcore::FX_AUS, 0x80);
    b.fx(clapRoll, 15, 1, songcore::FX_AUF, 0xFF);
    // Hats: closed on the 16ths with accents, the open hat on the off-beats (the next hat chokes it).
    const int hats = b.phrase();
    const int hatIntro = b.phrase();
    for (int row = 0; row < 16; ++row) {
        const bool off = row % 4 == 2;
        const int accent = row % 2 == 0 ? 0x60 : 0x38;
        if (off) b.put(hats, row, OHAT, p.instruments[OHAT].root, 0x70);
        else b.put(hats, row, CHAT, p.instruments[CHAT].root, accent);
        if (row % 2 == 0) b.put(hatIntro, row, CHAT, p.instruments[CHAT].root, off ? 0x70 : 0x48);
    }
    const int shaker = b.phrase();
    for (int row = 0; row < 16; ++row) {
        b.put(shaker, row, SHAKE, p.instruments[SHAKE].root, row % 4 == 2 ? 0x70 : row % 2 ? 0x40 : 0x55);
        if (row % 2) b.fx(shaker, row, 1, songcore::FX_CHA, 0xA0);   // the ghosts play most of the time
    }
    // Bass: on the off-beats, out of the kick's way; an octave pop, a lead back to the root.
    const int bass = b.phrase();
    b.put(bass, 2, BASS, A1);
    b.put(bass, 6, BASS, A1);
    b.put(bass, 7, BASS, A2, 0x50);
    b.put(bass, 10, BASS, A1);
    b.put(bass, 14, BASS, G1, 0x60);
    b.put(bass, 15, BASS, C2, 0x50);
    // Chords: Am9 (CHD E0: A C G B), a stab on 1 and a push before beat 4.
    const int keys = b.phrase();
    b.put(keys, 0, KEYS, A3, 0x70);
    b.fx(keys, 0, 1, songcore::FX_CHD, 0xE0);
    b.put(keys, 11, KEYS, A3, 0x58);
    b.fx(keys, 11, 1, songcore::FX_CHD, 0xE0);
    // The hook: call (E D C A) and answer (G A C A), A minor pentatonic, over both chords.
    const int call = b.phrase();
    b.put(call, 0, PLUCK, E5);
    b.put(call, 3, PLUCK, D5, 0x68);
    b.put(call, 6, PLUCK, C5, 0x70);
    b.put(call, 10, PLUCK, A4, 0x60);
    const int answer = b.phrase();
    b.put(answer, 0, PLUCK, G4, 0x68);
    b.put(answer, 3, PLUCK, A4, 0x70);
    b.put(answer, 6, PLUCK, C5);
    b.put(answer, 10, PLUCK, A4, 0x60);
    b.fx(answer, 10, 1, songcore::FX_PVB, 0x34);
    // The pad: one long Am7 swelling open over four bars (LPF ramped by AUS … AUF).
    const int padOpen = b.phrase();
    b.put(padOpen, 0, PAD, A3, 0x7F);
    b.fx(padOpen, 0, 1, songcore::FX_CHD, 0x70);
    b.fx(padOpen, 0, 2, songcore::FX_LPF, 0x18);
    b.fx(padOpen, 0, 3, songcore::FX_AUS, 0x80);
    const int padHold = b.phrase();       // nothing: the pad keeps sounding
    const int padEnd = b.phrase();
    b.fx(padEnd, 15, 1, songcore::FX_AUF, 0xD0);
    p.phrases[static_cast<size_t>(padHold)].steps[0].fx1Type = songcore::FX_NONE;

    // ── Chains (four bars each) ──
    const std::vector<int> i_iv = {0, 0, 5, 5};   // Am9 Am9 Dm9 Dm9
    const int cRest = b.chain({rest, rest, rest, rest});
    const int cKick = b.chain({kick, kick, kick, kick});
    const int cClap = b.chain({clap, clap, clap, clap});
    const int cClapBuild = b.chain({rest, rest, clap, clapRoll});
    const int cHats = b.chain({hats, hats, hats, hats});
    const int cHatIntro = b.chain({hatIntro, hatIntro, hatIntro, hatIntro});
    const int cShaker = b.chain({shaker, shaker, shaker, shaker});
    const int cBass = b.chain({bass, bass, bass, bass}, i_iv);
    const int cKeys = b.chain({keys, keys, keys, keys}, i_iv);
    const int cHook = b.chain({call, answer, call, answer});
    const int cPad = b.chain({padOpen, padHold, padHold, padEnd});
    // padHold must not be blank to a later A,A: it is only used here, in code.

    // ── The song: intro, groove, break, build, drop, outro ──
    //                        kick     clap        hats       shaker   bass   keys   hook   pad
    const std::vector<std::vector<int>> rows = {
        {cKick, cRest, cHatIntro, cShaker, cRest, cRest, cRest, cRest},     // intro
        {cKick, cClap, cHats, cShaker, cBass, cRest, cRest, cRest},         // + bass
        {cKick, cClap, cHats, cShaker, cBass, cKeys, cRest, cRest},         // + chords
        {cKick, cClap, cHats, cShaker, cBass, cKeys, cHook, cRest},         // + hook
        {cRest, cRest, cHatIntro, cRest, cRest, cKeys, cHook, cPad},        // break
        {cRest, cClapBuild, cHatIntro, cShaker, cRest, cKeys, cHook, cPad}, // build
        {cKick, cClap, cHats, cShaker, cBass, cKeys, cHook, cPad},          // drop
        {cKick, cClap, cHats, cShaker, cBass, cKeys, cHook, cRest},         // drop
        {cKick, cRest, cHatIntro, cShaker, cRest, cKeys, cRest, cRest},     // outro
    };
    for (int t = 0; t < 8; ++t) {
        auto& refs = p.tracks[static_cast<size_t>(t)].chainRefs;
        refs.assign(rows.size(), -1);
        for (size_t row = 0; row < rows.size(); ++row) refs[row] = rows[row][static_cast<size_t>(t)];
    }

    {
        std::ofstream f(out / "DEEPHOUSE.ptp", std::ios::binary);
        f << songcore::serialize_project(p);
    }
    const auto mix = r.host.render_song_to_wav((out / "DEEPHOUSE.wav").string());
    if (!mix.ok) { std::cerr << "render failed\n"; return 1; }
    std::printf("mix: %.1f s\n", mix.totalFrames / 48000.0);
    for (int t = 1; t <= 8; ++t) {
        songcore::RenderOptions o;
        o.stemsMode = t;
        o.applyMasterBus = false;
        r.host.render_song_to_wav((out / ("stem-" + std::to_string(t) + ".wav")).string(), o);
    }
    return 0;
}

// Render the mix, and each track on its own.
int render(Rig& r, const fsys::path& out, const std::string& name) {
    {
        std::ofstream f(out / (name + ".ptp"), std::ios::binary);
        f << songcore::serialize_project(r.p());
    }
    const auto mix = r.host.render_song_to_wav((out / (name + ".wav")).string());
    if (!mix.ok) { std::cerr << "render failed\n"; return 1; }
    std::printf("%s: %.1f s\n", name.c_str(), mix.totalFrames / 48000.0);
    for (int t = 1; t <= 8; ++t) {
        songcore::RenderOptions o;
        o.stemsMode = t;
        o.applyMasterBus = false;
        r.host.render_song_to_wav((out / ("stem-" + std::to_string(t) + ".wav")).string(), o);
    }
    return 0;
}

// ── Draft 2: future garage. 132 BPM, A minor, heavy swing, 2-step drums, a sub bass on the roots, wide
// pads Am9 – Fmaj7 – Dm9 – Em7, a sung "ooh" chop on notes every chord shares, a bed of air. ──────────
int garage(const fsys::path& out, bool vocal) {
    fsys::create_directories(out);
    Rig r;
    r.host.new_project();
    Project& p = r.p();
    p.name = "NIGHTBUS";
    p.tempo = 132;
    p.swing = 60;
    p.scaleKey = 9;
    songcore::scale_apply_bank(p.scales[0], songcore::scale_bank_index_by_mask(0x05ADu));
    p.delaySync = true;
    p.delayTime = 10;           // a dotted eighth
    p.delayFeedback = 0x60;
    p.reverbSize = 0xC0;
    p.reverbFeedback = 0x98;    // a long tail
    p.reverbDamp = 0xA0;        // dark
    p.limiterPreGain = 0x50;    // about +6 dB into the CLEAN limiter

    enum { KICK, SNARE, HAT, RIM, SUB, PAD, VOX, AIR };
    const Sound sounds[] = {
        {KICK, "Drums/01_Kicks-Sub/Punch_Kick/Punch_Kick_Deep.pti"},
        {SNARE, "Drums/02_Snares/Analog_Snare/Analog_Snare_Hollow.pti"},
        {HAT, "Drums/04_Closed-Hats/Tight_Hat/Tight_Hat_Short.pti"},
        {RIM, "Drums/09_Rims-Claves/Dry_Rim/Dry_Rim_Punch.pti"},
        {SUB, "Synths/01_Bass/Sub_Foundation/Sub_Foundation_Velvet_Tight.pti"},
        {PAD, "Synths/03_Pads/Swarm_Velvet/Swarm_Velvet_Velvet_Open.pti"},
        {AIR, "Synths/09_Textures-Drones/Filtered_Air/Filtered_Air_Velvet_Open.pti"},
    };
    for (const auto& s : sounds)
        if (!r.host.load_instrument_preset(s.slot, PACK + s.file)) { std::cerr << "missing " << s.file << "\n"; return 1; }
    // FROGGY sings the chop: a soft attack, a long release, the words "ooh ooh aah".
    {
        const fsys::path pti = out / "vox.pti";
        std::ofstream f(pti, std::ios::binary);
        f << R"({"version":1,"instrument":{"id":0,"sampleId":0,"instrumentType":"SAMPLER","volume":255,"pan":128,)"
             R"("root":{"pitch":0,"octave":4},"sampleFilePath":"/@mutable/p125-128-128-128.wav","lyric":"ooh ooh aah",)"
             R"("loopMode":"off","modSlots":[{"type":"ADSR","dest":"VOLUME","amount":255,"attack":6,"hold":0,)"
             R"("decay":60,"sustain":150,"release":70}],"name":"VOX OOH"}})";
        f.close();
        if (!r.host.load_instrument_preset(VOX, pti.string())) { std::cerr << "no vox\n"; return 1; }
    }
    const int vol[] = {0xFF, 0xFF, 0xFF, 0xC0, 0x50, 0x78, 0x58, 0x90};
    for (int i = 0; i <= AIR; ++i) p.instruments[static_cast<size_t>(i)].volume = vol[i];
    p.instruments[SNARE].reverbSend = 0x50;
    p.instruments[RIM].reverbSend = 0x50;
    p.instruments[RIM].delaySend = 0x30;
    p.instruments[HAT].reverbSend = 0x18;
    p.instruments[PAD].reverbSend = 0x90;
    p.instruments[VOX].reverbSend = 0xA0;
    p.instruments[VOX].delaySend = 0x60;
    p.instruments[AIR].reverbSend = 0x40;

    Builder b{p};
    auto root = [&](int inst) { return p.instruments[static_cast<size_t>(inst)].root; };
    const int rest = b.phrase();
    p.phrases[static_cast<size_t>(rest)].steps[0].note = Note::OFF();

    // ── Drums: the 2-step. Kick on 1 and the "and" of 3 (row 0A), snare on 2 and 4, ghost rims. ──
    const int kick = b.phrase(), kickPush = b.phrase();
    b.put(kick, 0, KICK, root(KICK));
    b.put(kick, 10, KICK, root(KICK), 0x70);
    b.put(kickPush, 0, KICK, root(KICK));
    b.put(kickPush, 7, KICK, root(KICK), 0x60);   // every 4th bar a skip early
    b.put(kickPush, 10, KICK, root(KICK), 0x70);
    const int snare = b.phrase(), snareRoll = b.phrase();
    b.put(snare, 4, SNARE, root(SNARE));
    b.put(snare, 12, SNARE, root(SNARE));
    b.put(snareRoll, 4, SNARE, root(SNARE));
    b.put(snareRoll, 12, SNARE, root(SNARE), 0x50);
    b.fx(snareRoll, 12, 1, songcore::FX_REPEAT, 0x20);   // a roll into the drop, rising
    b.fx(snareRoll, 12, 2, songcore::FX_VOLUME, 0x30);
    b.fx(snareRoll, 12, 3, songcore::FX_AUS, 0x80);
    b.fx(snareRoll, 15, 1, songcore::FX_AUF, 0xFF);
    const int hats = b.phrase();
    for (int row = 0; row < 16; ++row) {
        if (row % 4 == 2) b.put(hats, row, HAT, root(HAT), 0x68);                 // the off-beat
        else if (row % 2 == 1) {                                                 // shuffled ghosts
            b.put(hats, row, HAT, root(HAT), 0x30);
            b.fx(hats, row, 1, songcore::FX_CHA, 0x90);
        }
    }
    const int rims = b.phrase();
    b.put(rims, 3, RIM, root(RIM), 0x40);
    b.put(rims, 7, RIM, root(RIM), 0x58);
    b.put(rims, 14, RIM, root(RIM), 0x38);
    b.fx(rims, 14, 1, songcore::FX_CHA, 0x80);

    // ── Harmony: one bar per chord. ──
    struct Chord { Note root; int chd; Note sub; };
    const Chord chords[4] = {
        {{9, 3}, 0xE0, {9, 1}},   // Am9:   A C G B     sub A-1
        {{5, 3}, 0x60, {5, 1}},   // Fmaj7: F A C E     sub F-1
        {{2, 3}, 0xE0, {2, 2}},   // Dm9:   D F C E     sub D-2
        {{4, 3}, 0x70, {4, 2}},   // Em7:   E G B D     sub E-2
    };
    int pad[4], sub[4], vox[4];
    for (int c = 0; c < 4; ++c) {
        pad[c] = b.phrase();
        b.put(pad[c], 0, PAD, chords[c].root, 0x70);
        b.fx(pad[c], 0, 1, songcore::FX_CHD, chords[c].chd);
        b.put(pad[c], 11, PAD, chords[c].root, 0x50);   // a soft push before beat 4
        b.fx(pad[c], 11, 1, songcore::FX_CHD, chords[c].chd);
        sub[c] = b.phrase();
        b.put(sub[c], 0, SUB, chords[c].sub);
        b.put(sub[c], 10, SUB, chords[c].sub, 0x60);
        b.put(sub[c], 14, SUB, Note::OFF());
        if (c > 0) b.fx(sub[c], 0, 1, songcore::FX_PSL, 0x08);   // a short glide into each root
        // The chop: E and C fit A minor, F major 7 and D minor 9; over E minor 7, D and B instead.
        vox[c] = b.phrase();
        const Note n1{4, 5}, n2 = c == 3 ? Note{2, 5} : Note{0, 5}, n3 = c == 3 ? Note{11, 4} : Note{9, 4};
        b.put(vox[c], 3, VOX, n1, 0x60);
        b.put(vox[c], 6, VOX, n2, 0x68);
        b.put(vox[c], 10, VOX, n3, 0x78);
        b.put(vox[c], 15, VOX, Note::OFF());
    }
    const int air = b.phrase();
    b.put(air, 0, AIR, Note{9, 4}, 0x60);

    // ── Chains: four bars each. ──
    const int cRest = b.chain({rest, rest, rest, rest});
    const int cKick = b.chain({kick, kick, kick, kickPush});
    const int cSnare = b.chain({snare, snare, snare, snare});
    const int cSnareBuild = b.chain({rest, snare, snare, snareRoll});
    const int cHats = b.chain({hats, hats, hats, hats});
    const int cRims = b.chain({rims, rims, rims, rims});
    const int cSub = b.chain({sub[0], sub[1], sub[2], sub[3]});
    const int cPad = b.chain({pad[0], pad[1], pad[2], pad[3]});
    const int cVox = vocal ? b.chain({vox[0], vox[1], vox[2], vox[3]}) : cRest;
    const int cAir = b.chain({air, air, air, air});

    //                        kick   snare        hats   rims   sub    pad    vox    air
    const std::vector<std::vector<int>> rows = {
        {cRest, cRest, cRest, cRest, cRest, cPad, cRest, cAir},          // intro: pads in the air
        {cRest, cRest, cHats, cRims, cRest, cPad, cVox, cAir},           // hats, the voice
        {cKick, cSnare, cHats, cRims, cSub, cPad, cRest, cAir},          // the groove
        {cKick, cSnare, cHats, cRims, cSub, cPad, cVox, cAir},
        {cRest, cRest, cRest, cRest, cRest, cPad, cVox, cAir},           // break
        {cRest, cSnareBuild, cHats, cRest, cRest, cPad, cVox, cAir},     // build
        {cKick, cSnare, cHats, cRims, cSub, cPad, cVox, cAir},           // drop
        {cKick, cSnare, cHats, cRims, cSub, cPad, cVox, cAir},
        {cRest, cRest, cHats, cRest, cRest, cPad, cVox, cAir},           // outro
    };
    for (int t = 0; t < 8; ++t) {
        auto& refs = p.tracks[static_cast<size_t>(t)].chainRefs;
        refs.assign(rows.size(), -1);
        for (size_t row = 0; row < rows.size(); ++row) refs[row] = rows[row][static_cast<size_t>(t)];
    }
    return render(r, out, vocal ? "NIGHTBUS" : "NIGHTBUS-novox");
}

// ── Style sketches: one instrument per track (slot t on track t), levels set by measurement ─────────

// A 16-bit WAV's samples; RMS over the frames where the track sounds (above −60 dB in 50 ms windows) and peak.
struct Level { double activeDb = -200, peakDb = -200; };
Level wav_level(const fsys::path& f) {
    std::ifstream in(f, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    Level L;
    size_t at = 12;
    while (at + 8 <= bytes.size()) {
        const std::string id(bytes.data() + at, 4);
        uint32_t len;
        std::memcpy(&len, bytes.data() + at + 4, 4);
        if (id == "data") {
            const size_t n = std::min<size_t>(len, bytes.size() - at - 8) / 2;
            const int16_t* s = reinterpret_cast<const int16_t*>(bytes.data() + at + 8);
            double sum = 0, peak = 0;
            size_t count = 0;
            const size_t win = 4800;   // 50 ms of stereo frames
            for (size_t w = 0; w + win <= n; w += win) {
                double e = 0;
                for (size_t k = 0; k < win; ++k) {
                    const double x = s[w + k] / 32768.0;
                    e += x * x;
                    peak = std::max(peak, std::fabs(x));
                }
                if (e / win > 1e-6) { sum += e; count += win; }
            }
            L.activeDb = count ? db(std::sqrt(sum / count)) : -200;
            L.peakDb = db(peak);
            return L;
        }
        at += 8 + len + (len & 1);
    }
    return L;
}

struct Part {
    const char* file;    // pack path, or a .pti written by the song (absolute)
    double target;       // active RMS in dBFS for the stem
    int rev = 0, del = 0;
};

struct Sketch {
    Rig r;
    Builder b{r.p()};
    Project& p() { return r.p(); }
    Note root(int t) { return r.p().instruments[static_cast<size_t>(t)].root; }
    bool load(const Part (&parts)[8]) {
        for (int t = 0; t < 8; ++t) {
            if (!parts[t].file) continue;
            const std::string f = parts[t].file;
            const std::string path = f.find(':') != std::string::npos || f[0] == '/' ? f : PACK + f;
            if (!r.host.load_instrument_preset(t, path)) { std::cerr << "missing " << f << "\n"; return false; }
            auto& ins = p().instruments[static_cast<size_t>(t)];
            ins.reverbSend = parts[t].rev;
            ins.delaySend = parts[t].del;
            ins.volume = 0xA0;
        }
        return true;
    }
    // The instrument track `t` plays: its first note's.
    int inst_of(int t) {
        for (const int c : p().tracks[static_cast<size_t>(t)].chainRefs)
            for (int r = 0; c >= 0 && r < 16; ++r) {
                const int ph = p().chains[static_cast<size_t>(c)].phraseRefs[static_cast<size_t>(r)];
                if (ph < 0) continue;
                for (const auto& st : p().phrases[static_cast<size_t>(ph)].steps)
                    if (songcore::note_is_pitch(st.note)) return st.instrument;
            }
        return t;
    }
    void arrange(const std::vector<std::vector<int>>& rows) {
        for (int t = 0; t < 8; ++t) {
            auto& refs = p().tracks[static_cast<size_t>(t)].chainRefs;
            refs.assign(rows.size(), -1);
            for (size_t row = 0; row < rows.size(); ++row) refs[row] = rows[row][static_cast<size_t>(t)];
        }
    }
    // Two passes: measure each stem, set its instrument volume to the target; then the limiter's gain
    // so the mix peaks near −2 dB.
    int finish(const Part (&parts)[8], const fsys::path& out, const std::string& name) {
        fsys::create_directories(out);
        // Every part at full volume, measured alone. The targets are relative: the part furthest under its
        // target stays at full volume, the rest come down to sit around it.
        double measured[8], need = -1e9;
        for (int t = 0; t < 8; ++t) {
            measured[t] = -200;
            if (!parts[t].file) continue;
            p().instruments[static_cast<size_t>(inst_of(t))].volume = 0xFF;
            songcore::RenderOptions o;
            o.stemsMode = t + 1;
            o.applyMasterBus = false;
            const fsys::path stem = out / ("stem-" + std::to_string(t + 1) + ".wav");
            r.host.render_song_to_wav(stem.string(), o);
            measured[t] = wav_level(stem).activeDb;
            if (measured[t] < -150) { std::printf("track %d silent\n", t + 1); continue; }
            need = std::max(need, parts[t].target - measured[t]);
        }
        {   // a very quiet sound may not pull every other part down: at most 8 dB past the median part
            std::vector<double> needs;
            for (int t = 0; t < 8; ++t)
                if (parts[t].file && measured[t] > -150) needs.push_back(parts[t].target - measured[t]);
            std::sort(needs.begin(), needs.end());
            if (!needs.empty()) need = std::min(need, needs[needs.size() / 2] + 8);
        }
        for (int t = 0; t < 8; ++t) {
            if (!parts[t].file || measured[t] < -150) continue;
            auto& v = p().instruments[static_cast<size_t>(inst_of(t))].volume;
            v = std::clamp(static_cast<int>(std::lround(255 * std::pow(10.0, (parts[t].target - measured[t] - need) / 20))), 4, 255);
            std::printf("track %d: %.1f dB alone -> volume %02X\n", t + 1, measured[t], v);
        }
        p().limiterMode = 1;
        p().limiterPreGain = 0;
        r.host.render_song_to_wav((out / (name + ".wav")).string());
        const double peak = wav_level(out / (name + ".wav")).peakDb;
        const double gain = std::pow(10.0, (-2.0 - peak) / 20);   // 1 + pre/255·3
        p().limiterPreGain = std::clamp(static_cast<int>(std::lround((gain - 1) / 3 * 255)), 0, 255);
        return render(r, out, name);
    }
};

Note N(const char* t) { return parse_note(t); }

// Chords as (root note, CHD value); one bar each.
struct Ch { const char* root; int chd; };

// Sunset Drive as the old lessons 2-6 built it (moved here from the removed ui/lessons.cpp).
// The course song: nu-disco, A minor, 120 BPM, Am7 - D7 - Fmaj7 - E7.
constexpr int KEY_A = 9;            // SCALE KEY: A
constexpr unsigned MINOR = 0x05ADu;  // songcore/scale_bank.h "Minor"
constexpr int KICK = 0, CLAP = 1, HAT = 2, CONGA = 3, BASS = 4, ORGAN = 5, STRINGS = 6, LEAD = 7;

// Phrases and chains past the eight the tracks start on.
constexpr int D7_PHRASE = 16, F_PHRASE = 17, E7_PHRASE = 18, ANSWER_PHRASE = 19, END_PHRASE = 20, REST_ID = 21;

// On a new (empty) project: chain `track` on the track's first song row, holding phrase `track`.
int new_phrase_on(Project& p, int track) {
    if (track >= static_cast<int>(p.tracks.size()) || track >= static_cast<int>(p.chains.size()) ||
        track >= static_cast<int>(p.phrases.size()) || p.chains[static_cast<size_t>(track)].phraseRefs.empty())
        return -1;
    auto& refs = p.tracks[static_cast<size_t>(track)].chainRefs;
    if (refs.empty()) refs.push_back(track);
    else refs[0] = track;
    p.chains[static_cast<size_t>(track)].phraseRefs[0] = track;
    return track;
}

void put(Project& p, int phrase, int row, int inst, Note note, int volume = 0x7F) {
    auto& st = p.phrases[static_cast<size_t>(phrase)].steps[static_cast<size_t>(row)];
    st.note = note;
    st.instrument = inst;
    st.volume = volume;
}
void fx(Project& p, int phrase, int row, int slot, int code, int value) {
    auto& st = p.phrases[static_cast<size_t>(phrase)].steps[static_cast<size_t>(row)];
    (slot == 1 ? st.fx1Type : slot == 2 ? st.fx2Type : st.fx3Type) = code;
    (slot == 1 ? st.fx1Value : slot == 2 ? st.fx2Value : st.fx3Value) = value;
}
void chain_rows_set(Project& p, int chain, std::initializer_list<int> phrases, std::initializer_list<int> tsp = {}) {
    auto& ch = p.chains[static_cast<size_t>(chain)];
    int r = 0;
    for (const int ph : phrases) ch.phraseRefs[static_cast<size_t>(r++)] = ph;
    r = 0;
    for (const int t : tsp) ch.transposeValues[static_cast<size_t>(r++)] = t;
}
// Four stabs of one chord, cut short.
void organ_bar(Project& p, int phrase, Note root, int chd) {
    for (const int r : {2, 6, 10, 14}) {
        put(p, phrase, r, ORGAN, root, 0x70);
        fx(p, phrase, r, 1, songcore::FX_CHD, chd);
        fx(p, phrase, r, 2, songcore::FX_KILL, 0x05);
    }
}

bool build_sunset_drive(songcore::SongcoreHost& host, pt::ui::FileSystem& fs) {
    Project& p = host.edit_project();
    bool ok = true;
    const std::string pack = pt::ui::sound_pack_root(fs) + "/";
    auto root = [&](int inst) { return p.instruments[static_cast<size_t>(inst)].root; };
    // Instruments are numbered in the order the song adds the sounds.
    constexpr int I_KICK = 0, I_CLAP = 1, I_HAT = 2, I_CONGA = 3, I_BASS = 4, I_ORGAN = 5, I_LEAD = 6, I_STRINGS = 7;
    {   // lesson 2: the drums
        p.tempo = 120;
        p.swing = 53;
        ok &= host.load_instrument_preset(I_KICK, pack + "Drums/01_Kicks-Sub/Punch_Kick/Punch_Kick_Punch.pti");
        ok &= host.load_instrument_preset(I_CLAP, pack + "Drums/03_Claps-Snaps/Clap_Cloud/Clap_Cloud_Bright.pti");
        ok &= host.load_instrument_preset(I_HAT, pack + "Drums/04_Closed-Hats/Tight_Hat/Tight_Hat_Bright.pti");
        ok &= host.load_instrument_preset(I_CONGA, pack + "Drums/08_Congas-Bongos/Conga_Body/Conga_Body_Round.pti");
        const int kick = new_phrase_on(p, KICK), clap = new_phrase_on(p, CLAP), hats = new_phrase_on(p, HAT),
                  conga = new_phrase_on(p, CONGA);
        if (kick >= 0)
            for (int r = 0; r < 16; r += 4) put(p, kick, r, I_KICK, root(I_KICK));
        if (clap >= 0) {
            put(p, clap, 4, I_CLAP, root(I_CLAP));
            put(p, clap, 12, I_CLAP, root(I_CLAP));
        }
        if (hats >= 0)
            for (int r = 0; r < 16; ++r) put(p, hats, r, I_HAT, root(I_HAT), r % 4 == 2 ? 0x7F : 0x50);
        if (conga >= 0)
            for (const int r : {3, 6, 10, 11, 14}) put(p, conga, r, I_CONGA, root(I_CONGA));
    }
    {   // lesson 3: A minor, the octave bass on one phrase, moved by TSP
        p.scaleKey = KEY_A;
        if (!p.scales.empty()) songcore::scale_apply_bank(p.scales[0], songcore::scale_bank_index_by_mask(MINOR));
        ok &= host.load_instrument_preset(I_BASS, pack + "Synths/01_Bass/Rubber_Pulse/Rubber_Pulse_Bite_Tight.pti");
        const int bass = new_phrase_on(p, BASS);
        if (bass >= 0) {
            for (int r = 0; r < 16; r += 2) put(p, bass, r, I_BASS, r % 4 == 2 ? Note{9, 2} : Note{9, 1});
            chain_rows_set(p, bass, {bass, bass, bass, bass}, {0, 5, 8, 7});
        }
    }
    {   // lesson 4: organ stabs Am7 D7 Fmaj7 E7, the lead's hook, answer and ending
        ok &= host.load_instrument_preset(I_ORGAN, pack + "Synths/08_Chords-Organs/Drawbar_Color/Drawbar_Color_Bright_Tight.pti");
        ok &= host.load_instrument_preset(I_LEAD, pack + "Synths/02_Leads/Sync_Line/Sync_Line_Glass_Tight.pti");
        const int organ = new_phrase_on(p, ORGAN);
        if (organ >= 0) {
            organ_bar(p, organ, {9, 3}, 0x70);
            organ_bar(p, D7_PHRASE, {2, 3}, 0x80);
            organ_bar(p, F_PHRASE, {5, 3}, 0x60);
            organ_bar(p, E7_PHRASE, {4, 3}, 0x80);
            chain_rows_set(p, organ, {organ, D7_PHRASE, F_PHRASE, E7_PHRASE});
        }
        const int hook = new_phrase_on(p, LEAD);
        if (hook >= 0) {
            const struct { int ph, row; Note n; } tune[] = {
                {hook, 0, {4, 5}}, {hook, 2, {7, 5}}, {hook, 4, {9, 5}}, {hook, 7, {7, 5}}, {hook, 10, {4, 5}},
                {ANSWER_PHRASE, 0, {2, 5}}, {ANSWER_PHRASE, 3, {4, 5}}, {ANSWER_PHRASE, 6, {0, 5}}, {ANSWER_PHRASE, 10, {9, 4}},
                {END_PHRASE, 0, {2, 5}}, {END_PHRASE, 3, {11, 4}}, {END_PHRASE, 6, {4, 5}},
            };
            for (const auto& t : tune) put(p, t.ph, t.row, I_LEAD, t.n);
            chain_rows_set(p, hook, {hook, ANSWER_PHRASE, hook, END_PHRASE});
        }
    }
    {   // lesson 5: a guide-tone string line, four-bar drums, the arrangement
        ok &= host.load_instrument_preset(I_STRINGS, pack + "Synths/07_Strings-Bowed/Ensemble/Ensemble_Velvet_Open.pti");
        const int strings = new_phrase_on(p, STRINGS);
        if (strings >= 0) {
            put(p, strings, 0, I_STRINGS, {4, 4}, 0x70);
            chain_rows_set(p, strings, {strings, strings, strings, strings}, {0, 2, 0, 4});
        }
        for (const int t : {KICK, CLAP, HAT, CONGA}) chain_rows_set(p, t, {t, t, t, t});
        p.phrases[REST_ID].steps[0].note = Note::OFF();
        chain_rows_set(p, REST_ID, {REST_ID, REST_ID, REST_ID, REST_ID});
        // SONG rows: 00 intro, 01 verse, 02-03 chorus, 04 break, 05-06 chorus.
        const std::vector<std::vector<int>> silent = {
            {CLAP, CONGA, BASS, ORGAN, STRINGS, LEAD}, {STRINGS, LEAD}, {}, {}, {KICK, CLAP, BASS, LEAD}, {}, {}};
        for (int t = KICK; t <= LEAD; ++t) {
            auto& refs = p.tracks[static_cast<size_t>(t)].chainRefs;
            if (refs.empty()) continue;
            const int own = refs[0];
            refs.assign(silent.size(), own);
            for (size_t row = 0; row < silent.size(); ++row)
                if (std::find(silent[row].begin(), silent[row].end(), t) != silent[row].end()) refs[row] = REST_ID;
        }
    }
    {   // lesson 6: the strings open every bar, echoes on the lead, room on the clap, vibrato
        fx(p, STRINGS, 0, 1, songcore::FX_LPF, 0x30);
        fx(p, STRINGS, 0, 2, songcore::FX_AUS, 0x80);
        fx(p, STRINGS, 15, 1, songcore::FX_AUF, 0xFF);
        p.instruments[I_LEAD].delaySend = 0x50;
        p.instruments[I_CLAP].reverbSend = 0x40;
        fx(p, END_PHRASE, 6, 1, songcore::FX_PVB, 0x44);
    }
    return ok;
}

// ── Sunset Drive: built above, then levelled here. ──
int upbeat(const fsys::path& out) {
    Sketch s;
    s.r.host.new_project();
    StdFileSystem fs(std::string(PT_TREE) + "/factory");
    if (!build_sunset_drive(s.r.host, fs)) { std::cerr << "a sound is missing" << std::endl; return 1; }
    s.p().name = "SUNSET DRIVE";
    //                    kick  clap  hats  conga bass  organ strings lead
    const Part parts[8] = {{"k", -17}, {"c", -22}, {"h", -30}, {"g", -30}, {"b", -19}, {"o", -25}, {"s", -29}, {"l", -25}};
    return s.finish(parts, out, "SUNSET-DRIVE");
}

// ── Lo-fi hip hop: 80 BPM, lazy swing. Dm9 – G7 – Cmaj9 – Am7 (ii – V – I – vi). Late snares, dusty keys. ──
int lofi(const fsys::path& out) {
    Sketch s;
    s.r.host.new_project();
    Project& p = s.p();
    p.name = "RAINY WINDOW";
    p.tempo = 80;
    p.swing = 61;
    p.reverbSize = 0x70;
    p.delaySync = true;
    p.delayTime = 10;
    enum { KICK, SNARE, HAT, DUST, BASS, KEYS, BELL, GUITAR };
    const Part parts[8] = {
        {"Drums/01_Kicks-Sub/Punch_Kick/Punch_Kick_Soft.pti", -18},
        {"Drums/02_Snares/Analog_Snare/Analog_Snare_Dust.pti", -22, 0x30},
        {"Drums/04_Closed-Hats/Dust_Hat/Dust_Hat_Soft.pti", -31},
        {"Synths/10_FX-Noise/Clocked_Dust/Clocked_Dust_Velvet_Open.pti", -40},
        {"Synths/01_Bass/Round_Analog/Round_Analog_Velvet_Tight.pti", -20},
        {"Synths/04_Keys/FM_Electric/FM_Electric_Dust_Open.pti", -24, 0x40},
        {"Synths/06_Bells-Mallets/Soft_Tines/Soft_Tines_Velvet_Open.pti", -28, 0x40, 0x50},
        {"Synths/05_Plucks/Nylon_Pluck/Nylon_Pluck_Velvet_Tight.pti", -29, 0x30},
    };
    if (!s.load(parts)) return 1;
    p.instruments[KEYS].crush = 0x3;        // a little grit, like an old sampler
    p.instruments[KEYS].downsample = 0x2;
    Builder& b = s.b;
    const int rest = b.phrase();
    p.phrases[static_cast<size_t>(rest)].steps[0].note = Note::OFF();
    const int kick = b.phrase(), snare = b.phrase(), hats = b.phrase(), dust = b.phrase();
    b.put(kick, 0, KICK, s.root(KICK));
    b.put(kick, 7, KICK, s.root(KICK), 0x50);
    b.put(kick, 10, KICK, s.root(KICK), 0x70);
    for (int row : {4, 12}) {
        b.put(snare, row, SNARE, s.root(SNARE));
        b.fx(snare, row, 1, songcore::FX_LAT, 0x02);   // a hair late: the lazy feel
    }
    for (int row = 0; row < 16; row += 2) {
        b.put(hats, row, HAT, s.root(HAT), row % 4 == 2 ? 0x60 : 0x45);
        if (row % 4 == 2) b.fx(hats, row, 1, songcore::FX_CHA, 0xC0);
    }
    b.put(dust, 0, DUST, N("C-4"), 0x70);
    const Ch chords[4] = {{"D-3", 0xE0}, {"G-3", 0x80}, {"C-3", 0xD0}, {"A-2", 0x70}};
    const char* roots[4] = {"D-2", "G-1", "C-2", "A-1"};
    int bass[4], keys[4], bell[4], gtr[4];
    const char* melody[4][2] = {{"E-5", "F-5"}, {"D-5", "B-4"}, {"E-5", "D-5"}, {"C-5", "A-4"}};
    for (int c = 0; c < 4; ++c) {
        bass[c] = b.phrase();
        b.put(bass[c], 0, BASS, N(roots[c]));
        b.put(bass[c], 10, BASS, N(roots[c]), 0x60);
        b.put(bass[c], 14, BASS, N(roots[c]), 0x50);
        keys[c] = b.phrase();
        b.put(keys[c], 0, KEYS, N(chords[c].root), 0x70);
        b.fx(keys[c], 0, 1, songcore::FX_CHD, chords[c].chd);
        b.fx(keys[c], 0, 2, songcore::FX_LAT, 0x01);
        b.put(keys[c], 14, KEYS, N(chords[c].root), 0x50);   // the push into the next bar
        b.fx(keys[c], 14, 1, songcore::FX_CHD, chords[c].chd);
        bell[c] = b.phrase();
        b.put(bell[c], 6, BELL, N(melody[c][0]), 0x60);
        b.put(bell[c], 10, BELL, N(melody[c][1]), 0x50);
        gtr[c] = b.phrase();   // a slow arpeggio up the chord on the last beat
        b.put(gtr[c], 12, GUITAR, N(chords[c].root), 0x50);
        b.put(gtr[c], 13, GUITAR, Note{(N(chords[c].root).pitch + 7) % 12, N(chords[c].root).octave + (N(chords[c].root).pitch + 7) / 12}, 0x48);
        b.put(gtr[c], 14, GUITAR, Note{N(chords[c].root).pitch, N(chords[c].root).octave + 1}, 0x40);
    }
    const int cRest = b.chain({rest, rest, rest, rest});
    const int cKick = b.chain({kick, kick, kick, kick}), cSnare = b.chain({snare, snare, snare, snare});
    const int cHats = b.chain({hats, hats, hats, hats}), cDust = b.chain({dust, dust, dust, dust});
    const int cBass = b.chain({bass[0], bass[1], bass[2], bass[3]});
    const int cKeys = b.chain({keys[0], keys[1], keys[2], keys[3]});
    const int cBell = b.chain({bell[0], bell[1], bell[2], bell[3]});
    const int cGtr = b.chain({gtr[0], gtr[1], gtr[2], gtr[3]});
    s.arrange({
        {cRest, cRest, cRest, cDust, cRest, cKeys, cRest, cRest},    // intro: keys and vinyl
        {cKick, cSnare, cHats, cDust, cBass, cKeys, cRest, cRest},
        {cKick, cSnare, cHats, cDust, cBass, cKeys, cBell, cRest},
        {cKick, cSnare, cHats, cDust, cBass, cKeys, cBell, cGtr},
        {cRest, cRest, cHats, cDust, cBass, cKeys, cRest, cGtr},     // break
        {cKick, cSnare, cHats, cDust, cBass, cKeys, cBell, cGtr},
        {cRest, cRest, cRest, cDust, cRest, cKeys, cBell, cRest},    // outro
    });
    return s.finish(parts, out, "RAINY-WINDOW");
}

// ── City pop: 112 BPM, straight and bright. The "royal road" Fmaj7 – G7 – Em7 – Am7 (IV – V – iii – vi). ──
int citypop(const fsys::path& out) {
    Sketch s;
    s.r.host.new_project();
    Project& p = s.p();
    p.name = "NEON HARBOR";
    p.tempo = 112;
    p.swing = 50;
    p.delaySync = true;
    p.delayTime = 3;   // an eighth
    p.delayFeedback = 0x40;
    enum { KICK, SNARE, HAT, CRASH, BASS, EPIANO, GUITAR, LEAD };
    const Part parts[8] = {
        {"Drums/01_Kicks-Sub/Punch_Kick/Punch_Kick_Tight.pti", -18},
        {"Drums/02_Snares/Wire_Snare/Wire_Snare_Punch.pti", -21, 0x40},
        {"Drums/04_Closed-Hats/Tight_Hat/Tight_Hat_Tight.pti", -30},
        {"Drums/10_Shakers-Tambourines/Tamb_Jingle/Tamb_Jingle_Soft.pti", -33},
        {"Synths/01_Bass/FM_Low_End/FM_Low_End_Bite_Tight.pti", -19},
        {"Synths/04_Keys/FM_Tines/FM_Tines_Glass_Open.pti", -24, 0x40},
        {"Synths/05_Plucks/Digital_Pick/Digital_Pick_Bright_Tight.pti", -28, 0x20},
        {"Synths/02_Leads/FM_Spotlight/FM_Spotlight_Velvet_Tight.pti", -24, 0x40, 0x40},
    };
    if (!s.load(parts)) return 1;
    Builder& b = s.b;
    const int rest = b.phrase();
    p.phrases[static_cast<size_t>(rest)].steps[0].note = Note::OFF();
    const int kick = b.phrase(), snare = b.phrase(), hats = b.phrase(), tamb = b.phrase();
    for (int row : {0, 7, 10}) b.put(kick, row, KICK, s.root(KICK), row == 7 ? 0x60 : 0x7F);
    b.put(snare, 4, SNARE, s.root(SNARE));
    b.put(snare, 12, SNARE, s.root(SNARE));
    for (int row = 0; row < 16; ++row) b.put(hats, row, HAT, s.root(HAT), row % 2 ? 0x38 : 0x60);
    for (int row = 2; row < 16; row += 4) b.put(tamb, row, CRASH, s.root(CRASH), 0x60);
    const Ch chords[4] = {{"F-3", 0x60}, {"G-3", 0x80}, {"E-3", 0x70}, {"A-3", 0x70}};
    const char* roots[4] = {"F-1", "G-1", "E-1", "A-1"};
    // The melody climbs each chord (3rd, 5th, 7th) and steps down: one shape, moved with the harmony.
    const char* tune[4][5] = {{"A-4", "C-5", "E-5", "D-5", "C-5"}, {"B-4", "D-5", "F-5", "E-5", "D-5"},
                              {"G-4", "B-4", "D-5", "C-5", "B-4"}, {"C-5", "E-5", "G-5", "E-5", "D-5"}};
    int bass[4], ep[4], gtr[4], lead[4];
    for (int c = 0; c < 4; ++c) {
        const Note r = N(roots[c]), up{r.pitch, r.octave + 1}, fifth{(r.pitch + 7) % 12, r.octave + (r.pitch + 7) / 12};
        bass[c] = b.phrase();
        b.put(bass[c], 0, BASS, r);
        b.put(bass[c], 3, BASS, up, 0x68);
        b.put(bass[c], 6, BASS, r, 0x70);
        b.put(bass[c], 10, BASS, fifth, 0x70);
        b.put(bass[c], 12, BASS, up, 0x68);
        b.put(bass[c], 14, BASS, r, 0x60);
        ep[c] = b.phrase();
        for (int row : {0, 6, 11}) {
            b.put(ep[c], row, EPIANO, N(chords[c].root), row ? 0x60 : 0x70);
            b.fx(ep[c], row, 1, songcore::FX_CHD, chords[c].chd + 0x04);   // drop-2: wider, smoother
        }
        gtr[c] = b.phrase();   // 16th "cutting": short chords on the off-beats
        for (int row : {2, 6, 10, 14}) {
            b.put(gtr[c], row, GUITAR, Note{N(chords[c].root).pitch, 4}, 0x60);
            b.fx(gtr[c], row, 1, songcore::FX_CHD, chords[c].chd);
            b.fx(gtr[c], row, 2, songcore::FX_KILL, 0x03);
        }
        lead[c] = b.phrase();
        const int rows[5] = {0, 3, 6, 10, 12};
        for (int k = 0; k < 5; ++k) b.put(lead[c], rows[k], LEAD, N(tune[c][k]), k == 2 ? 0x7F : 0x68);
        b.fx(lead[c], 6, 1, songcore::FX_PVB, 0x33);
        b.put(lead[c], 15, LEAD, Note::OFF());
    }
    const int cRest = b.chain({rest, rest, rest, rest});
    const int cKick = b.chain({kick, kick, kick, kick}), cSnare = b.chain({snare, snare, snare, snare});
    const int cHats = b.chain({hats, hats, hats, hats}), cTamb = b.chain({tamb, tamb, tamb, tamb});
    const int cBass = b.chain({bass[0], bass[1], bass[2], bass[3]});
    const int cEp = b.chain({ep[0], ep[1], ep[2], ep[3]});
    const int cGtr = b.chain({gtr[0], gtr[1], gtr[2], gtr[3]});
    const int cLead = b.chain({lead[0], lead[1], lead[2], lead[3]});
    s.arrange({
        {cRest, cRest, cRest, cRest, cRest, cEp, cRest, cRest},      // intro: electric piano
        {cKick, cSnare, cHats, cRest, cBass, cEp, cRest, cRest},     // verse
        {cKick, cSnare, cHats, cTamb, cBass, cEp, cGtr, cRest},
        {cKick, cSnare, cHats, cTamb, cBass, cEp, cGtr, cLead},      // chorus
        {cKick, cSnare, cHats, cTamb, cBass, cEp, cGtr, cLead},
        {cRest, cRest, cHats, cRest, cBass, cEp, cRest, cLead},      // break
        {cKick, cSnare, cHats, cTamb, cBass, cEp, cGtr, cLead},      // chorus
        {cKick, cSnare, cHats, cRest, cBass, cEp, cRest, cRest},     // outro
    });
    return s.finish(parts, out, "NEON-HARBOR");
}

// ── Jazzy: a swung ii – V – I – VI7 in C, 92 BPM. TEMPO 46 makes each row an eighth note, so SWING swings
// the eighths. A phrase is two bars. Walking bass, ride cymbal, vibes comping, a reed melody. ──
int jazz(const fsys::path& out) {
    Sketch s;
    s.r.host.new_project();
    Project& p = s.p();
    p.name = "LATE TRAIN";
    p.tempo = 46;
    p.swing = 64;
    p.reverbSize = 0x60;
    enum { KICK, SNARE, RIDE, HAT, BASS, VIBES, REED, PAD };
    const Part parts[8] = {
        {"Drums/01_Kicks-Sub/Punch_Kick/Punch_Kick_Round.pti", -26},
        {"Drums/02_Snares/Noise_Snare/Noise_Snare_Soft.pti", -30, 0x30},
        {"Drums/06_Cymbals-Rides/Ride_Metal/Ride_Metal_Soft.pti", -28, 0x30},
        {"Drums/04_Closed-Hats/Tight_Hat/Tight_Hat_Soft.pti", -32},
        {"Synths/01_Bass/Round_Analog/Round_Analog_Velvet_Tight.pti", -20},
        {"Synths/06_Bells-Mallets/Harmonic_Bar/Harmonic_Bar_Velvet_Open.pti", -24, 0x50},
        {"Synths/07_Strings-Bowed/Breath_Reed/Breath_Reed_Velvet_Tight.pti", -23, 0x50},
        {"Synths/07_Strings-Bowed/Chamber_String/Chamber_String_Velvet_Open.pti", -33, 0x60},
    };
    if (!s.load(parts)) return 1;
    Builder& b = s.b;
    const int rest = b.phrase();
    p.phrases[static_cast<size_t>(rest)].steps[0].note = Note::OFF();
    // Two bars per phrase, eight eighths per bar.
    const int ride = b.phrase(), hat = b.phrase(), kick = b.phrase(), snare = b.phrase();
    for (int bar = 0; bar < 2; ++bar) {
        const int o = bar * 8;
        for (int k : {0, 2, 3, 4, 6, 7}) b.put(ride, o + k, RIDE, s.root(RIDE), k % 2 ? 0x48 : 0x68);   // ding, ding-a
        for (int k : {2, 6}) b.put(hat, o + k, HAT, s.root(HAT), 0x60);                                 // the foot on 2 and 4
        b.put(kick, o, KICK, s.root(KICK), 0x50);
        b.put(snare, o + 5, SNARE, s.root(SNARE), 0x40);
        b.fx(snare, o + 5, 1, songcore::FX_CHA, 0x70);
        b.put(snare, o + 7, SNARE, s.root(SNARE), 0x30);
    }
    // | Dm9 | G7 | Cmaj9 | A7 |, walking bass with a chromatic step into each next root.
    const Ch chords[4] = {{"D-4", 0xE0}, {"G-3", 0x80}, {"C-4", 0xD0}, {"A-3", 0x80}};
    const char* walk[4][4] = {{"D-2", "F-2", "A-2", "G#2"}, {"G-1", "B-1", "D-2", "C#2"},
                              {"C-2", "E-2", "G-2", "A#2"}, {"A-1", "C#2", "E-2", "D#2"}};
    int bass[2], vibes[2], reed[2], pad[2];
    for (int half = 0; half < 2; ++half) {
        bass[half] = b.phrase();
        vibes[half] = b.phrase();
        pad[half] = b.phrase();
        for (int bar = 0; bar < 2; ++bar) {
            const int c = half * 2 + bar, o = bar * 8;
            for (int k = 0; k < 4; ++k) b.put(bass[half], o + 2 * k, BASS, N(walk[c][k]), k ? 0x68 : 0x7F);
            for (int k : {0, 3}) {   // the Charleston: on 1 and the "and" of 2
                b.put(vibes[half], o + k, VIBES, N(chords[c].root), k ? 0x58 : 0x68);
                b.fx(vibes[half], o + k, 1, songcore::FX_CHD, chords[c].chd);
            }
            b.put(pad[half], o, PAD, N(chords[c].root), 0x50);
            b.fx(pad[half], o, 1, songcore::FX_CHD, chords[c].chd);
        }
    }
    // The tune: the chord's colours (9ths, 13ths) and a b9 over A7 that pulls back to D minor.
    reed[0] = b.phrase();
    reed[1] = b.phrase();
    const struct { int ph, row; const char* n; } tune[] = {
        {0, 0, "A-4"}, {0, 2, "C-5"}, {0, 3, "E-5"}, {0, 4, "D-5"}, {0, 7, "C-5"},
        {0, 8, "B-4"}, {0, 10, "D-5"}, {0, 12, "F-5"}, {0, 14, "E-5"}, {0, 15, "D-5"},
        {1, 0, "E-5"}, {1, 6, "D-5"},
        {1, 8, "C#5"}, {1, 10, "E-5"}, {1, 12, "G-5"}, {1, 14, "F-5"},
    };
    for (const auto& t : tune) b.put(reed[t.ph], t.row, REED, N(t.n), 0x70);
    b.fx(reed[1], 0, 1, songcore::FX_PVB, 0x34);
    b.fx(reed[1], 12, 1, songcore::FX_PVB, 0x34);
    // Chains: two phrases, four bars.
    const int cRest = b.chain({rest, rest});
    const int cRide = b.chain({ride, ride}), cHat = b.chain({hat, hat});
    const int cKick = b.chain({kick, kick}), cSnare = b.chain({snare, snare});
    const int cBass = b.chain({bass[0], bass[1]}), cVibes = b.chain({vibes[0], vibes[1]});
    const int cReed = b.chain({reed[0], reed[1]}), cPad = b.chain({pad[0], pad[1]});
    s.arrange({
        {cRest, cRest, cRest, cRest, cBass, cVibes, cRest, cRest},     // intro: bass and vibes
        {cKick, cSnare, cRide, cHat, cBass, cVibes, cReed, cRest},      // the head
        {cKick, cSnare, cRide, cHat, cBass, cVibes, cReed, cPad},
        {cKick, cSnare, cRide, cHat, cBass, cVibes, cRest, cPad},       // vibes take it
        {cRest, cRest, cRide, cHat, cBass, cRest, cRest, cRest},        // bass and ride
        {cKick, cSnare, cRide, cHat, cBass, cVibes, cReed, cPad},       // the head again
        {cKick, cSnare, cRide, cHat, cBass, cVibes, cReed, cPad},
        {cRest, cRest, cRide, cRest, cBass, cVibes, cRest, cPad},       // tag
    });
    return s.finish(parts, out, "LATE-TRAIN");
}



// ── Sampling: a boom-bap flip of Satie's Gymnopédie No. 1 (Musopen, public domain) over a CC0 kit (VCSL).
// 88 BPM, swing 58. The piano is chopped on its own attacks (CUT slices: C-4 picks chop 0) and played two
// semitones down with ROOT A#3, so G maj7 / D maj7 become F maj7 / C maj7. ─────────────────────────────
int sampling(const fsys::path& out, const std::string& kit) {
    Sketch s;
    s.r.host.new_project();
    Project& p = s.p();
    p.name = "GYMNO FLIP";
    p.tempo = 88;
    p.swing = 58;
    p.reverbSize = 0x70;
    p.reverbFeedback = 0x70;
    p.delaySync = true;
    p.delayTime = 10;   // a dotted eighth
    p.delayFeedback = 0x40;
    // Slots: one per track, the extra drum sounds after them.
    enum { KICK, SNARE, HAT, CLAP, SUB, CHORDS, MELODY, THUMP, GHOST, RIM, SHAKER, CAJON };
    const struct { int slot; const char* file; } samples[] = {
        {KICK, "kick-bassdrum.wav"}, {SNARE, "snare.wav"}, {HAT, "hat-closed.wav"}, {CLAP, "clap.wav"},
        {CHORDS, "piano-gymnopedie-chops.wav"}, {MELODY, "piano-gymnopedie-chops.wav"},
        {GHOST, "snare-ghost.wav"}, {RIM, "rim.wav"}, {SHAKER, "shaker.wav"}, {CAJON, "cajon-low.wav"},
    };
    for (const auto& smp : samples)
        if (!s.r.host.load_sample(smp.slot, kit + "/" + smp.file)) { std::cerr << "missing " << smp.file << "\n"; return 1; }
    if (!s.r.host.load_instrument_preset(SUB, PACK + "Synths/01_Bass/Sub_Foundation/Sub_Foundation_Velvet_Tight.pti") ||
        !s.r.host.load_instrument_preset(THUMP, PACK + "Drums/01_Kicks-Sub/Punch_Kick/Punch_Kick_Deep.pti"))
        return 1;
    // The chops: where each bass note, chord and melody note of the opening starts (seconds, 22.05 kHz).
    const double cuts[] = {0.81, 2.39, 3.19, 4.90, 5.72, 7.39, 8.21, 9.87, 10.61, 11.28, 11.99,
                           12.77, 13.45, 14.13, 14.82, 15.56, 16.29, 17.10};
    for (const int slot : {CHORDS, MELODY}) {
        auto& ins = p.instruments[static_cast<size_t>(slot)];
        ins.sliceMarkers.clear();
        for (const double t : cuts) ins.sliceMarkers.push_back(static_cast<int64_t>((t - 0.01) * 22050));
        ins.slicingMode = 1;        // CUT: a chop ends where the next begins
        ins.root = Note{10, 3};     // A#3: everything two semitones down
        ins.transposeEnabled = false;
    }
    p.instruments[MELODY].delaySend = 0x40;
    p.instruments[MELODY].reverbSend = 0x40;
    p.instruments[CHORDS].reverbSend = 0x28;
    p.instruments[CLAP].reverbSend = 0x50;
    p.instruments[RIM].reverbSend = 0x40;
    p.instruments[SNARE].reverbSend = 0x20;

    Builder& b = s.b;
    const Note C4{0, 4};
    auto chop = [](int k) { return Note{k % 12, 4 + k / 12}; };   // C-4 + k picks chop k
    const int rest = b.phrase();
    p.phrases[static_cast<size_t>(rest)].steps[0].note = Note::OFF();

    // ── Drums, two bars: boom-bap. Kick on 1, the "a" of 2 and the "and" of 3; snare on 2 and 4, a hair late. ──
    int kick[2], thump[2], snare[2], hats[2], shaker[2], clap[2], brk[2], perc[2];
    const std::vector<std::vector<int>> kicks = {{0, 7, 10}, {0, 10, 13}};
    for (int bar = 0; bar < 2; ++bar) {
        kick[bar] = b.phrase();
        thump[bar] = b.phrase();
        for (const int r : kicks[static_cast<size_t>(bar)]) {
            b.put(kick[bar], r, KICK, C4, r ? 0x68 : 0x7F);
            b.put(thump[bar], r, THUMP, s.root(THUMP), r ? 0x60 : 0x78);
        }
        snare[bar] = b.phrase();
        for (const int r : {4, 12}) {
            b.put(snare[bar], r, SNARE, C4);
            b.fx(snare[bar], r, 1, songcore::FX_LAT, 0x01);
        }
        b.put(snare[bar], bar ? 11 : 15, GHOST, C4, 0x38);   // ghost notes lead into the next hit
        hats[bar] = b.phrase();
        shaker[bar] = b.phrase();
        for (int r = 0; r < 16; r += 2) {
            b.put(hats[bar], r, HAT, C4, r % 4 == 2 ? 0x68 : 0x48);
            b.put(shaker[bar], r, HAT, C4, r % 4 == 2 ? 0x68 : 0x48);
            b.put(shaker[bar], r + 1, SHAKER, C4, 0x40);
            b.fx(shaker[bar], r + 1, 1, songcore::FX_CHA, 0xA0);
        }
        if (bar) b.put(hats[bar], 15, HAT, C4, 0x30);
        clap[bar] = b.phrase();
        b.put(clap[bar], 4, CLAP, C4, 0x60);
        b.put(clap[bar], 12, CLAP, C4, 0x60);
        brk[bar] = b.phrase();   // the break: rims instead of the snare
        b.put(brk[bar], 4, RIM, C4, 0x60);
        b.put(brk[bar], 12, RIM, C4, 0x60);
        perc[bar] = b.phrase();  // and a cajon in place of the kick
        for (const int r : kicks[static_cast<size_t>(bar)]) b.put(perc[bar], r, CAJON, C4, 0x60);
    }
    // ── The flip, two bars: F (chops 0, 1) then C (chops 2, 3); bass note on 1, the chord pushed to row 03 and again. ──
    int chords[2];
    chords[0] = b.phrase();
    b.put(chords[0], 0, CHORDS, chop(0), 0x70);
    b.put(chords[0], 3, CHORDS, chop(1), 0x78);
    b.put(chords[0], 10, CHORDS, chop(1), 0x58);
    chords[1] = b.phrase();
    b.put(chords[1], 0, CHORDS, chop(2), 0x70);
    b.put(chords[1], 3, CHORDS, chop(3), 0x78);
    b.put(chords[1], 10, CHORDS, chop(3), 0x58);
    b.put(chords[1], 14, CHORDS, chop(1), 0x48);   // a pickup back into F
    // ── The hook, two bars: the melody's notes re-sequenced on the grid (E G F E, then B A B C). ──
    int hook[2];
    hook[0] = b.phrase();
    const int h0[][2] = {{0, 8}, {3, 9}, {6, 10}, {10, 11}};
    for (const auto& h : h0) b.put(hook[0], h[0], MELODY, chop(h[1]), 0x78);
    hook[1] = b.phrase();
    const int h1[][2] = {{0, 12}, {3, 13}, {6, 14}, {10, 15}, {14, 16}};
    for (const auto& h : h1) b.put(hook[1], h[0], MELODY, chop(h[1]), 0x70);
    // ── Sub bass on the roots, with a pickup into each chord. ──
    int sub[2];
    sub[0] = b.phrase();
    b.put(sub[0], 0, SUB, Note{5, 1});
    b.put(sub[0], 10, SUB, Note{5, 1}, 0x60);
    b.put(sub[0], 14, SUB, Note{7, 1}, 0x58);
    sub[1] = b.phrase();
    b.put(sub[1], 0, SUB, Note{0, 2});
    b.fx(sub[1], 0, 1, songcore::FX_PSL, 0x06);
    b.put(sub[1], 7, SUB, Note{0, 2}, 0x58);
    b.put(sub[1], 10, SUB, Note{0, 2}, 0x68);
    b.put(sub[1], 14, SUB, Note{4, 1}, 0x58);   // E leads back to F

    auto pair = [&](const int (&ph)[2]) { return b.chain({ph[0], ph[1], ph[0], ph[1]}); };
    const int cRest = b.chain({rest, rest, rest, rest});
    const int cKick = pair(kick), cThump = pair(thump), cSnare = pair(snare), cHats = pair(hats),
              cShaker = pair(shaker), cClap = pair(clap), cRims = pair(brk), cCajon = pair(perc),
              cChords = pair(chords), cHook = pair(hook), cSub = pair(sub);
    //            kick    snare   hats     clap    sub    chords   melody  thump
    s.arrange({
        {cRest, cRest, cRest, cRest, cRest, cChords, cRest, cRest},       // intro: the record alone
        {cKick, cSnare, cHats, cRest, cSub, cChords, cRest, cThump},       // verse: the beat drops
        {cKick, cSnare, cShaker, cRest, cSub, cChords, cRest, cThump},
        {cKick, cSnare, cShaker, cClap, cSub, cChords, cHook, cThump},     // hook
        {cKick, cSnare, cShaker, cClap, cSub, cChords, cHook, cThump},
        {cRest, cRims, cHats, cCajon, cRest, cChords, cHook, cRest},       // break: hands and rims
        {cKick, cSnare, cShaker, cClap, cSub, cChords, cHook, cThump},     // hook
        {cKick, cSnare, cShaker, cClap, cSub, cChords, cHook, cThump},
        {cRest, cRest, cHats, cRest, cRest, cChords, cRest, cRest},        // outro
    });
    //                    kick  snare  hats   clap   sub   chords melody thump
    const Part parts[8] = {{"k", -18}, {"s", -21}, {"h", -31}, {"c", -27}, {"b", -20}, {"p", -23}, {"m", -24}, {"t", -24}};
    if (const int rc = s.finish(parts, out, "GYMNO-FLIP")) return rc;

    // The song as it ships: a folder of its own with its own copy of every sample beside it, so chopping the
    // lessons' samples never changes the demo. The piano carries its chop points in its `cue ` chunk, since a
    // WAV's cue points replace a song's slice markers when it loads. Paths are bare file names: a song finds
    // files beside itself (songcore/media_path.h, as a COLLECTed song does).
    const fsys::path bundle = out / "Gymno Flip";
    fsys::create_directories(bundle);
    std::vector<int> cues;
    for (const auto m : p.instruments[CHORDS].sliceMarkers) cues.push_back(static_cast<int>(m));
    for (const auto& smp : samples) {
        const fsys::path to = bundle / smp.file;
        if (smp.slot == CHORDS) {
            if (!s.r.host.save_sample_wav(CHORDS, to.string(), cues, 0, false, 16)) { std::cerr << "piano not saved\n"; return 1; }
        } else if (smp.slot != MELODY) {
            fsys::copy_file(fsys::path(kit) / smp.file, to, fsys::copy_options::overwrite_existing);
        }
    }
    for (auto& ins : p.instruments)
        if (ins.sampleFilePath && ins.sampleFilePath->rfind("/@mutable/", 0) != 0)
            ins.sampleFilePath = fsys::path(*ins.sampleFilePath).filename().string();
    std::ofstream(bundle / "GYMNO-FLIP.ptp", std::ios::binary) << songcore::serialize_project(p);
    std::printf("bundle: %s (%zu chop points in the piano)\n", bundle.string().c_str(), cues.size());
    return 0;
}

// ── Digging: decode a recording (any format the engine reads), find its onsets, crop a part ──────
std::vector<float> decode_mono(const std::string& path, int& rate) {
    ptdec::PcmSink sink;
    rate = 0;
    const bool ok = path.size() > 4 && path.substr(path.size() - 4) == ".ogg" ? ptdec::decodeOggFile(path.c_str(), sink, rate)
                                                                               : ptdec::decodeFlacFile(path.c_str(), sink, rate);
    std::vector<float> m;
    if (!ok) {   // a PCM WAV: 16 or 24 bit, any channel count, mixed to mono
        std::ifstream in(path, std::ios::binary);
        std::vector<char> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        int ch = 0, bits = 0;
        for (size_t at = 12; at + 8 <= b.size();) {
            const std::string id(b.data() + at, 4);
            uint32_t len;
            std::memcpy(&len, b.data() + at + 4, 4);
            if (id == "fmt " && at + 24 <= b.size()) {
                ch = static_cast<uint8_t>(b[at + 10]);
                std::memcpy(&rate, b.data() + at + 12, 4);
                bits = static_cast<uint8_t>(b[at + 22]);
            } else if (id == "data" && ch > 0 && (bits == 16 || bits == 24)) {
                const size_t bps = static_cast<size_t>(bits / 8), frames = std::min<size_t>(len, b.size() - at - 8) / (bps * ch);
                const unsigned char* d = reinterpret_cast<const unsigned char*>(b.data() + at + 8);
                for (size_t f = 0; f < frames; ++f) {
                    double sum = 0;
                    for (int c = 0; c < ch; ++c) {
                        const unsigned char* x = d + (f * ch + c) * bps;
                        const int32_t v = bits == 16 ? static_cast<int16_t>(x[0] | x[1] << 8)
                                                     : (static_cast<int32_t>(x[0] << 8 | x[1] << 16 | x[2] << 24) >> 8);
                        sum += v / (bits == 16 ? 32768.0 : 8388608.0);
                    }
                    m.push_back(static_cast<float>(sum / ch));
                }
                return m;
            }
            at += 8 + len + (len & 1);
        }
        return m;
    }
    m.resize(static_cast<size_t>(sink.frames()));
    for (int64_t i = 0; i < sink.frames(); ++i)
        m[static_cast<size_t>(i)] = sink.stereo() ? 0.5f * (sink.left()[i] + sink.right()[i]) : sink.left()[i];
    return m;
}

// The lowest strong period between 55 and 1000 Hz, by autocorrelation: a rough bass note.
double pitch_hz(const std::vector<float>& m, size_t at, int rate) {
    const size_t n = 4096;
    if (at + n + rate / 55 >= m.size()) return 0;
    double best = 0;
    int bestLag = 0;
    for (int lag = rate / 1000; lag <= rate / 55; ++lag) {
        double c = 0, e = 0;
        for (size_t i = 0; i < n; ++i) { c += m[at + i] * m[at + i + lag]; e += m[at + i] * m[at + i]; }
        const double r = e > 0 ? c / e : 0;
        if (r > best * 1.02) { best = r; bestLag = lag; }   // the longest lag that is clearly as good wins
    }
    return bestLag ? double(rate) / bestLag : 0;
}

std::string note_name(double hz) {
    if (hz <= 0) return "---";
    static const char* names[] = {"C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"};
    const int midi = static_cast<int>(std::lround(69 + 12 * std::log2(hz / 440.0)));
    return std::string(names[midi % 12]) + std::to_string(midi / 12 - 1);
}

int onsets(const std::string& path, double until) {
    int rate;
    const std::vector<float> m = decode_mono(path, rate);
    if (m.empty()) { std::cerr << "cannot decode " << path << "\n"; return 1; }
    const size_t hop = static_cast<size_t>(rate / 100);   // 10 ms
    std::vector<double> env;
    for (size_t i = 0; i + hop <= m.size() && i < until * rate; i += hop) {
        double e = 0;
        for (size_t k = 0; k < hop; ++k) e += double(m[i + k]) * m[i + k];
        env.push_back(std::sqrt(e / hop));
    }
    std::printf("%s: %.1f s at %d Hz\n", path.c_str(), m.size() / double(rate), rate);
    size_t last = 0;
    for (size_t i = 5; i < env.size(); ++i) {
        double before = 0;
        for (size_t k = i - 5; k < i; ++k) before += env[k];
        before /= 5;
        if (env[i] > 0.01 && env[i] > before * 1.6 && i - last > 15) {
            last = i;
            const size_t at = i * hop;
            std::printf("%7.2f s  level %.3f  low note %s\n", at / double(rate), env[i], note_name(pitch_hz(m, at + rate / 20, rate)).c_str());
        }
    }
    return 0;
}

int crop(const std::string& path, double from, double to, const std::string& out, int outRate = 0, double fadeOut = 0.005) {
    int rate;
    std::vector<float> m = decode_mono(path, rate);
    if (outRate > 0 && rate == 2 * outRate) {   // halve the rate: average pairs, a gentle low-pass
        std::vector<float> h(m.size() / 2);
        for (size_t i = 0; i < h.size(); ++i) h[i] = 0.5f * (m[2 * i] + m[2 * i + 1]);
        m.swap(h);
        rate = outRate;
    }
    const size_t a = static_cast<size_t>(from * rate), b = std::min(m.size(), static_cast<size_t>(to * rate));
    if (m.empty() || a >= b) { std::cerr << "nothing to crop\n"; return 1; }
    float peak = 0;   // normalised: the loudest point at -1 dBFS, as a sampler's NORMALIZE does
    for (size_t i = a; i < b; ++i) peak = std::max(peak, std::fabs(m[i]));
    const double norm = peak > 0 ? 0.891 / peak : 1;
    std::vector<int16_t> pcm;
    const size_t fade = static_cast<size_t>(rate / 200);   // 5 ms in and out, no clicks
    for (size_t i = a; i < b; ++i) {
        double g = 1;
        if (i - a < fade) g = double(i - a) / fade;
        const size_t tail = static_cast<size_t>(fadeOut * rate);
        if (b - i < tail) g = std::min(g, double(b - i) / tail);
        pcm.push_back(static_cast<int16_t>(std::clamp(m[i] * g * norm, -1.0, 1.0) * 32767));
    }
    std::ofstream f(out, std::ios::binary);
    auto u32 = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto u16 = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    const uint32_t bytes = static_cast<uint32_t>(pcm.size() * 2);
    f.write("RIFF", 4); u32(36 + bytes); f.write("WAVEfmt ", 8); u32(16); u16(1); u16(1);
    u32(static_cast<uint32_t>(rate)); u32(static_cast<uint32_t>(rate * 2)); u16(2); u16(16);
    f.write("data", 4); u32(bytes);
    f.write(reinterpret_cast<const char*>(pcm.data()), bytes);
    std::printf("%s: %.2f s\n", out.c_str(), pcm.size() / double(rate));
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "onsets" && argc >= 3) return onsets(argv[2], argc > 3 ? std::atof(argv[3]) : 60);
    if (mode == "crop" && argc >= 6)
        return crop(argv[2], std::atof(argv[3]), std::atof(argv[4]), argv[5], argc > 6 ? std::atoi(argv[6]) : 0, argc > 7 ? std::atof(argv[7]) : 0.005);
    if (argc == 3 && !fsys::exists(argv[2])) {
        if (mode == "upbeat") return upbeat(argv[2]);
        if (mode == "lofi") return lofi(argv[2]);
        if (mode == "citypop") return citypop(argv[2]);
        if (mode == "jazz") return jazz(argv[2]);
    }
    if (mode == "sampling" && argc == 4 && !fsys::exists(argv[2])) return sampling(argv[2], argv[3]);
    {
    }
    if (mode == "garage" && argc == 3 && !fsys::exists(argv[2])) return garage(argv[2], true);
    if (mode == "garage-novox" && argc == 3 && !fsys::exists(argv[2])) return garage(argv[2], false);
    if (mode == "audition" && argc == 4) return audition(argv[2], argv[3]);
    if (mode == "song" && argc == 3 && !fsys::exists(argv[2])) return song(argv[2]);
    std::cerr << "usage: demo-song audition <pack folder> <note|root>\n       demo-song song <new directory>\n";
    return 2;
}
