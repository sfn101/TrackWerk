#pragma once

// What the UI reads back from the engine once a frame: scopes, the note monitor, TABLE's playing rows,
// meters, spectra, RAM.
// ⚠️ The one place in `pt-ui` that includes the engine; modules must not (the screenshots have none).

#include <algorithm>
#include <cmath>
#include <new>

#include "audio-engine.h"
#include "common/platform_memory.h"
#include "songcore/host.h"
#include "ui/app_state.h"
#include "ui/modules/oscilloscope.h"
#include "ui/studio.h"
#include "ui/studio_sheet.h"
#include "ui/studio_rack.h"

namespace pt::ui {

class EngineFeed {
public:
    // ⚠️ Call after `isPlaying` and the playheads are set — the waveform decay depends on them.
    void poll(AudioEngine& engine, songcore::SongcoreHost& host, AppState& state, long long now_ms) {
        poll_engine(engine, state);
        poll_soundfont_presets(host, state);
        poll_soundfont_reload(host, state, now_ms);
        poll_peaks(engine, state, now_ms);
        poll_perform(engine, state, now_ms);
        poll_studio_moves(engine, state);
        poll_eq_spectrum(host, state, now_ms);
        poll_sample_editor(host, state);
        poll_sample_ram(engine, state);
        poll_strip_view(engine, host, state);
    }

private:
    // The EQ editor's spectrum, while it is up — of the signal the EQ filters: a send's input, an
    // instrument's voices, or the master bus. Every frame, so it matches the scope drawn beside it.
    void poll_eq_spectrum(songcore::SongcoreHost& host, AppState& state, long long now_ms) {
        if (!state.eq.isOpen) {
            state.eqSpectrum      = nullptr;
            state.eqSpectrumCount = 0;
            eqSmoothValid_        = false;
            return;
        }
        state.eqSampleRate = host.sample_rate();

        // 0 master bus · 1 the delay's input · 2 the reverb's input · 3 one instrument's voices.
        int source  = 0;
        int instrId = -1;
        switch (state.eq.caller.kind) {
            case EqCallerContext::Kind::DELAY_IN:  source = 1; break;
            case EqCallerContext::Kind::REVERB_IN: source = 2; break;
            case EqCallerContext::Kind::INSTRUMENT:
                source  = 3;
                instrId = state.eq.caller.instrId;
                break;
            default: break;   // MASTER, SAMPLE_EDITOR_FX → the master bus
        }

        if (host.spectrum_for_source(source, instrId, EQ_SPECTRUM_BINS, eqSpectrumRaw_)) {
            smooth_eq_spectrum(source, instrId, now_ms);
            state.eqSpectrum      = eqSpectrum_;
            state.eqSpectrumCount = EQ_SPECTRUM_BINS;
        }
    }

    // Analyser ballistics: fast up, slow down, one pole per bin, by elapsed time (a stalled frame is
    // clamped). A new source snaps instead of gliding.
    void smooth_eq_spectrum(int source, int instrId, long long now_ms) {
        if (!eqSmoothValid_ || source != eqSmoothSource_ || instrId != eqSmoothInstr_) {
            std::copy(eqSpectrumRaw_, eqSpectrumRaw_ + EQ_SPECTRUM_BINS, eqSpectrum_);
            eqSmoothValid_  = true;
            eqSmoothSource_ = source;
            eqSmoothInstr_  = instrId;
            eqSmoothMs_     = now_ms;
            return;
        }

        long long dtMs = now_ms - eqSmoothMs_;
        if (dtMs < 1)                dtMs = 1;
        if (dtMs > EQ_SMOOTH_GAP_MS) dtMs = EQ_SMOOTH_GAP_MS;
        eqSmoothMs_ = now_ms;

        const float dt   = (float)dtMs;
        const float rise = 1.0f - expf(-dt / EQ_RISE_MS);
        const float fall = 1.0f - expf(-dt / EQ_FALL_MS);

        for (int i = 0; i < EQ_SPECTRUM_BINS; i++) {
            const float target = eqSpectrumRaw_[i];
            float&      v      = eqSpectrum_[i];
            v += (target - v) * (target > v ? rise : fall);
        }
    }

