// The sample editor's hit finder (onset-detector.h, specs/slicer-enhancements.md phase 1): the lesson
// piano, four made-up recordings with known hits (drums, piano, pads, voice), COUNT, silence, a held tone, the time.
#include "onset-detector.h"
#include "slicer_sounds.h"
#include "audio-engine.h"
#include "songcore/project_io.h"
#include "songcore/scheduler.h"
#include "ui/input_dispatcher.h"
#include "ui/modules/sample_editor.h"
#include "ui/std_filesystem.h"

#include <filesystem>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#ifndef PT_TREE
#error "PT_TREE must name the source tree (for the piano fixture)"
#endif

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

// A 16-bit PCM mono WAV, as the fixture is.
std::vector<float> read_wav(const char* path, int& rate) {
    std::vector<float> out;
    FILE* f = std::fopen(path, "rb");
    if (!f) return out;
    std::vector<unsigned char> d;
    unsigned char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + n);
    std::fclose(f);
    for (size_t p = 12; p + 8 <= d.size();) {
        uint32_t size;
        std::memcpy(&size, &d[p + 4], 4);
        if (!std::memcmp(&d[p], "fmt ", 4) && p + 16 <= d.size()) std::memcpy(&rate, &d[p + 12], 4);
        if (!std::memcmp(&d[p], "data", 4))
            for (size_t i = 0; i + 2 <= size && p + 8 + i + 2 <= d.size(); i += 2) {
                int16_t s;
                std::memcpy(&s, &d[p + 8 + i], 2);
                out.push_back(s / 32768.f);
            }
        p += 8 + size + (size & 1);
    }
    return out;
}

// 16-bit PCM mono at 44.1 kHz, peak at 90 % (as the test WAVs on disk).
void write_wav(const std::string& path, const std::vector<float>& pcm) {
    float peak = 0.f;
    for (const float v : pcm) peak = std::max(peak, std::fabs(v));
    const float gain = peak > 0.f ? .9f / peak : 1.f;
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    const uint32_t bytes = uint32_t(pcm.size() * 2), riff = 36 + bytes, fmtSize = 16, rate = 44100, rateBytes = 88200;
    const uint16_t pcmTag = 1, channels = 1, align = 2, bits = 16;
    std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f);
    std::fwrite(&fmtSize, 4, 1, f); std::fwrite(&pcmTag, 2, 1, f); std::fwrite(&channels, 2, 1, f);
    std::fwrite(&rate, 4, 1, f); std::fwrite(&rateBytes, 4, 1, f); std::fwrite(&align, 2, 1, f);
    std::fwrite(&bits, 2, 1, f); std::fwrite("data", 1, 4, f); std::fwrite(&bytes, 4, 1, f);
    for (const float v : pcm) {
        const int16_t q = int16_t(std::lround(std::clamp(v * gain, -1.f, 1.f) * 32767));
        std::fwrite(&q, 2, 1, f);
    }
    std::fclose(f);
}

std::vector<int> find(const std::vector<float>& pcm, int rate, int type, int sens, int count = 0) {
    pt::OnsetRequest rq;
    rq.end = static_cast<int>(pcm.size());
    rq.rate = rate;
    rq.type = type;
    rq.sensitivity = sens;
    rq.count = count;
    return pt::find_onsets(pt::OnsetSource{pcm.data(), nullptr, 0, static_cast<int>(pcm.size())}, rq, 128);
}

double nearest(const std::vector<int>& hits, int rate, double t) {
    double best = 1e9;
    for (const int h : hits) best = std::min(best, std::fabs(h / double(rate) - t));
    return best;
}
} // namespace