    // USED and FREE RAM on PROJECT and INST.POOL. ⚠️ Debug builds only: both stay 0 in release.
    void poll_sample_ram(AudioEngine& engine, AppState& state) {
        if (!state.caps.debug) return;
        if (state.currentScreen != ScreenType::PROJECT &&
            state.currentScreen != ScreenType::INST_POOL) return;
        state.sampleRamBytes = engine.audio_memory_bytes();

        // The kernel's number, not the engine's walk — the two do not sum. Not `load_budget_bytes()`.
        state.freeRamBytes = pt::available_memory_bytes();
    }

    void poll_engine(AudioEngine& engine, AppState& state) {
        // Stopped, nothing refills the capture ring; without the decay the scope freezes mid-wave.
        if (!state.isPlaying) engine.decayWaveform();
        engine.getWaveform(waveform_, WAVEFORM_SIZE);
        state.waveform = waveform_;
        if (state.project && state.currentInstrument >= 0 && state.currentInstrument < static_cast<int>(state.project->instruments.size()))
            state.lyricNotes = engine.lyricNotesStarted(state.project->instruments[static_cast<size_t>(state.currentInstrument)].sampleId);

        const VisualizerType vt = state.theme.visualizerType;
        // COPPER reads each track's signal as OCTA does.
        const bool octa     = (vt == VisualizerType::OCTA || vt == VisualizerType::OCTA_FULL ||
                               vt == VisualizerType::COPPER || state.showActive);
        const bool spectrum = (vt == VisualizerType::SPECTRUM || vt == VisualizerType::SPECTRUM_PEAKS);

        // Ask only for what the mode draws: the engine fills these only while they are read.
        if (octa) {
            engine.getTrackWaveforms(trackWaveforms_, activeFlags_);
            state.trackWaveforms    = trackWaveforms_;
            state.previewLaneActive = activeFlags_[PREVIEW_LANE];
        } else {
            state.trackWaveforms    = nullptr;
            state.previewLaneActive = false;
        }

        if (spectrum) {
            engine.getSpectrumMagnitudes(OscilloscopeModule::NUM_BARS, spectrum_);
            state.spectrum = spectrum_;
        } else {
            state.spectrum = nullptr;
        }

        // The note monitor, from the voices: a long sample still shows past its chain.
        if (state.isPlaying) {
            int encoded[8];
            engine.getTrackActiveNotes(encoded, 8);
            for (int i = 0; i < 8; ++i) {
                state.trackNotes[i] = (encoded[i] < 0)
                                          ? songcore::Note::EMPTY()
                                          : songcore::Note{encoded[i] % 12, encoded[i] / 12};
            }
        } else {
            for (int i = 0; i < 8; ++i) state.trackNotes[i] = songcore::Note::EMPTY();
        }

        // TABLE's playing rows, one per FX column. The first track in this table answers for all three.
        for (int l = 0; l < TABLE_LANES; ++l) state.tablePlaybackRows[l] = -1;
        if (state.currentScreen == ScreenType::TABLE && state.isPlaying) {
            for (int trackId = 0; trackId < 8; ++trackId) {
                int rows[TABLE_LANES];
                if (!engine.getTableRowsFor(trackId, state.currentTable, rows)) continue;
                bool any = false;
                for (int l = 0; l < TABLE_LANES; ++l) any |= (rows[l] >= 0);
                if (!any) continue;
                for (int l = 0; l < TABLE_LANES; ++l) state.tablePlaybackRows[l] = rows[l];
                break;
            }
        }
    }

    // PERFORM's CPU figures and filter, four times a second while it is on screen. The dropout count
    // starts from the moment PERFORM is opened.
    void poll_perform(AudioEngine& engine, AppState& state, long long now_ms) {
        auto& p = state.perform;
        if (state.currentScreen != ScreenType::PERFORM) { p.lateAtOpen = -1; return; }
        if (p.lateAtOpen >= 0 && now_ms - p.polledMs < 250) return;
        p.polledMs = now_ms;
        const auto timing = engine.getBlockTiming();
        const auto lanes = engine.getLaneLoads();
        for (int i = 0; i < AudioEngine::kLoadLanes && i < 10; ++i) p.laneLoad[i] = lanes.load[i];
        p.meanLoad = timing.meanLoad;
        p.worstLoad = timing.worstLoad;
        p.lateBlocks = timing.lateBlocks;
        if (p.lateAtOpen < 0) p.lateAtOpen = timing.lateBlocks;
        p.filter = engine.performFilterValue();
        p.chordCut = 0;
        for (int t = 0; t < 8; ++t) p.chordCut |= int(engine.chordCutOnTrack(t)) << t;
        for (int t = 0; t < 8; ++t) p.tails[t] = engine.tailsOnTrack(t);
        p.tailsOff = engine.monoStopsTails();
    }

    // The knobs phrase and table commands hold on the Studio's synth, only while the Studio shows it.
    void poll_studio_moves(AudioEngine& engine, AppState& state) {
        static_assert(kSynthMoveControls == 19, "AppState::studioHeldAt holds one per control");
        state.studioHeld = state.studioRackHeld = 0;
        if (TrackRackLayer& box = state.trackRack; box.isOpen) {
            const auto rack = engine.trackRackState(box.track);
            box.held      = state.isPlaying ? rack.moved : 0;
            box.heldAt    = rack.moves;
            box.reduction = rack.reduction;
        }
        const bool synth = studio_synth_live(state);
        if (!state.isPlaying || !studio_sheet_active(state) || (!synth && !studio_sample_view(state))) return;
        const int id = state.project->instruments[static_cast<size_t>(state.currentInstrument)].sampleId;
        for (int t = 0; t < 8 && !state.studioRackHeld; ++t) {
            const auto rack = engine.rackMovesState(t);
            if (rack.instr != id) continue;
            state.studioRackHeld   = rack.moved;
            state.studioRackHeldAt = rack.moves;
        }
        if (!synth) return;
        for (int t = 0; t < 8 && !state.studioHeld; ++t) {
            const auto voice = engine.studioVoiceState(t);
            if (!voice.active || voice.sampleId != id) continue;
            state.studioHeld   = voice.moved;
            state.studioHeldAt = voice.moves;
        }
    }

    // The MIXER's meters, only on MIXER (the read takes a mutex the audio callback takes).
    // ⚠️ Every 60 ms is a contract: the module's peak hold counts polls via `peaksVersion`.
    // Off the screen nothing ages, so a return catches up by the 60 ms slots that passed — two clocks:
    // the markers age by ALL the time away, playing or not (nothing else moves them); the levels
    // decay only for the time stopped (playback keeps them current itself).
    void poll_peaks(AudioEngine& engine, AppState& state, long long now_ms) {
        if (state.isPlaying) peaksLiveMs_ = now_ms;

        if (state.currentScreen != ScreenType::MIXER) return;

        const bool first = (peaksPolledMs_ == 0);
        if (!first && now_ms - peaksPolledMs_ < PEAK_POLL_MS) return;

        const auto slots = [&](long long since) {
            const long long n = (first || now_ms - since < PEAK_POLL_MS) ? 1 : (now_ms - since) / PEAK_POLL_MS;
            return std::min(n, PEAK_CATCHUP_SLOTS);
        };
        const long long held    = slots(peaksPolledMs_);
        const long long stopped = slots(std::max(peaksPolledMs_, peaksLiveMs_));
        peaksPolledMs_          = now_ms;

        if (!state.isPlaying) {
            for (long long i = 0; i < stopped; ++i) engine.decayPeaks();
            engine.decayWaveform();
        }
        engine.getTrackPeaks(state.trackPeaks);
        engine.getMasterPeaks(state.masterPeaks, state.masterMaximum, &state.limiterInputMaximum);
        engine.getSendPeaks(state.sendPeaks);
        state.loudness = engine.getLoudness();
        state.peaksVersion += static_cast<unsigned>(held);
    }