int main(int argc, char** argv) {
    // ── The lesson piano: Gymno Flip's 18 chops, where each note of the opening starts (demo_song.cpp). ──
    int rate = 0;
    const auto piano = read_wav(PT_TREE "/tests/studio/fixtures/piano-gymnopedie-chops.wav", rate);
    check(rate == 22050 && piano.size() > size_t(rate) * 19, "the piano fixture loads");
    const double cuts[] = {0.81, 2.39, 3.19, 4.90, 5.72, 7.39, 8.21, 9.87, 10.61, 11.28, 11.99,
                           12.77, 13.45, 14.13, 14.82, 15.56, 16.29, 17.10};

    const auto t0 = std::chrono::steady_clock::now();
    const auto hits = find(piano, rate, pt::ONSET_TONAL, 64);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("      TONAL at SENS 40: %zu hits in %.0f ms\n", hits.size(), ms);
    int found = 0, stray = 0;
    for (const double c : cuts) found += nearest(hits, rate, c) < .03;
    for (const int h : hits) {
        const double t = h / double(rate);
        if (t < cuts[0] - .1 || t > 17.5) continue;   // past the 18 chops the piece goes on: real notes
        bool near = false;
        for (const double c : cuts) near = near || std::fabs(t - c) < .03;
        stray += !near;
    }
    check(found == 18, "TONAL: every chop point has a hit within 30 ms");
    check(stray == 0, "TONAL: no hit inside the opening that is not a note start");
    check(hits.size() >= 16 && hits.size() <= 22, "TONAL: 16-22 hits on the whole 20 s (was 93)");

    const auto eight = find(piano, rate, pt::ONSET_TONAL, 64, 8);
    int eightNear = 0;
    for (const int h : eight)
        for (const double c : cuts)
            if (std::fabs(h / double(rate) - c) < .03) { ++eightNear; break; }
    check(eight.size() == 8, "COUNT 08: exactly 8 hits");
    check(eightNear == 8, "COUNT 08: all 8 on note starts");
    check(ms < 2000, "a 20 s scan takes under 2 s");

    // ── Four made-up recordings with every hit placed by hand (slicer_sounds.h): the score at each SENS. ──
    using namespace slicer_sounds;
    const Sound sounds[] = {slicer_sounds::drums(), slicer_sounds::piano(), slicer_sounds::pads(),
                            slicer_sounds::voice()};
    std::printf("      found / real, wrong cuts, mean and worst timing (- = cut before the hit)\n");
    Score at40[4][2];
    for (int i = 0; i < 4; ++i) {
        const Sound& s = sounds[i];
        std::printf("      %s: %zu hits, right within %.0f ms (%s)\n", s.name.c_str(), s.hits.size(),
                    s.tolerance * 1000, s.notes.c_str());
        for (const int type : {pt::ONSET_DRUMS, pt::ONSET_TONAL}) {
            std::printf("        %s", type ? "TONAL" : "DRUMS");
            for (const int sens : {0, 64, 128, 192, 255}) {
                const Score sc = score(s, find(s.pcm, kRate, type, sens));
                if (sens == 64) at40[i][type] = sc;
                std::printf(" | %02X: %2d/%zu %2d wrong %+3.0f/%2.0f ms", sens, sc.found, s.hits.size(), sc.extra,
                            sc.meanMs, sc.worstMs);
            }
            std::printf("\n");
        }
    }
    check(at40[0][0].found == 22 && at40[0][0].extra == 0, "DRUMS on drums at SENS 40: all 22 hits, none wrong");
    check(at40[0][1].found >= 20 && at40[0][1].extra == 0, "TONAL on drums at SENS 40: no wrong cuts (the roll merges)");
    check(at40[1][1].found == 14 && at40[1][1].extra == 0, "TONAL on piano at SENS 40: all 14 notes, none wrong");
    check(score(sounds[1], find(sounds[1].pcm, kRate, pt::ONSET_TONAL, 0)).found < 14,
          "SENS 00 keeps only the clearest piano notes");
    check(at40[2][1].found >= 3 && at40[2][1].extra == 0, "TONAL on pads at SENS 40: 3+ of 4 chord changes, none wrong");
    check(at40[3][1].found == 7 && at40[3][1].extra == 0, "TONAL on voice at SENS 40: all 7 notes, none wrong");

    // ── Nothing to find: silence and a held tone. ──
    const std::vector<float> silence(size_t(kRate) * 3, 0.f);
    std::vector<float> tone(size_t(kRate) * 3);
    for (size_t i = 0; i < tone.size(); ++i) tone[i] = .5f * std::sin(6.2831853f * 440.f * i / kRate);
    for (const int type : {pt::ONSET_DRUMS, pt::ONSET_TONAL}) {
        check(find(silence, kRate, type, 255).empty(), type ? "TONAL: no hits in silence" : "DRUMS: no hits in silence");
        check(find(tone, kRate, type, 255).empty(), type ? "TONAL: no hits in a held tone" : "DRUMS: no hits in a held tone");
    }

    // ── The app's own path: each sound saved as a 16-bit WAV, loaded into an instrument, FIND HITS through
    //    the engine with SNAP on, as the SAMPLE EDITOR does. Every real hit and every cut is listed. ──
    {
        const auto dir = std::filesystem::path(argc > 1 ? std::string(argv[1])
                                                        : std::filesystem::temp_directory_path().string()) /
                         "ptslicer-wav";
        std::filesystem::create_directories(dir);
        auto engine = std::make_unique<AudioEngine>();
        songcore::SongcoreHost host(engine.get(), 48000);
        host.push_project(songcore::serialize_project(songcore::make_default_project()));
        const int types[] = {pt::ONSET_DRUMS, pt::ONSET_TONAL, pt::ONSET_TONAL, pt::ONSET_TONAL};
        for (int i = 0; i < 4; ++i) {
            const Sound& s = sounds[i];
            const auto path = (dir / (s.name + ".wav")).string();
            write_wav(path, s.pcm);
            check(host.load_sample(0, path), "the WAV loads into an instrument");
            AudioEngine::TransientScan scan;
            scan.first = 0;
            scan.end = -1;
            scan.sourceMode = 0;
            scan.snap = true;
            scan.type = types[i];
            const auto cuts = host.detect_transients(0, 64, scan);
            const Score sc = score(s, cuts);
            std::printf("      in the app, %s at SENS 40: %d/%zu, %d wrong, timing %+.0f/%.0f ms\n",
                        types[i] ? "TONAL" : "DRUMS", sc.found, s.hits.size(), sc.extra, sc.meanMs, sc.worstMs);
            for (const double h : s.hits) {
                double best = 1e9;
                for (const int c : cuts) best = std::fabs(c / double(kRate) - h) < std::fabs(best) ? c / double(kRate) - h : best;
                std::printf("        hit %6.3f s: %s\n", h,
                            std::fabs(best) <= s.tolerance ? (std::to_string(int(std::lround(best * 1000))) + " ms").c_str() : "MISSED");
            }
            for (const int c : cuts) {
                bool real = false;
                for (const double h : s.hits) real = real || std::fabs(c / double(kRate) - h) <= s.tolerance;
                if (!real) std::printf("        cut %6.3f s: WRONG (no hit there)\n", c / double(kRate));
            }
            check(sc.found == at40[i][types[i]].found && sc.extra == at40[i][types[i]].extra,
                  "the app's path scores the same as the finder alone");
            // Never into the note: 5 ms for drums and piano; a sung note and a pad chord fade in over 40
            // and 300 ms, so a cut a little into that fade loses nothing you hear.
            const double lateLimit = i == 2 ? 20 : i == 3 ? 10 : 5;
            std::printf("        latest cut %.0f ms after its hit (limit %.0f), earliest %.0f ms before\n", sc.lateMs,
                        lateLimit, sc.earlyMs);
            check(sc.lateMs <= lateLimit, "no cut lands inside its note (beyond the limit for fade-ins)");
            // Early keeps a little of the last note's tail; pads crossfade, so their limit is wider.
            check(sc.earlyMs <= (i == 2 ? 60 : 15), "no cut lands far before its hit (15 ms, pads 60 ms)");
        }
    }

    // ── Fixing the found cuts by hand, through the real dispatcher. ──
    {
        using namespace pt::ui;
        const auto dir = std::filesystem::path(argc > 1 ? std::string(argv[1])
                                                        : std::filesystem::temp_directory_path().string()) /
                         "ptslicer-edit";
        std::filesystem::create_directories(dir);
        auto engine = std::make_unique<AudioEngine>();
        songcore::SongcoreHost host(engine.get(), 48000);
        host.push_project(songcore::serialize_project(songcore::make_default_project()));
        AppState app;
        app.project = &host.edit_project();
        app.currentScreen = ScreenType::SAMPLE_EDITOR;
        StdFileSystem fs(dir.string());
        InputDispatcher dispatch(app, host, fs);
        auto& e = app.sampleEditor;
        e.totalFrames = 192000;
        e.sampleRate = 48000;
        e.sliceMethod = SampleEditorModule::SLICE_TRANSIENT;
        e.transientMarkers = {24000, 48000, 96000};
        e.transientScanReady = true;
        SampleEditorModule module;
        e.cursorRow = 10;
        e.cursorCol = 3;
        module.handle_input(e, {ActionType::SET_VALUE, 1});
        check(e.sliceCount == 4, "COUNT: one step up from -- is the hits found plus one");
        e.sliceCount = 0;
        e.transientMarkers = {24000, 48000, 96000};   // a COUNT change asks for a new scan; this stands in for it
        e.transientScanReady = true;
        e.cursorRow = 11;
        e.cursorCol = 1;
        e.sliceIndex = 2;   // the slice that starts on the found cut at 48000
        dispatch.on_a_b();
        check(e.marker_count() == 2 && e.marker_position(1) == 96000, "TRANSIENT: A+B on a found cut deletes it");
        check(e.sliceMethod == SampleEditorModule::SLICE_MANUAL && e.toolMessage == "YOUR MARKS NOW / MODE MANUAL",
              "deleting hands the cuts over: MODE turns MANUAL and says so");
        e.sliceIndex = 1;
        dispatch.on_a_b();
        check(e.marker_count() == 1 && e.marker_position(0) == 96000, "MANUAL: A+B on a found cut still deletes it");

        // ADD @S, pressed as the controller mapper does: press (deferred), maybe A+arrows, release.
        const auto fresh = [&] {
            e = SampleEditorState{};
            e.totalFrames = 192000;
            e.sampleRate = 48000;
            e.snapEnabled = false;
            e.sliceMethod = SampleEditorModule::SLICE_TRANSIENT;
            e.transientMarkers = {48000, 96000};
            e.transientScanReady = true;
            e.sliceIndex = 1;   // 48000..96000
            e.selectionStart = 48000;
            e.selectionEnd = 96000;
            e.cursorRow = SampleEditorModule::TO_INST_ROW;
            e.cursorCol = 0;
        };
        const auto click = [&] {
            dispatch.on_a_deferred();
            dispatch.on_button_a();
            dispatch.on_a_released();
        };
        fresh();
        click();
        check(e.placingCut && e.pendingCut == 72000 && e.marker_count() == 2,
              "ADD MARK tapped: the line stays up in the middle of the slice, nothing marked yet");
        dispatch.on_dpad_right();
        check(e.pendingCut > 72000 && e.cursorRow == SampleEditorModule::TO_INST_ROW && e.cursorCol == 0,
              "ADD MARK placing: the D-pad moves the line, not the cursor");
        const int64_t placedAt = e.pendingCut;
        click();
        check(e.marker_count() == 3 && e.marker_position(1) == placedAt && e.sliceIndex == 2 && !e.placingCut && e.pendingCut < 0,
              "ADD MARK placing: A places the mark where the line is, the cursor on it");
        check(e.sliceMethod == SampleEditorModule::SLICE_MANUAL, "ADD MARK: the marks become the user's");
        e.cursorRow = 14;
        e.cursorCol = 5;
        dispatch.on_button_a();
        check(e.marker_count() == 2 && e.sliceMethod == SampleEditorModule::SLICE_TRANSIENT,
              "UNDO after ADD MARK: the mark goes and MODE comes back");
        fresh();
        click();
        dispatch.on_button_b();
        check(!e.placingCut && e.pendingCut < 0 && e.marker_count() == 2 && app.currentScreen == ScreenType::SAMPLE_EDITOR,
              "ADD MARK placing: B drops the line and stays in the editor");
        fresh();
        dispatch.on_a_deferred();
        check(e.pendingCut == 72000 && e.marker_count() == 2, "ADD MARK held: a pending line shows, nothing marked yet");
        dispatch.on_a_right();
        dispatch.on_a_up();
        const int64_t moved = e.pendingCut;
        check(moved > 72000 && e.marker_count() == 2, "ADD MARK held: A+arrows move the line");
        dispatch.on_a_released();
        check(e.marker_count() == 3 && e.marker_position(1) == moved && e.pendingCut < 0,
              "ADD MARK held and moved: the release places it");
        fresh();
        dispatch.on_a_deferred();
        dispatch.on_a_b();
        dispatch.on_a_released();
        check(e.marker_count() == 2 && e.pendingCut < 0 && !e.placingCut, "ADD MARK held: B drops the line, no mark");
        fresh();
        e.selectionStart = 60000;   // S moved inside the slice
        click();
        click();
        check(e.marker_count() == 3 && e.marker_position(1) == 60000, "ADD MARK with S inside a slice: the line starts at S");
        fresh();
        dispatch.on_a_deferred();
        dispatch.on_a_released(true);
        check(e.marker_count() == 2 && e.pendingCut < 0, "ADD MARK hold taken by another button: no mark");
        // Dragging a slice's start is one UNDO step, however many presses it took.
        fresh();
        e.cursorRow = 11;
        e.cursorCol = 1;
        e.sliceIndex = 1;
        dispatch.on_a_right();
        dispatch.on_a_right();
        dispatch.on_a_released();
        check(e.marker_position(0) != 48000, "START dragged");
        e.cursorRow = 14;
        e.cursorCol = 5;
        dispatch.on_button_a();
        check(e.marker_position(0) == 48000, "UNDO after a drag: the mark is back where the drag began");

        // FIT on slice 00 zooms to slice 00, as on any other slice.
        fresh();
        e.cursorRow = 11;
        e.cursorCol = 0;
        module.handle_input(e, {ActionType::SET_VALUE, 0});
        check(e.sliceIndex == 0 && e.selectionStart == 0 && e.selectionEnd == 48000, "stepping to slice 00 selects it");
        e.cursorRow = 9;
        e.cursorCol = 0;
        dispatch.on_button_a();
        std::printf("        FIT on slice 00: zoom %d, view %lld..%lld\n", e.zoomLevel, (long long)e.view_start(), (long long)e.view_end());
        check(e.zoomLevel > 0 && e.view_start() == 0 && e.view_end() >= 48000 && e.view_end() < 192000, "FIT on slice 00 zooms to it");
        fresh();   // as the editor opens: on slice 00, the whole sample selected
        e.sliceIndex = 0;
        e.selectionStart = 0;
        e.selectionEnd = e.totalFrames;
        e.page = SampleEditorModule::PAGE_SLICE;
        e.cursorRow = 9;
        e.cursorCol = 0;
        dispatch.on_button_a();
        check(e.zoomLevel > 0 && e.view_start() == 0 && e.view_end() < 192000, "FIT on the SLICE page fits slice 00 even with all selected");

        // Picks (EDIT): the picking mode, B, a long B, the group move of starts, and what drops them.
        fresh();
        e.page = SampleEditorModule::PAGE_EDIT;
        e.cursorRow = SampleEditorModule::PICK_ROW;
        e.cursorCol = 0;
        dispatch.on_button_a();
        check(e.picking && e.pickCursor == 1, "PICK SLICES: the mode opens on the slice you are on");
        dispatch.on_button_a();
        dispatch.on_dpad_right();
        dispatch.on_button_a();
        check(e.picks == std::vector<int>({1, 2}) && e.picking, "picking: A picks, the D-pad moves without picking");
        dispatch.on_dpad_left();
        dispatch.on_button_a();
        check(!e.picking && e.picks.size() == 2, "picking: A on a picked slice ends the mode, the picks kept");
        dispatch.on_button_a();   // the cursor is still on PICK SLICES: back in, with the picks
        dispatch.on_dpad_left();  // slice 00, not picked
        dispatch.on_button_b();
        check(e.picks == std::vector<int>({1}), "picking: B on an unpicked slice unpicks the last pick");
        dispatch.on_dpad_right();
        dispatch.on_button_b();
        check(e.picks.empty() && e.picking, "picking: B on a picked slice unpicks it");
        dispatch.on_button_b();
        check(!e.picking, "picking: B with nothing picked leaves the mode");
        dispatch.on_button_a();
        dispatch.on_button_a();
        dispatch.on_dpad_right();
        dispatch.on_button_a();
        check(dispatch.on_b_held() && e.picks.empty() && e.picking, "picking: a long B clears every pick and stays");
        dispatch.on_button_a();
        dispatch.on_dpad_left();
        dispatch.on_button_a();
        dispatch.on_r_right();
        check(!e.picking && e.picks.size() == 2 && e.page == SampleEditorModule::PAGE_FX,
              "picking: changing page leaves the mode and keeps the picks");
        e.page = SampleEditorModule::PAGE_SLICE;
        e.cursorRow = 11;
        e.cursorCol = 1;
        e.sliceIndex = 1;
        dispatch.on_a_right();
        dispatch.on_a_released();
        check(e.marker_position(0) > 48000 && e.marker_position(1) - e.marker_position(0) == 48000 && e.picks.size() == 2,
              "START on a picked slice moves every picked start by the same amount, picks kept");
        e.cursorRow = 12;
        e.cursorCol = 3;
        dispatch.on_button_a();
        check(e.picks.empty() && e.selectionEnd == e.totalFrames, "SEL ALL drops the picks");

        // Edits on picks, on real audio: SILENCE only the picked slices (one UNDO), then DEL them.
        {
            std::vector<float> noise(192000);
            uint32_t seed = 7;
            for (float& v : noise) { seed = seed * 1664525u + 1013904223u; v = float(int(seed >> 9) % 2000 - 1000) / 1000.f; }
            const auto wav = (dir / "picks.wav").string();
            write_wav(wav, noise);
            check(host.load_sample(0, wav) && host.sample_length(0) == 192000, "the picks WAV loads");
            fresh();
            e.instrumentId = 0;
            e.picks = {0, 2};
            e.page = SampleEditorModule::PAGE_EDIT;
            e.cursorRow = 14;
            e.cursorCol = 3;   // SILENCE
            dispatch.on_button_a();
            check(host.sample_level_peak(0, 0, 48000) == 0.f && host.sample_level_peak(0, 96000, 192000) == 0.f &&
                  host.sample_level_peak(0, 48000, 96000) > 0.f, "SILENCE on picks: only the picked slices go quiet");
            e.cursorCol = 5;   // UNDO
            dispatch.on_button_a();
            check(host.sample_level_peak(0, 0, 48000) > 0.f && host.sample_level_peak(0, 96000, 192000) > 0.f,
                  "one UNDO brings every picked slice back");
            {   // UNDO steps back through several edits, marks included; REDO steps forward; a new edit ends REDO.
                e.picks.clear();
                e.page = SampleEditorModule::PAGE_EDIT;
                e.selectionStart = 0; e.selectionEnd = 1000;
                e.cursorRow = 14; e.cursorCol = 3;   // SILENCE 0..1000
                dispatch.on_button_a();
                e.selectionStart = 50000; e.selectionEnd = 51000;
                dispatch.on_button_a();               // SILENCE 50000..51000
                e.manualMarkers = {}; e.sliceMethod = SampleEditorModule::SLICE_MANUAL;
                e.manualKeyMethod = e.sliceMethod; e.manualKeyParam = 0;
                e.selectionStart = 30000;
                e.cursorRow = SampleEditorModule::TO_INST_ROW; e.cursorCol = 0;
                dispatch.on_button_a();               // ADD MARK at 30000
                const bool edited = host.sample_level_peak(0, 0, 1000) == 0.f && host.sample_level_peak(0, 50000, 51000) == 0.f &&
                                    e.marker_count() == 1;
                e.cursorRow = 14; e.cursorCol = 5;
                dispatch.on_button_a(); dispatch.on_button_a(); dispatch.on_button_a();   // UNDO x3
                const bool undone = host.sample_level_peak(0, 0, 1000) > 0.f && host.sample_level_peak(0, 50000, 51000) > 0.f &&
                                    e.marker_count() == 0;
                check(edited && undone, "three UNDOs take back a mark and two edits, newest first");
                e.cursorCol = SampleEditorModule::REDO_COL;
                dispatch.on_button_a(); dispatch.on_button_a();   // REDO x2: the two SILENCEs
                check(host.sample_level_peak(0, 0, 1000) == 0.f && host.sample_level_peak(0, 50000, 51000) == 0.f && e.marker_count() == 0,
                      "REDO brings the edits back, in order");
                dispatch.on_button_a();               // REDO: the mark
                check(e.marker_count() == 1 && e.marker_position(0) == 30000, "REDO brings the mark back");
                e.cursorCol = 5;
                dispatch.on_button_a();               // UNDO the mark
                e.cursorCol = 4;                      // REVERSE: a new edit
                e.selectionStart = 0; e.selectionEnd = 2000;
                dispatch.on_button_a();
                e.cursorCol = SampleEditorModule::REDO_COL;
                dispatch.on_button_a();
                check(e.marker_count() == 0 && e.toolMessage == "NOTHING TO REDO", "a new edit ends REDO");
                e.cursorCol = 5;
                for (int k = 0; k < 3; ++k) dispatch.on_button_a();   // back to the start for the steps below
                e.sliceMethod = SampleEditorModule::SLICE_TRANSIENT;
                e.manualMarkers.clear();
                e.manualKeyMethod = e.manualKeyParam = -1;
            }
            e.transientMarkers = {48000, 96000};   // the app rescans after an UNDO; this stands in for it
            e.transientScanReady = true;
            {   // FX APPLY on a pick: DRIVE changes slice 00 only
                const float before0 = host.sample_level_peak(0, 0, 48000), before1 = host.sample_level_peak(0, 48000, 96000);
                e.picks = {0};
                e.fxType = SampleEditorModule::FX_DRIVE;
                e.fxValue = 0xFF;
                e.cursorRow = 16;
                e.cursorCol = 2;
                dispatch.on_button_a();
                check(host.sample_level_peak(0, 0, 48000) != before0 && host.sample_level_peak(0, 48000, 96000) == before1,
                      "FX APPLY on picks: the picked slice changes, the rest is untouched");
                e.cursorRow = 14;
                e.cursorCol = 5;
                dispatch.on_button_a();
            }
            e.transientMarkers = {48000, 96000};   // the app rescans after an UNDO; this stands in for it
            e.transientScanReady = true;
            e.picks = {1};
            e.cursorRow = 13;
            e.cursorCol = 5;   // DEL
            dispatch.on_button_a();
            check(host.sample_length(0) == 144000 && e.marker_count() == 1 && e.marker_position(0) == 48000 && e.picks.empty(),
                  "DEL on picks: the picked slice goes, the others keep their mark");
            e.cursorRow = 13;
            e.cursorCol = 0;   // CROP refuses picks
            e.picks = {0};
            dispatch.on_button_a();
            check(host.sample_length(0) == 144000 && e.toolMessage == "NEEDS ONE RANGE: CLEAR PICKS FIRST",
                  "CROP with picks: refused, it needs one range");
            // XFADE: the selection's end is blended into its start and cut off; UNDO puts it back.
            e.picks.clear();
            e.selectionStart = 0;
            e.selectionEnd = 96000;
            e.xfadeIndex = 2;   // 50 ms at the WAV's own rate
            const int fade = e.sampleRate * 50 / 1000;
            const float tailBefore = host.sample_level_peak(0, 96000 - fade, 96000);
            e.cursorRow = 15;
            e.cursorCol = SampleEditorModule::XFADE_COL;
            dispatch.on_button_a();
            check(host.sample_length(0) == 144000 - fade && e.selectionEnd == 96000 - fade && tailBefore > 0.f,
                  "XFADE 50 ms: the loop is 50 ms shorter, its end blended into its start");
            e.cursorRow = 14;
            e.cursorCol = 5;
            dispatch.on_button_a();
            check(host.sample_length(0) == 144000, "UNDO puts the crossfaded loop back");
            e.selectionStart = 0;
            e.selectionEnd = 3000;   // too short for 50 ms both ways
            e.cursorRow = 15;
            e.cursorCol = SampleEditorModule::XFADE_COL;
            dispatch.on_button_a();
            check(host.sample_length(0) == 144000 && e.toolMessage == "SELECT A LOOP TWICE AS LONG AS XFADE",
                  "XFADE on a selection shorter than twice its length is refused");
        }

        // AUDITION: A switches it; stepping SLICE still steps (and plays the slice when ON).
        fresh();
        e.cursorRow = 11;
        e.cursorCol = SampleEditorModule::AUDITION_COL;
        dispatch.on_button_a();
        check(!e.sliceAudition, "AUDITION: A turns it OFF");
        dispatch.on_button_a();
        check(e.sliceAudition, "AUDITION: A turns it back ON");
        e.cursorCol = 0;
        e.sliceIndex = 0;
        dispatch.on_a_right();
        check(e.sliceIndex == 1 && e.selectionStart == 48000 && e.selectionEnd == 96000, "SLICE stepped: the next slice, selected");

        // SLICE PITCH and SLICE PAN: on the instrument, kept with their slices, saved in the song.
        fresh();
        app.project->instruments[0].sliceSettings.clear();
        e.sliceSettings.clear();
        e.cursorRow = 11;
        e.cursorCol = SampleEditorModule::SLICE_PITCH_COL;
        e.sliceIndex = 1;
        dispatch.on_a_right();
        dispatch.on_a_right();
        e.cursorCol = SampleEditorModule::SLICE_PAN_COL;
        dispatch.on_a_right();   // from "--": the middle
        const auto& ss = app.project->instruments[0].sliceSettings;
        check(ss.size() == 2 && ss[1].pitch == 2 && ss[1].pan == 0x80 && ss[0].pitch == 0 && ss[0].pan == -1,
              "SLICE PITCH +2 and PAN 80 on slice 01 reach the instrument");
        e.cursorRow = SampleEditorModule::TO_INST_ROW;   // ADD MARK in slice 01: both halves keep its settings
        e.cursorCol = 0;
        e.selectionStart = 60000;
        dispatch.on_button_a();
        check(ss.size() == 3 && ss[1].pitch == 2 && ss[2].pitch == 2, "a new mark: both halves of the slice keep its pitch");
        {
            const auto text = songcore::serialize_project(*app.project);
            const auto back = songcore::parse_project(nlohmann::json::parse(text));
            check(back.instruments[0].sliceSettings == ss, "SLICE PITCH and PAN survive saving and loading the song");
        }
        e.cursorRow = 11;
        e.cursorCol = 2;   // CLEAR MARKS
        dispatch.on_button_a();
        check(ss.empty(), "CLEAR MARKS: the slices' pitch and pan go with them");

        // The sequencer: a note that plays slice 01 takes its PITCH (added to PIT) and PAN (unless the step pans).
        {
            struct Capture : songcore::IMidiConsumer {
                std::vector<songcore::Event> events;
                void consume(const songcore::Event& ev) override { events.push_back(ev); }
                void on_play(const std::string&, const std::string&, int64_t, int, int) override {}
                void on_stop() override {}
            } capture;
            auto p = songcore::make_default_project();
            p.tempo = 120;
            p.tracks[0].chainRefs = {0};
            p.chains[0].phraseRefs[0] = 0;
            auto& ins = p.instruments[0];
            ins.slicingMode = 1;
            ins.sliceMarkers = {48000, 96000};
            ins.sliceSettings = {{0, -1}, {5, 0x10}};
            auto& rows = p.phrases[0].steps;
            rows[0].note = songcore::Note{1, 4};   // C#4: slice 01
            rows[0].instrument = 0;
            rows[1].note = songcore::Note{0, 4};   // C-4: slice 00
            rows[1].instrument = 0;
            rows[2].note = songcore::Note{1, 4};   // slice 01 with PIT +2 and its own PAN
            rows[2].instrument = 0;
            rows[2].fx1Type = songcore::FX_PIT;
            rows[2].fx1Value = 2;
            rows[2].fx2Type = songcore::FX_PAN;
            rows[2].fx2Value = 0xF0;
            songcore::MidiRouter router(&capture);
            songcore::Sequencer seq(router, p, 48000);
            seq.scheduleSongRowRange(0, 0, nullptr);
            std::vector<songcore::NoteOnPayload> notes;
            for (const auto& ev : capture.events)
                if (ev.type == songcore::EV_NOTE_ON) notes.push_back(ev.noteOn);
            auto pan = [](const songcore::NoteOnPayload& n) { float f; std::memcpy(&f, &n.panBits, sizeof f); return f; };
            check(notes.size() >= 3, "the phrase plays its three slice notes");
            if (notes.size() >= 3) {
                check(notes[0].pit == 5 && std::fabs(pan(notes[0]) - 0x10 / 255.0f) < 1e-6f, "slice 01: its PITCH +5 and PAN 10");
                check(notes[1].pit == 0, "slice 00: no PITCH of its own");
                check(notes[2].pit == 7 && std::fabs(pan(notes[2]) - 0xF0 / 255.0f) < 1e-6f,
                      "a PIT on the step adds to SLICE PITCH, a PAN on the step wins");
            }
        }

        // MODE BEAT: marks on the grid at TEMPO; the tempo guessed from the name or the length.
        check(guess_loop_bpm("Amen Break 136bpm", 0, 48000, 120) == 136 && guess_loop_bpm("loop 90 BPM", 0, 48000, 120) == 90,
              "the tempo is read from the file name");
        check(guess_loop_bpm("loop", 48000 * 2, 48000, 100) == 120 && guess_loop_bpm("loop", 72000, 48000, 100) == 160,
              "otherwise from the length in whole bars (2 s = 1 bar at 120, 1.5 s = 1 bar at 160)");
        check(guess_loop_bpm("x", 48000 * 300, 48000, 97) == 97, "otherwise the song's tempo (5 minutes is no loop)");
        fresh();
        e.sliceMethod = SampleEditorModule::SLICE_BEAT;
        e.beatBpmGuess = 120;
        e.beatBpm = 0;
        e.beatGrid = 0;   // 1/4 at 120: a mark every 24000 frames of the 4 s sample
        check(e.marker_count() == 7 && e.marker_position(0) == 24000 && e.marker_position(6) == 168000, "BEAT 1/4: a mark on each beat");
        e.beatGrid = 1;
        check(e.marker_count() == 15 && e.marker_position(0) == 12000, "BEAT 1/8: twice as many");
        e.cursorRow = 10;
        e.cursorCol = 1;
        dispatch.on_a_right();   // TEMPO 120 -> 121: the marks follow, and it is no longer a guess
        check(e.beatBpm == 121 && !e.beatBpmGuessed && e.marker_position(0) == 11901, "TEMPO moves the grid");

        // ── Phase 2: CLEAR and its UNDO, then TO PHRASE, both on row 11. ──
        fresh();
        e.cursorRow = 11;
        e.cursorCol = 2;
        dispatch.on_button_a();
        check(e.marker_count() == 0 && e.sliceMethod == SampleEditorModule::SLICE_MANUAL, "CLEAR: every cut gone, MODE MANUAL");
        check(e.selectionStart == 0 && e.selectionEnd == e.totalFrames, "CLEAR: the old slice is no longer selected");
        e.cursorRow = 14;
        e.cursorCol = 5;
        dispatch.on_button_a();
        check(e.marker_count() == 2 && e.marker_position(0) == 48000 && e.sliceMethod == SampleEditorModule::SLICE_TRANSIENT,
              "UNDO after CLEAR: the cuts and MODE come back");

        fresh();
        app.project->tempo = 120;   // a row is 6000 frames at 48 kHz
        e.transientMarkers = {24000, 48000, 96000, 97000};   // rows 4, 8, 16 and 16 again (goes to 17)
        app.lastEditedChain = 0;
        app.lastEditedPhrase = 0;
        e.cursorRow = 11;
        e.cursorCol = 3;
        dispatch.on_button_a();
        const auto& proj = *app.project;
        const auto& chain = proj.chains[size_t(app.lastEditedChain)];
        check(chain.phraseRefs[0] >= 0 && chain.phraseRefs[1] >= 0 && chain.phraseRefs[2] == -1,
              "TO PHRASE: 17 rows' worth fills two phrases, chained in a new chain");
        bool placed = false;
        for (const auto& t : proj.tracks) for (int ref : t.chainRefs) placed = placed || ref == app.lastEditedChain;
        check(!placed && app.lastEditedChain != 0, "TO PHRASE: the chain is a free one, not chain 00");
        if (chain.phraseRefs[0] >= 0 && chain.phraseRefs[1] >= 0) {
            const auto& a = proj.phrases[size_t(chain.phraseRefs[0])].steps;
            const auto& b = proj.phrases[size_t(chain.phraseRefs[1])].steps;
            check(a[0].note == songcore::Note{0, 4} && a[4].note == songcore::Note{1, 4} && a[8].note == songcore::Note{2, 4},
                  "TO PHRASE: C-4, C#4, D-4 on rows 0, 4, 8 (rhythm kept)");
            check(b[0].note == songcore::Note{3, 4} && b[1].note == songcore::Note{4, 4},
                  "TO PHRASE: a chop on a taken row goes on the next one");
            check(songcore::step_is_empty(a[1]) && a[0].instrument == e.instrumentId, "TO PHRASE: only the chops are written");
        }
        const auto& ins = proj.instruments[size_t(e.instrumentId)];
        check(ins.slicingMode == 1 && ins.sliceMarkers == std::vector<int64_t>({24000, 48000, 96000, 97000}),
              "TO PHRASE: the instrument plays these cuts, SLICE CUT");
    }

    std::printf("%s\n", failures ? "ptslicer-check FAILED" : "ptslicer-check passed");
    return failures ? 1 : 0;
}