    // The PRESET row's count, index and name. Memoised — finding the index walks the preset list.
    void poll_soundfont_presets(songcore::SongcoreHost& host, AppState& state) {
        if (state.currentScreen != ScreenType::INSTRUMENT || !state.project) return;

        const int id = state.currentInstrument;
        const songcore::Instrument& ins = state.project->instruments[static_cast<size_t>(id)];
        const bool sf = ins.instrumentType == songcore::InstrumentType::SOUNDFONT;

        // The type is in the key: a non-SoundFont slot's "---" is a cached answer too.
        const std::string& path = ins.soundfontPath.value_or(std::string());
        if (id == sfCachedId_ && sf == sfCachedIsSf_ && ins.sfBank == sfCachedBank_ &&
            ins.sfPreset == sfCachedPreset_ && path == sfCachedPath_) {
            return;
        }
        sfCachedId_     = id;
        sfCachedIsSf_   = sf;
        sfCachedBank_   = ins.sfBank;
        sfCachedPreset_ = ins.sfPreset;
        sfCachedPath_   = path;

        if (!sf) {
            state.sfPresetName  = "---";
            state.sfPresetCount = 0;
            state.sfPresetIndex = 0;
            return;
        }

        state.sfPresetCount = host.sf_preset_count(id);
        state.sfPresetIndex = host.sf_preset_index(id);
        state.sfPresetName  = host.sf_preset_name(id);
    }

    // Load the sound the PATCH row names once the row stops moving. The load runs on a worker; this
    // decides when to ask, and asks again while refused.
    // ⚠️ Not gated on INSTRUMENT: leaving within the settle window must not strand the old sound. A
    // pending load for an instrument the cursor leaves is flushed, not dropped.
    void poll_soundfont_reload(songcore::SongcoreHost& host, AppState& state, long long now_ms) {
        // ⚠️ Above every early return: a load started on INSTRUMENT is installed after leaving it.
        host.poll_sf_load();

        if (!state.project) return;
        const int id = state.currentInstrument;
        if (id < 0 || id >= static_cast<int>(state.project->instruments.size())) return;

        const songcore::Instrument& ins = state.project->instruments[static_cast<size_t>(id)];
        if (ins.instrumentType != songcore::InstrumentType::SOUNDFONT || !ins.soundfontPath.has_value()) {
            sfReloadPending_ = false;
            return;
        }

        const std::string& path = *ins.soundfontPath;
        if (id != sfReloadId_ || ins.sfBank != sfReloadBank_ || ins.sfPreset != sfReloadPreset_ ||
            path != sfReloadPath_) {
            // ⚠️ Synchronous: nothing asks again for an instrument being left.
            if (sfReloadPending_ && sfReloadId_ != id) host.sync_sf_preset(sfReloadId_);
            sfReloadId_      = id;
            sfReloadBank_    = ins.sfBank;
            sfReloadPreset_  = ins.sfPreset;
            sfReloadPath_    = path;
            sfReloadDueMs_   = now_ms + SF_RELOAD_SETTLE_MS;
            sfReloadPending_ = true;
            return;
        }
        // Cleared only when accepted; refused means the engine is still decoding.
        if (sfReloadPending_ && now_ms >= sfReloadDueMs_ && host.request_sf_preset(id)) {
            sfReloadPending_ = false;
        }
    }

    // The sample editor's live reads. The waveform and the transients are recomputed only when their
    // inputs change; the playhead is read every frame.
    void poll_sample_editor(songcore::SongcoreHost& host, AppState& state) {
        if (state.currentScreen != ScreenType::SAMPLE_EDITOR) {
            wfKeyValid_ = false;   // the next entry must rebuild
            return;
        }
        SampleEditorState& se = state.sampleEditor;

        // 0..1 while sounding, −1 when not, from the slot actually playing (the preview slot for
        // LEFT/RIGHT/MONO and SYNC auditions).
        se.playbackPosition = host.sample_playback_position(songcore::SOURCE_PREVIEW_SLOT);
        if (se.chopReview.open() || se.levelEdit.open()) {
            const auto& chop = se.chopReview;
            const int64_t first = se.levelEdit.open() ? se.levelEdit.first : chop.slices[chop.selected].first;
            const int64_t end = se.levelEdit.open() ? se.levelEdit.previewEnd : chop.previewEnd;
            if (se.playbackPosition >= 0.f && end > first && se.totalFrames > 0) {
                se.playbackPosition = static_cast<float>((first + double(se.playbackPosition) *
                                      (end - first)) / se.totalFrames);
            } else {
                se.playbackPosition = -1.f;
            }
        } else if (se.playbackPosition < 0.0f && !(se.hasStereoData && se.sourceMode != 2)) {
            se.playbackPosition = host.sample_playback_position(se.instrumentId);
        }

        // Hand-placed markers carry the (method, parameter) they were made under; a change clears them
        // here, once, above every reader. ⚠️ Cleared, not ignored, or BY 08 → 09 → 08 brings them back.
        // The stamp, not the list, says they are live: an empty manual list is still meant.
        if (se.manualKeyMethod >= 0 && !se.manual_markers_live()) {
            se.manualMarkers.clear();
            se.manualKeyMethod = -1;
            se.manualKeyParam  = -1;
        }

        // A completed scan can be empty. Do not analyze the same sustained or silent sample again.
        if (se.sliceMethod == SampleEditorModule::SLICE_TRANSIENT && se.totalFrames > 0 &&
            !se.transientScanReady && !se.hitReview.open && !se.chopReview.open() &&
            !se.levelEdit.open() && !se.manual_markers_live()) {
            AudioEngine::TransientScan scan;
            scan.sourceMode = se.sourceMode;
            scan.type = se.sliceType;
            scan.count = se.sliceCount;
            se.transientMarkers = host.detect_transients(se.instrumentId, se.sliceSensitivity, scan);
            se.transientScanReady = true;
            se.sliceIndex = 0;   // the selection is not touched: detecting is not choosing
        }

        // A new marker set can leave the index above the ceiling.
        se.sliceIndex = std::clamp(se.sliceIndex, 0, se.slice_index_ceiling());

        // The waveform, re-binned when the window (zoom, scroll), the channel or the audio changes.
        const int64_t vs = se.view_start();
        const int64_t ve = se.view_end();
        if (!wfKeyValid_ || vs != wfStart_ || ve != wfEnd_ || se.sourceMode != wfSource_ ||
            se.totalFrames != wfTotal_ || se.instrumentId != wfInst_ || se.audioVersion != wfAudio_) {
          // The picture only: without the memory for it the editor goes on with no waveform.
          try {
            if (!wfKeyValid_ || se.sourceMode != wfSource_ || se.totalFrames != wfTotal_ ||
                se.instrumentId != wfInst_ || se.audioVersion != wfAudio_ || se.overviewData.empty())
                se.overviewData = host.sample_waveform(se.instrumentId, SampleEditorModule::waveform_w(),
                                                       0, se.totalFrames,
                                                       se.sourceMode == 0 ? 0 : se.sourceMode == 1 ? 1 : 2);
            wfKeyValid_ = true;
            wfAudio_    = se.audioVersion;
            wfStart_    = vs;
            wfEnd_      = ve;
            wfSource_   = se.sourceMode;
            wfTotal_    = se.totalFrames;
            wfInst_     = se.instrumentId;

            const int channel = (se.sourceMode == 0) ? 0 : (se.sourceMode == 1) ? 1 : 2;
            se.waveformData   = host.sample_waveform(se.instrumentId, SampleEditorModule::waveform_w(),
                                                     static_cast<int>(vs), static_cast<int>(ve), channel);
          } catch (const std::bad_alloc&) {
            se.waveformData.clear();
            se.overviewData.clear();
          }
        }
    }

    // INSTRUMENT's waveform and MODS' dot in the top strip, only while their view is up. The waveform is
    // binned again when the instrument, its audio or the strip's width changes.
    void poll_strip_view(AudioEngine& engine, songcore::SongcoreHost& host, AppState& state) {
        const bool on = state.project && strip_view_on(state) && !state.studioOpen;
        const int  id = state.currentInstrument;
        state.stripMod = {};
        if (on && state.currentScreen == ScreenType::MODS) {
            const auto mod = engine.getModProgress(id, state.modCursorPair * 2 + state.modCursorSide);
            state.stripMod = {mod.stage, mod.progress, mod.value};
        }
        state.stripPosition = -1.f;
        if (!on || state.currentScreen != ScreenType::INSTRUMENT) return;
        state.stripPosition = host.sample_playback_position(id);
        const int      frames = host.sample_length(id), bins = strip_plot_width();
        const uint32_t gen    = host.sample_generation(id);
        if (id == stripInst_ && gen == stripGen_ && frames == state.stripFrames && bins == stripBins_) return;
        stripInst_ = id;
        stripGen_  = gen;
        stripBins_ = bins;
        state.stripFrames = frames;
        state.stripWave.clear();
        if (frames <= 0) return;
        // The picture only: without the memory for it the strip says NO SAMPLE.
        try { state.stripWave = host.sample_waveform(id, bins, 0, frames); } catch (const std::bad_alloc&) {}
    }

    int      stripInst_ = -1, stripBins_ = 0;
    uint32_t stripGen_  = 0;

    float waveform_[WAVEFORM_SIZE]                            = {};
    float trackWaveforms_[TRACK_WAVEFORM_COUNT * WAVEFORM_SIZE] = {};
    bool  activeFlags_[TRACK_WAVEFORM_COUNT]                  = {};
    float spectrum_[OscilloscopeModule::NUM_BARS]             = {};

    // What the sample editor's bins were computed from.
    bool    wfKeyValid_ = false;
    int64_t wfStart_ = 0, wfEnd_ = 0;
    int     wfSource_ = -1, wfTotal_ = -1, wfInst_ = -1, wfAudio_ = -1;

    int         sfCachedId_ = -1, sfCachedBank_ = -1, sfCachedPreset_ = -1;
    bool        sfCachedIsSf_ = false;
    std::string sfCachedPath_{};

    // How still the PATCH row must be before its sound loads — a held direction loads nothing on the way.
    static constexpr long long SF_RELOAD_SETTLE_MS = 150;
    int         sfReloadId_ = -1, sfReloadBank_ = -1, sfReloadPreset_ = -1;
    std::string sfReloadPath_{};
    long long   sfReloadDueMs_   = 0;
    bool        sfReloadPending_ = false;

    static constexpr long long PEAK_POLL_MS = 60;   // a contract with the peak hold, not a throttle
    long long                  peaksPolledMs_ = 0;

    // The most slots one catch-up replays (6 s) — by then any fall has reached zero.
    static constexpr long long PEAK_CATCHUP_SLOTS = 100;

    long long peaksLiveMs_ = 0;   // when playback last wrote the peaks itself

    // More bins than the module's pixels: it takes the max of each pixel's two, so a narrow peak shows.
    static constexpr int        EQ_SPECTRUM_BINS = 620;
    float                       eqSpectrum_[EQ_SPECTRUM_BINS]    = {};   // what the module draws
    float                       eqSpectrumRaw_[EQ_SPECTRUM_BINS] = {};   // this frame's transform

    // Time constants, ms to 63 % of a step.
    static constexpr float     EQ_RISE_MS       = 25.0f;
    static constexpr float     EQ_FALL_MS       = 250.0f;
    static constexpr long long EQ_SMOOTH_GAP_MS = 100;

    bool      eqSmoothValid_  = false;
    int       eqSmoothSource_ = -1;
    int       eqSmoothInstr_  = -1;
    long long eqSmoothMs_     = 0;
};

}  // namespace pt::ui
