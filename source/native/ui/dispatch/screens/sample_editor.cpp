// The sample editor: its buttons, the selection, the slice markers, the ops, SAVE and CHOP.

#include "ui/dispatch/dispatch_common.h"

#include "common/byte_source.h"
#include "common/load_progress.h"
#include "common/platform_memory.h"
#include "common/sample_level.h"
#include "songcore/midi_map.h"
#include "songcore/project_io.h"
#include "ui/live_resample_files.h"
#include "ui/std_filesystem.h"
#include "ui/studio.h"

#include <algorithm>
#include <cctype>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <new>
#include <string>
#include <tuple>
#include <vector>

namespace pt::ui {

namespace {

/** The waveform panel's width: one (min, max) pair per pixel. */
int waveform_bins() { return SampleEditorModule::waveform_w(); }

/** SOURCE mode → the channel the waveform is drawn from: 0 = left, 1 = right, 2 = averaged. */
int waveform_channel(int source_mode) {
    return (source_mode == 0) ? 0 : (source_mode == 1) ? 1 : 2;
}

/** A+LEFT/RIGHT nudge by about one visible pixel, A+UP/DOWN by sixteen — both scaled by the zoom. */
}  // namespace

/** A loop's tempo: "90bpm" / "90 BPM" in its name, else the whole-bar length nearest 120 BPM between 70
 *  and 180 (1 to 16 bars of 4/4), else the song's. shortcut: no onset-pattern guess; add one if names and
 *  lengths miss too often. */
int guess_loop_bpm(const std::string& name, int frames, int sampleRate, int songTempo) {
    std::string upper;
    for (const char ch : name) upper += static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    for (size_t at = upper.find("BPM"); at != std::string::npos; at = upper.find("BPM", at + 1)) {
        size_t end = at;
        while (end > 0 && upper[end - 1] == ' ') --end;
        size_t start = end;
        while (start > 0 && std::isdigit(static_cast<unsigned char>(upper[start - 1]))) --start;
        if (end - start >= 2 && end - start <= 3) {
            const int bpm = std::atoi(upper.substr(start, end - start).c_str());
            if (bpm >= 20 && bpm <= 300) return bpm;
        }
    }
    if (frames > 0 && sampleRate > 0) {
        const double seconds = static_cast<double>(frames) / sampleRate;
        int best = 0;
        for (const int bars : {1, 2, 4, 8, 16}) {
            const int bpm = static_cast<int>(std::lround(bars * 4 * 60.0 / seconds));
            if (bpm >= 70 && bpm <= 180 && (best == 0 || std::abs(bpm - 120) < std::abs(best - 120))) best = bpm;
        }
        if (best > 0) return best;
    }
    return std::clamp(songTempo, 20, 300);
}

namespace {

int64_t fine_step(const SampleEditorState& se) {
    return se.fine_step();
}
int64_t coarse_step(const SampleEditorState& se) {
    return std::max<int64_t>(16, se.fine_step() * 16);
}

/** The selection and the slice position, moved with audio that went from `oldLen` frames to `newLen`. */
void rescale_positions(SampleEditorState& se, int oldLen, int newLen) {
    auto scale = [&](int64_t f) -> int64_t {
        return oldLen > 0 ? std::clamp<int64_t>((f * newLen) / oldLen, 0, newLen) : 0;
    };
    const bool hadSelection = se.selectionEnd > se.selectionStart;
    se.selectionStart = scale(se.selectionStart);
    se.selectionEnd   = scale(se.selectionEnd);
    // A selection never shrinks to nothing on a shorter buffer: it keeps at least one frame.
    if (hadSelection && newLen > 0 && se.selectionEnd <= se.selectionStart) {
        se.selectionStart = std::min<int64_t>(se.selectionStart, newLen - 1);
        se.selectionEnd   = se.selectionStart + 1;
    }
    se.slicePosition  = scale(se.slicePosition);
    // Every marker list moves with the audio (a RATE step, pitch or sync rescales it end to end):
    // sorted, unique and strictly inside the new length, so SEL SL, CHOP and SAVE see valid bounds.
    // In place, without allocating: it runs after the audio has been replaced and must not fail.
    const auto inside = [&](int64_t f) { return f > 0 && f < newLen; };
    const auto rescaleList = [&](std::vector<int>& list) {
        size_t kept = 0;
        for (size_t i = 0; i < list.size(); ++i) {
            const int64_t g = scale(list[i]);
            if (inside(g) && (kept == 0 || g > list[kept - 1])) list[kept++] = static_cast<int>(g);
        }
        list.resize(kept);   // shrinking: no allocation
    };
    rescaleList(se.fileMarkers);
    rescaleList(se.transientMarkers);
    size_t kept = 0;
    for (size_t i = 0; i < se.manualMarkers.size(); ++i) {
        SliceMarker m = se.manualMarkers[i];
        const int64_t g = scale(m.frame);
        if (!inside(g) || (kept > 0 && g <= se.manualMarkers[kept - 1].frame)) continue;
        m.frame = static_cast<int>(g);
        if (m.originFrame >= 0) m.originFrame = static_cast<int>(scale(m.originFrame));
        se.manualMarkers[kept++] = m;
    }
    se.manualMarkers.resize(kept);
}

/** DIVIDE's boundaries: `divisions` equal slices. */
std::vector<int> divide_points(int totalFrames, int divisions) {
    const int        div = std::max(divisions, 1);
    std::vector<int> out;
    for (int i = 1; i < div; ++i)
        out.push_back(static_cast<int>((static_cast<int64_t>(i) * totalFrames) / div));
    return out;
}

int unused_instrument(const songcore::SongcoreHost& host, int source) {
    const Project& project = host.project();
    std::array<bool, songcore::POOL_INSTRUMENTS> used{};
    const auto reserve = [&](int slot) {
        if (slot >= 0 && slot < static_cast<int>(used.size())) used[slot] = true;
    };
    reserve(source);
    for (const auto& phrase : project.phrases) {
        for (const auto& step : phrase.steps) {
            if (step.instrument != 0 || songcore::step_has_note(step) ||
                step.fx1Type != 0 || step.fx2Type != 0 || step.fx3Type != 0)
                reserve(step.instrument);
        }
    }
    for (const auto& mapping : project.midiMappings) {
        const auto* destination = songcore::map_dest(mapping.dest);
        if (destination && destination->scope == songcore::MapScope::INSTRUMENT)
            reserve(mapping.scopeIndex);
    }
    for (const auto& instrument : project.instruments) {
        if (instrument.sampleId != instrument.id) reserve(instrument.sampleId);
    }
    for (int i = 0; i < static_cast<int>(project.instruments.size()) && i < static_cast<int>(used.size()); ++i) {
        const Instrument& instrument = project.instruments[i];
        if (used[i] || !songcore::instrument_is_free(instrument) || host.sample_length(i) > 0) continue;
        // A named or configured slot without PCM may still be work in progress.
        songcore::InstrumentPreset blank, actual;
        blank.instrument = Instrument(i);
        blank.instrument.sampleId = instrument.sampleId == i ? i : -1;
        actual.instrument = instrument;
        if (songcore::serialize_instrument_preset(blank) == songcore::serialize_instrument_preset(actual)) return i;
    }
    return -1;
}

struct SelectionStage {
    std::filesystem::path directory;
    std::filesystem::path wav() const { return directory / "selection.wav"; }
    ~SelectionStage() {
        if (directory.empty()) return;
        std::error_code error;
        std::filesystem::remove(wav(), error);
        std::filesystem::remove(directory, error);
    }
};

bool can_export_sample_range(const SampleEditorState& se, int64_t frames) {
    const bool stereo = se.hasStereoData && se.sourceMode == 2;
    const bool downmix = se.hasStereoData && se.sourceMode == 3;
    const int inputBytes = (stereo || downmix ? 2 : 1) * sizeof(float);
    const int outputBytes = (stereo ? 2 : 1) * std::max(1, se.bitDepth / 8);
    const int64_t available = pt::available_memory_bytes();
    return available <= 0 || frames * (inputBytes + outputBytes) <= std::max<int64_t>(0, available - 8ll * 1024 * 1024);
}

int64_t preview_end(const SampleEditorState& se, int64_t first, int64_t end, int sourceMode) {
    constexpr int64_t mib = 1024 * 1024;
    const int64_t total = pt::total_memory_bytes();
    const int64_t available = pt::available_memory_bytes();
    int64_t budget = (total > 0 && total <= 256 * mib ? 4 : 16) * mib;
    if (available > 0) budget = std::min(budget, std::max<int64_t>(0, available - 8 * mib));
    const int planes = se.hasStereoData && (sourceMode == 2 || sourceMode == 3) ? 2 : 1;
    return std::min(end, first + budget / (planes * int(sizeof(float))));
}

}  // namespace

// ─── The buttons ─────────────────────────────────────────────────────────────────────────────────

GestureResult InputDispatcher::sample_editor_screen(Gesture g) {
    SampleEditorState& se = s_.sampleEditor;

    // A+DPAD drags the selection's active edge on rows 3..8, the slice boundary on row 11's POSITION
    // cell; elsewhere it edits the cell like any screen.
    auto nudge = [&](int64_t delta) {
        if (se.pendingCut >= 0)               move_pending_cut(delta);   // ADD @S held
        else if (on_sample_selection_row())   nudge_selection_edge(delta);
        else if (on_sample_slice_marker_row()) nudge_slice_marker(delta);
        else return GestureResult::PASS;
        return GestureResult::TAKEN;
    };

    if (se.picking && !top_layer()) {
        const GestureResult r = sample_editor_picking(g);
        if (r == GestureResult::TAKEN) return r;
    }

    // SLICE stepped with AUDITION on: the slice it lands on plays.
    if (se.cursorRow == 11 && se.cursorCol == 0 && se.sliceMethod != SampleEditorModule::SLICE_OFF &&
        se.pendingCut < 0 && (g == Gesture::A_LEFT || g == Gesture::A_RIGHT || g == Gesture::A_UP || g == Gesture::A_DOWN)) {
        const int before = se.sliceIndex;
        generic_input(g == Gesture::A_LEFT ? pt::ui::decrement : g == Gesture::A_RIGHT ? pt::ui::increment
                      : g == Gesture::A_UP ? pt::ui::increment_fast : pt::ui::decrement_fast);
        if (se.sliceAudition && se.sliceIndex != before) audition_slice(se.sliceIndex);
        return GestureResult::TAKEN;
    }

    // ADD MARK, tapped: the line stays up. The D-pad moves it (LEFT/RIGHT a little, UP/DOWN a lot),
    // START plays from it to the next mark, B drops it; A places it (on its release).
    if (se.placingCut && se.pendingCut >= 0) {
        switch (g) {
            case Gesture::DPAD_LEFT:  case Gesture::A_LEFT:  move_pending_cut(-fine_step(se));   return GestureResult::TAKEN;
            case Gesture::DPAD_RIGHT: case Gesture::A_RIGHT: move_pending_cut(+fine_step(se));   return GestureResult::TAKEN;
            case Gesture::DPAD_UP:    case Gesture::A_UP:    move_pending_cut(+coarse_step(se)); return GestureResult::TAKEN;
            case Gesture::DPAD_DOWN:  case Gesture::A_DOWN:  move_pending_cut(-coarse_step(se)); return GestureResult::TAKEN;
            case Gesture::START: {
                int64_t end = se.totalFrames;
                for (int k = 0; k < se.marker_count(); ++k)
                    if (se.marker_position(k) > se.pendingCut) { end = se.marker_position(k); break; }
                sample_editor_audition(se.pendingCut, end);
                return GestureResult::TAKEN;
            }
            case Gesture::B: case Gesture::A_B:
                cancel_pending_cut();
                return GestureResult::TAKEN;
            case Gesture::R_UP: case Gesture::R_DOWN: case Gesture::SELECT:
                break;   // zoom and help as usual
            default:
                return GestureResult::TAKEN;   // nothing else while the line is up
        }
    }

    switch (g) {
        // ⚠️ A cell that opens something (EQ) goes first, or its FX APPLY would run.
        case Gesture::A:
            if (!open_sub_screen_at_cursor(/*peek=*/false)) sample_editor_confirm();
            return GestureResult::TAKEN;

        // ⚠️ B asks first if anything would be lost: the edits live in the engine, not the project.
        case Gesture::B:
            if (se.isModified) se.showConfirmClose = true;
            else               close_sample_editor(true);
            return GestureResult::TAKEN;

        case Gesture::START:
            // The SLICE page plays the slice you are on, at its SLICE PITCH and PAN; START again stops it.
            if (se.page == SampleEditorModule::PAGE_SLICE && se.sliceMethod != SampleEditorModule::SLICE_OFF &&
                !(se.playbackPosition >= 0.0f && !host_.is_playing())) {
                audition_slice(se.sliceIndex);
                return GestureResult::TAKEN;
            }
            sample_editor_audition();
            return GestureResult::TAKEN;

        case Gesture::A_UP:    return nudge(+coarse_step(se));
        case Gesture::A_DOWN:  return nudge(-coarse_step(se));
        case Gesture::A_LEFT:  return nudge(-fine_step(se));
        case Gesture::A_RIGHT: return nudge(+fine_step(se));

        case Gesture::A_B:
            // ADD MARK held: B drops the line before it becomes a mark.
            if (se.pendingCut >= 0) {
                cancel_pending_cut();
                return GestureResult::TAKEN;
            }
            // The SELECTION row: back to the sample's own bound — START to 0, END to the last frame.
            if (se.cursorRow == 8) {
                se.picks.clear();
                if (se.cursorCol == 0)      se.selectionStart = 0;
                else if (se.cursorCol == 1) se.selectionEnd   = se.totalFrames;
                return GestureResult::TAKEN;
            }
            // The SLICE DETAIL row: a moved boundary back where its method put it; otherwise, gone.
            if (se.cursorRow == 11 && se.cursorCol <= 1) {
                reset_slice_marker();
                return GestureResult::TAKEN;
            }
            // The TSTRETCH cell: everything its box dials, back as a session opens.
            if (se.cursorRow == 16 && se.cursorCol == 1 && se.fxType == SampleEditorModule::FX_SYNC &&
                se.syncType == SampleEditorModule::SYNC_TSTRETCH) {
                se.reset_stretch();
                return GestureResult::TAKEN;
            }
            return GestureResult::PASS;

        // The dynamic ceiling exposes individual frames even in long recordings.
        case Gesture::R_UP:   se.set_zoom(se.zoomLevel + 1); return GestureResult::TAKEN;
        case Gesture::R_DOWN: se.set_zoom(se.zoomLevel - 1); return GestureResult::TAKEN;

        // The pages. ⚠️ Never another screen: that would bypass ARE YOU SURE? and lose an unsaved edit.
        case Gesture::R_LEFT:
        case Gesture::R_RIGHT:
            if (se.pendingCut < 0) SampleEditorModule::set_page(se, se.page + (g == Gesture::R_LEFT ? -1 : 1));
            return GestureResult::TAKEN;

        // Not the clipboard's or the mix's to clear from here: neither is on this screen.
        case Gesture::L_R:
            return GestureResult::TAKEN;

        default:
            return GestureResult::PASS;
    }
}

GestureResult InputDispatcher::sample_close_layer(Gesture g) {
    SampleEditorState& se = s_.sampleEditor;
    switch (g) {
        case Gesture::A:   // YES — discard and leave
            se.showConfirmClose = false;
            close_sample_editor();
            break;
        case Gesture::B:   // NO — stay
            se.showConfirmClose = false;
            break;
        default:
            break;
    }
    return GestureResult::TAKEN;
}

void InputDispatcher::sample_editor_audition(int64_t first, int64_t end, int reviewPitch, int reviewPan) {
    SampleEditorState& se = s_.sampleEditor;
    const bool review = first >= 0 && end > first;

    // Only while the TRANSPORT IS STOPPED: `playbackPosition` also tracks song voices on this sample.
    if (se.playbackPosition >= 0.0f && !host_.is_playing()) {
        host_.stop_preview();
        se.playbackPosition = -1.0f;
        return;
    }

    // ⚠️ A pending restore from the previous preview lands first, or it strips this one's EQ and sends.
    run_due_sample_preview_restore(/*force=*/true);

    samplePending_.previewRestore     = true;
    samplePending_.previewRestoreAtMs = now_ms_ + 100;
    samplePending_.previewRestoreInst = se.instrumentId;

    // Refused for memory: nothing plays (nor one still queued), and the source is the clean audio.
    auto cancel_preview = [&] {
        host_.restore_fx_preview_backup();
        host_.stop_preview();
        se.playbackPosition = -1.0f;
        se.toolMessage = "PREVIEW CANCELLED: NOT ENOUGH MEMORY";
        set_status(s_, se.toolMessage, false);
    };

    // The FX row is auditioned by applying it, and the clean audio restored after.
    host_.restore_fx_preview_backup();
    if (!review && se.fx_armed()) {
        before_long_operation();
        if (!host_.save_fx_preview_backup(se.instrumentId)) { cancel_preview(); return; }
        try { host_.apply_sample_fx(se.instrumentId, se.fxType, se.fx_param()); }
        catch (const std::bad_alloc&) { cancel_preview(); return; }
    }

    // SYNC is auditioned from a copy (it changes the length), taking the pending PITCH with it.
    const songcore::SampleSync sync = review ? songcore::SampleSync{} : planned_sample_sync();
    const bool synced = (sync.kind != songcore::SampleSync::Kind::NONE);
    if (synced) before_long_operation();
    const int pitch = synced ? 0 : review ? reviewPitch : se.pitchSemitones;

    host_.set_preview_track(-1);   // a waveform being edited is not in the arrangement
    bool ok = false;
    try {
        ok = host_.preview_sample_editor(se.instrumentId, se.sourceMode, review ? first : se.selectionStart,
                                         review ? end : se.selectionEnd, se.totalFrames, pitch, sync,
                                         review ? reviewPan : -1);
    } catch (const std::bad_alloc&) { ok = false; }
    if (!ok) { cancel_preview(); return; }
    // A retry that plays clears the earlier refusal.
    if (se.toolMessage == "PREVIEW CANCELLED: NOT ENOUGH MEMORY") {
        se.toolMessage.clear();
        if (s_.statusMessage == "PREVIEW CANCELLED: NOT ENOUGH MEMORY") s_.statusMessage.clear();
    }
}

// ─── Opening and closing ─────────────────────────────────────────────────────────────────────────

void InputDispatcher::open_sample_editor(bool fromGranularCrop) {
    // A take from Record/Resample/Sources starts a new editor session. It must
    // never inherit a return destination belonging to an older Granular Crop.
    auto& grain=s_.sampleGranular;
    grain.cropReturn=false;grain.cropInstrument=-1;grain.cropProject=nullptr;
    const Instrument& ins = s_.project->instruments[static_cast<size_t>(s_.currentInstrument)];
    if (ins.instrumentType == songcore::InstrumentType::SOUNDFONT) return;

    const int page               = s_.sampleEditor.page;   // the editor opens on the page last used
    const bool audition          = s_.sampleEditor.sliceAudition;
    s_.sampleEditor              = SampleEditorState{};   // a fresh session, every time
    s_.sampleEditor.page         = page;
    s_.sampleEditor.sliceAudition = audition;
    s_.sampleEditor.sampleId     = s_.currentInstrument;
    s_.sampleEditor.instrumentId = s_.currentInstrument;
    s_.sampleEditor.cursorRow    = 1;
    s_.sampleEditor.cursorCol    = 0;

    if(s_.currentScreen!=ScreenType::SAMPLE_EDITOR)s_.previousScreen = s_.currentScreen;
    s_.currentScreen  = ScreenType::SAMPLE_EDITOR;
    init_sample_editor_state();
    if(fromGranularCrop){grain.cropReturn=true;grain.cropInstrument=s_.currentInstrument;grain.cropProject=s_.project;}
}

void InputDispatcher::init_sample_editor_state() {
    SampleEditorState& se  = s_.sampleEditor;
    const Instrument&  ins = s_.project->instruments[static_cast<size_t>(se.instrumentId)];

    // The NAME is the FILE's — it is what you will save back over.
    se.sampleFilePath = ins.sampleFilePath.value_or("");
    se.sampleName     = se.sampleFilePath.empty() ? "" : path_stem(se.sampleFilePath);

    se.totalFrames   = host_.sample_length(se.instrumentId);
    se.sampleRate    = host_.sample_rate_of(se.instrumentId);
    se.hasStereoData = host_.has_stereo_data(se.instrumentId);
    se.foldedStereo  = host_.is_folded_stereo(se.instrumentId);
    // BIT opens at the sample's own depth, which is also the highest it can offer.
    se.sourceBitDepth = host_.sample_bit_depth(se.instrumentId);
    se.bitDepth       = se.sourceBitDepth;

    // ⚠️ SOURCE opens on STEREO for a stereo sample: any other mode saves one channel.
    se.sourceMode = se.hasStereoData ? 2 /*STEREO*/ : 0;
    se.beatBpmGuess   = guess_loop_bpm(se.sampleName, se.totalFrames, se.sampleRate, s_.project->tempo);
    se.beatBpm        = 0;
    se.beatBpmGuessed = true;
    se.history.clear();   // a fresh editor session: nothing to undo or redo yet
    se.future.clear();
    se.pendingStep = {};
    se.sliceSettings = ins.sliceSettings;
    se.openSliceSettings = ins.sliceSettings;

    se.waveformData  = host_.sample_waveform(se.instrumentId, waveform_bins(), 0, 0,
                                             waveform_channel(se.sourceMode));
    se.overviewData = se.waveformData;

    // The selection opens on the instrument's own window, stored as 0..255 and scaled to frames here.
    if (se.totalFrames > 0) {
        se.selectionStart = (static_cast<int64_t>(ins.sampleStart) * se.totalFrames) / 255;
        se.selectionEnd   = (static_cast<int64_t>(ins.sampleEnd) * se.totalFrames) / 255;
        // ⚠️ An inverted window runs to the end, as the engine plays it.
        if (se.selectionStart >= se.selectionEnd) {
            // A START of 0xFF scales to the last frame; the tail must be at least one frame wide.
            se.selectionStart = std::min<int64_t>(se.selectionStart, se.totalFrames - 1);
            se.selectionEnd   = se.totalFrames;
        }
    } else {
        se.selectionStart = 0;
        se.selectionEnd   = 0;
    }

    // The file's markers, from the project. ⚠️ Made sorted, unique and strictly inside the sample — the
    // only door they come in through, and slice_bounds reads neighbours as one slice's edges.
    se.fileMarkers.clear();
    se.fileMarkers.reserve(ins.sliceMarkers.size());
    for (const int64_t m : ins.sliceMarkers)
        if (m >= 1 && m < static_cast<int64_t>(se.totalFrames)) se.fileMarkers.push_back(static_cast<int>(m));
    std::sort(se.fileMarkers.begin(), se.fileMarkers.end());
    se.fileMarkers.erase(std::unique(se.fileMarkers.begin(), se.fileMarkers.end()), se.fileMarkers.end());

    // ⚠️ Both other lists open empty: an empty detector list re-detects, and hand-placed frames index
    // the old audio.
    se.transientMarkers.clear();
    se.manualMarkers.clear();
    se.manualKeyMethod = -1;
    se.manualKeyParam  = -1;
    se.sliceIndex = 0;
    // ⚠️ sliceMethod survives, so a second sample keeps TRANSIENT.

    se.isModified       = false;
    se.showConfirmClose = false;
    se.playbackPosition = -1.0f;
    if (se.toolMessage == FIRST_BEAT_SAMPLE_HINT) se.toolMessage.clear();
}

void InputDispatcher::close_sample_editor(bool viaBack) {
    // Left without saving: this session's marks go, so the pitch and pan that followed them go too.
    if (s_.sampleEditor.isModified && s_.sampleEditor.sliceSettings != s_.sampleEditor.openSliceSettings) {
        s_.sampleEditor.sliceSettings = s_.sampleEditor.openSliceSettings;
        store_slice_settings();
    }
    // An audition still ringing or still queued (from any slot, the original's too) ends here.
    host_.stop_preview();
    s_.sampleEditor.playbackPosition = -1.0f;
    // Pay any pending audition restore now, or it lands on a slot no longer on screen.
    run_due_sample_preview_restore(/*force=*/true);

    host_.restore_fx_preview_backup();          // drop an un-applied FX preview
    host_.free_sample_undo(s_.sampleEditor.instrumentId);   // unreachable once the editor is gone
    host_.clear_previews();                     // the 254/255 scratch slots

    s_.currentScreen = s_.previousScreen;
    resume_sample_granular_from_editor(viaBack);
}

void InputDispatcher::resume_sample_granular_from_editor(bool viaBack){
    auto& grain=s_.sampleGranular;if(!grain.cropReturn)return;
    const bool matches=grain.cropProject==s_.project&&grain.cropInstrument==s_.sampleEditor.instrumentId;
    grain.cropReturn=false;grain.cropInstrument=-1;grain.cropProject=nullptr;
    if(!matches)return;
    grain.open=true;grain.nextPollMs=0;grain.waveformReady=false;grain.waveformInstrument=-1;
    grain.returnReleaseMask|=viaBack?2u:s_.aHeld?1u:0u;
    s_.currentInstrument=s_.sampleEditor.instrumentId;s_.studioOpen=true;s_.studioTab=0;s_.studioHelp=false;
    s_.studioAUsed=false;s_.studioBUsed=false;s_.studioMessage="Returned to Sample Granular / source refreshed";
}

// ─── The selection: A+DPAD on rows 3..8 ──────────────────────────────────────────────────────────

void InputDispatcher::nudge_selection_edge(int64_t delta) {
    SampleEditorState& se = s_.sampleEditor;
    se.viewCenter = -1;
    se.picks.clear();   // a range chosen by hand replaces the picks

    // An empty slot reaches this (EDIT, DOWN, DOWN, A+RIGHT), and the clamps would have lo > hi.
    if (se.totalFrames <= 0) return;

    const int64_t maxFrame = se.totalFrames;
    const int     dir      = (delta >= 0) ? 1 : -1;
    // A selection from elsewhere (an older length) is brought inside the buffer first, at least
    // one frame wide, so the clamps below always have lo <= hi.
    se.selectionStart = std::clamp<int64_t>(se.selectionStart, 0, maxFrame - 1);
    se.selectionEnd   = std::clamp<int64_t>(se.selectionEnd, se.selectionStart + 1, maxFrame);

    // SNAP: the nearest zero crossing in the direction of travel, ⚠️ in the signal SAVE writes.
    auto snap = [&](int64_t f) -> int64_t {
        if (!se.snapEnabled) return f;
        return host_.find_zero_crossing(se.instrumentId, static_cast<int>(f), dir, se.sourceMode);
    };

    if (se.cursorCol == 0) {
        // START can never reach END — an inverted selection is not a selection.
        const int64_t raw = std::clamp<int64_t>(se.selectionStart + delta, 0, se.selectionEnd - 1);
        se.selectionStart = std::min<int64_t>(snap(raw), se.selectionEnd - 1);
    } else {
        const int64_t raw = std::clamp<int64_t>(se.selectionEnd + delta, se.selectionStart + 1, maxFrame);
        se.selectionEnd   = std::clamp<int64_t>(snap(raw), se.selectionStart + 1, maxFrame);
    }
}

// ─── The slice markers: A+DPAD and A+B on row 11 ─────────────────────────────────────────────────

namespace {

/**
 * Put boundary `k` at `want` (or make one when `k` is past the list) and return its new index, −1 when
 * there is no room. Its number follows its position. ⚠️ Two never share a frame: a taken landing is
 * stepped past. Frame 0 and the last frame are the bounds, never boundaries.
 */
int place_slice_marker(std::vector<SliceMarker>& m, int k, int64_t want, int dir, int totalFrames) {
    const int64_t last = static_cast<int64_t>(totalFrames) - 1;
    if (last < 1) return -1;   // no room for an interior boundary at all

    // ⚠️ By index: the dragged boundary must not collide with itself.
    const auto taken = [&](int64_t f) {
        for (int i = 0; i < static_cast<int>(m.size()); ++i)
            if (i != k && static_cast<int64_t>(m[static_cast<size_t>(i)].frame) == f) return true;
        return false;
    };

    int64_t at = std::clamp<int64_t>(want, 1, last);
    while (at >= 1 && at <= last && taken(at)) at += dir;
    if (at < 1 || at > last) return -1;   // walked off the end through a wall of boundaries

    // ⚠️ Move, never rebuild: originFrame is the identity. A new one has none (−1).
    if (k >= 0 && k < static_cast<int>(m.size())) m[static_cast<size_t>(k)].frame = static_cast<int>(at);
    else                                          m.push_back(SliceMarker{static_cast<int>(at), -1});
    std::sort(m.begin(), m.end(),
              [](const SliceMarker& a, const SliceMarker& b) { return a.frame < b.frame; });

    for (int i = 0; i < static_cast<int>(m.size()); ++i)
        if (static_cast<int64_t>(m[static_cast<size_t>(i)].frame) == at) return i;
    return -1;   // unreachable: the frame was just written and the frames are unique
}

}  // namespace

/** Copy what the method shows into the editable list, stamped with its (method, parameter). */
void InputDispatcher::materialise_manual_markers() {
    SampleEditorState& se = s_.sampleEditor;
    if (se.manual_markers_live()) return;

    // ⚠️ Each copy keeps its origin: after a drag the index no longer says which cut it was.
    se.manualMarkers.clear();
    if (se.sliceMethod == SampleEditorModule::SLICE_TRANSIENT || se.sliceMethod == SampleEditorModule::SLICE_BEAT) {
        for (const int f : se.method_markers()) se.manualMarkers.push_back(SliceMarker{f, f});
    } else if (se.sliceMethod == SampleEditorModule::SLICE_DIVIDE) {
        for (const int f : divide_points(se.totalFrames, se.sliceDivisions))
            se.manualMarkers.push_back(SliceMarker{f, f});
    } else if (se.sliceMethod == SampleEditorModule::SLICE_MANUAL) {
        // ⚠️ Origin −1: a file cue point has no computed home, so A+B removes it.
        for (const int f : se.fileMarkers) se.manualMarkers.push_back(SliceMarker{f, -1});
    }
    se.manualKeyMethod = se.sliceMethod;
    se.manualKeyParam  = se.manual_key_param();
}

/** The selection follows row 11's slice. ⚠️ Every boundary or cursor move ends here, so START plays
 *  the slice as it now is. */
void InputDispatcher::select_current_slice() {
    SampleEditorState& se = s_.sampleEditor;
    int64_t start = 0, end = 0;
    se.slice_selection(se.sliceIndex, start, end);
    se.selectionStart = start;
    se.selectionEnd   = end;
}

void InputDispatcher::nudge_slice_marker(int64_t delta) {
    SampleEditorState& se = s_.sampleEditor;
    se.viewCenter = -1;

    // An empty slot reaches this screen; `std::clamp` with lo > hi is UB.
    if (se.totalFrames <= 0 || delta == 0) return;
    if (se.markDragSlice != se.sliceIndex) {   // the drag's first step: UNDO puts the mark back here
        remember_marks();
        se.markDragSlice = se.sliceIndex;
    }
    // On a picked slice, every picked start moves with it.
    if (se.picks.size() > 1 && se.picked(se.sliceIndex)) {
        nudge_picked_starts(delta);
        return;
    }

    const bool manual = se.sliceMethod == SampleEditorModule::SLICE_MANUAL;
    const int  k      = se.slice_marker_index();

    // Slice 00's left edge is the sample's start. Under MANUAL a rightward drag makes a boundary there.
    if (k < 0 && (!manual || delta < 0)) return;

    materialise_manual_markers();
    std::vector<SliceMarker>& m = se.manualMarkers;

    // A boundary past the end of the list is MANUAL's next free slot, born on the boundary to its left.
    if (k >= static_cast<int>(m.size()) && !manual) return;
    const int64_t from = (k >= 0 && k < static_cast<int>(m.size()))
                             ? static_cast<int64_t>(m[static_cast<size_t>(k)].frame)
                             : (k < 0 || m.empty() ? 0 : static_cast<int64_t>(m.back().frame));

    const int dir  = (delta > 0) ? 1 : -1;
    int64_t   want = from + delta;
    // SNAP (row 2) applies to boundaries as to selection edges, searching in the direction of travel.
    if (se.snapEnabled)
        want = host_.find_zero_crossing(
            se.instrumentId,
            static_cast<int>(std::clamp<int64_t>(want, 0, static_cast<int64_t>(se.totalFrames) - 1)),
            dir, se.sourceMode);

    const int landed = place_slice_marker(m, k, want, dir, se.totalFrames);
    if (landed < 0) return;

    se.sliceIndex = landed + 1;   // the boundary's own number — marker `j` is the left edge of slice j+1
    select_current_slice();
}

void InputDispatcher::reset_slice_marker() {
    SampleEditorState& se = s_.sampleEditor;

    const int k = se.slice_marker_index();
    if (k < 0) return;   // slice 00's left edge is the sample's own start: no boundary, nothing to undo
    remember_marks();
    se.picks.clear();

    // ⚠️ Materialise first: under MANUAL it may be a cue point not yet copied.
    materialise_manual_markers();
    std::vector<SliceMarker>& m = se.manualMarkers;
    if (k >= static_cast<int>(m.size())) return;      // MANUAL's free slot holds no boundary yet

    // Its own origin, never its index (after a crossing, another cut's).
    const int origin = m[static_cast<size_t>(k)].originFrame;

    if (origin < 0 || origin == m[static_cast<size_t>(k)].frame) {
        // Placed by hand, from the file, or still where it was found: A+B removes it, and the cuts are
        // the user's from here. ⚠️ An empty list keeps its stamp, or the read falls back to the file's
        // cue points and undoes every delete.
        m.erase(m.begin() + k);
        slice_settings_merge(k + 1);
        take_cuts_as_own();
    } else {
        // ⚠️ Through `place_slice_marker`: a neighbour may have been dragged across that position since.
        const int landed = place_slice_marker(m, k, origin, +1, se.totalFrames);
        if (landed < 0) return;
        se.sliceIndex = landed + 1;
    }

    select_current_slice();
}

/** Where ADD @S cuts: at S when S was moved inside a slice (not onto a cut), otherwise the middle of
 *  the slice on row 11, so pressing again splits the new slice again. −1: nothing to split. */
int64_t InputDispatcher::split_point() const {
    const SampleEditorState& se = s_.sampleEditor;
    if (se.totalFrames < 2) return -1;
    const int64_t s = se.selectionStart;
    bool onCut = s <= 0 || s >= se.totalFrames;
    for (int k = 0; !onCut && k < se.marker_count(); ++k) onCut = se.marker_position(k) == s;
    if (!onCut) return s;
    int64_t a = 0, b = 0;
    se.slice_bounds(se.sliceMethod == SampleEditorModule::SLICE_OFF ? 0 : se.sliceIndex, a, b);
    if (b - a < 2) return -1;
    int64_t mid = a + (b - a) / 2;
    if (se.snapEnabled) {
        const int64_t snapped = host_.find_zero_crossing(se.instrumentId, static_cast<int>(mid), 0, se.sourceMode);
        if (snapped > a && snapped < b) mid = snapped;
    }
    return mid;
}

/** A cut at `at` (the cursor follows it), under any method; the cuts become the user's. */
void InputDispatcher::add_cut_at(int64_t at) {
    SampleEditorState& se = s_.sampleEditor;
    if (at <= 0 || at >= se.totalFrames) {
        se.toolMessage = "SLICE TOO SHORT TO SPLIT";
        return;
    }
    remember_marks();
    se.picks.clear();   // a new mark renumbers the slices
    if (se.sliceMethod == SampleEditorModule::SLICE_OFF) se.sliceMethod = SampleEditorModule::SLICE_MANUAL;
    materialise_manual_markers();
    auto& markers = se.manualMarkers;
    const auto it = std::lower_bound(markers.begin(), markers.end(), at,
                                     [](const SliceMarker& m, int64_t frame) { return m.frame < frame; });
    const int index = static_cast<int>(it - markers.begin());
    if (it == markers.end() || it->frame != at) {
        if (markers.size() >= songcore::PROGRAM_SLICE_MARKERS) {
            se.toolMessage = "SLICE LIMIT: 256 BOUNDARIES";
            set_status(s_, se.toolMessage, false);
            return;
        }
        markers.insert(it, {static_cast<int>(at), -1});
        slice_settings_split(index);
    }
    take_cuts_as_own();
    se.sliceIndex = index + 1;
    select_current_slice();
}

/** A on ADD @S went down: show where it will cut. A+D-pad moves it while A is held. */
void InputDispatcher::start_pending_cut() {
    SampleEditorState& se = s_.sampleEditor;
    if (se.placingCut) return;   // A again while placing: its release places the mark
    se.pendingCut = split_point();
    se.pendingMoved = false;
    if (se.pendingCut >= 0) se.toolMessage = "A+ARROWS: MOVE / RELEASE: ADD / B: CANCEL";
}

void InputDispatcher::move_pending_cut(int64_t delta) {
    SampleEditorState& se = s_.sampleEditor;
    int64_t want = std::clamp<int64_t>(se.pendingCut + delta, 1, se.totalFrames - 1);
    if (se.snapEnabled)
        want = host_.find_zero_crossing(se.instrumentId, static_cast<int>(want), delta > 0 ? 1 : -1, se.sourceMode);
    se.pendingCut = std::clamp<int64_t>(want, 1, se.totalFrames - 1);
    se.pendingMoved = true;
    // Zoomed in, the view follows the line.
    if (se.pendingCut < se.view_start() || se.pendingCut >= se.view_end()) se.viewCenter = se.pendingCut;
}

/** A came up. Held and moved, or A again while placing: the mark goes where the line is. A tap that
 *  moved nothing keeps the line up to place it exactly. Another button that took the hold drops it. */
void InputDispatcher::finish_pending_cut(bool commit) {
    SampleEditorState& se = s_.sampleEditor;
    if (commit && !se.placingCut && !se.pendingMoved) {
        se.placingCut = true;
        se.toolMessage = "ARROWS: MOVE / START: LISTEN / A: ADD / B: CANCEL";
        return;
    }
    const int64_t at = se.pendingCut;
    cancel_pending_cut();
    if (commit) add_cut_at(at);
}

void InputDispatcher::cancel_pending_cut() {
    SampleEditorState& se = s_.sampleEditor;
    se.pendingCut = -1;
    se.placingCut = false;
    se.pendingMoved = false;
    se.toolMessage.clear();
}

/** Plays one slice from its start to its end, at its SLICE PITCH and PAN, cutting off whatever the editor was playing. */
void InputDispatcher::audition_slice(int slice) {
    SampleEditorState& se = s_.sampleEditor;
    int64_t a = 0, b = 0;
    se.slice_bounds(slice, a, b);
    if (b <= a) return;
    if (se.playbackPosition >= 0.0f && !host_.is_playing()) {   // a second START would stop it instead
        host_.stop_preview();
        se.playbackPosition = -1.0f;
    }
    sample_editor_audition(a, b, se.slice_setting(slice).pitch, se.slice_setting(slice).pan);
}

/** SLICE PITCH and PAN to the instrument, without the trailing defaults; the engine hears them at once. */
void InputDispatcher::store_slice_settings() {
    SampleEditorState& se = s_.sampleEditor;
    if (se.instrumentId < 0 || se.instrumentId >= static_cast<int>(s_.project->instruments.size())) return;
    auto settings = se.sliceSettings;
    while (!settings.empty() && settings.back() == songcore::Instrument::SliceSetting{}) settings.pop_back();
    auto& ins = host_.edit_project().instruments[static_cast<size_t>(se.instrumentId)];
    if (ins.sliceSettings == settings) return;
    ins.sliceSettings = std::move(settings);
    host_.push_instrument(se.instrumentId);
    mark_modified();
}

/** A new mark splits `slice`: both halves keep its PITCH and PAN, and the slices after move up one. */
void InputDispatcher::slice_settings_split(int slice) {
    SampleEditorState& se = s_.sampleEditor;
    if (slice < 0 || slice >= static_cast<int>(se.sliceSettings.size())) return;
    se.sliceSettings.insert(se.sliceSettings.begin() + slice + 1, se.sliceSettings[static_cast<size_t>(slice)]);
    store_slice_settings();
}

/** A removed mark joins `slice` to the one before: it goes, and the slices after move down one. */
void InputDispatcher::slice_settings_merge(int slice) {
    SampleEditorState& se = s_.sampleEditor;
    if (slice < 0 || slice >= static_cast<int>(se.sliceSettings.size())) return;
    se.sliceSettings.erase(se.sliceSettings.begin() + slice);
    store_slice_settings();
}

std::vector<std::pair<int, int>> InputDispatcher::picked_ranges() const {
    const SampleEditorState& se = s_.sampleEditor;
    const auto slices = current_slices();
    std::vector<int> sorted = se.picks;
    std::sort(sorted.begin(), sorted.end());
    std::vector<std::pair<int, int>> out;
    for (const int k : sorted) {
        if (k < 0 || k >= static_cast<int>(slices.size())) continue;
        const int a = static_cast<int>(std::clamp<int64_t>(slices[static_cast<size_t>(k)].first, 0, se.totalFrames));
        const int b = static_cast<int>(std::clamp<int64_t>(slices[static_cast<size_t>(k)].second, a, se.totalFrames));
        if (a < b) out.push_back({a, b});
    }
    return out;
}

/** The picking mode (EDIT's PICK SLICES): LEFT/RIGHT move the highlight, UP/DOWN 4 slices; A picks, or on
 *  a pick ends the mode; B unpicks the slice (or the last pick, or with none leaves); a long B clears
 *  all; START plays the slice; R+LEFT/RIGHT leaves with the picks kept. */
GestureResult InputDispatcher::sample_editor_picking(Gesture g) {
    SampleEditorState& se = s_.sampleEditor;
    std::vector<std::pair<int64_t, int64_t>> slices;
    try { slices = current_slices(); } catch (const std::bad_alloc&) { return GestureResult::TAKEN; }
    const int n = static_cast<int>(slices.size());
    if (n < 1) { se.picking = false; return GestureResult::PASS; }
    se.pickCursor = std::clamp(se.pickCursor, 0, n - 1);
    auto move = [&](int by) {
        const int before = se.pickCursor;
        se.pickCursor = std::clamp(se.pickCursor + by, 0, n - 1);
        const auto& sl = slices[static_cast<size_t>(se.pickCursor)];
        if (sl.first < se.view_start() || sl.second > se.view_end()) se.viewCenter = sl.first + (sl.second - sl.first) / 2;
        if (se.sliceAudition && se.pickCursor != before) audition_slice(se.pickCursor);
    };
    switch (g) {
        case Gesture::DPAD_LEFT:  move(-1); return GestureResult::TAKEN;
        case Gesture::DPAD_RIGHT: move(+1); return GestureResult::TAKEN;
        case Gesture::DPAD_UP:    move(+4); return GestureResult::TAKEN;
        case Gesture::DPAD_DOWN:  move(-4); return GestureResult::TAKEN;
        case Gesture::A:
            if (se.picked(se.pickCursor)) {
                se.picking = false;
                se.toolMessage = std::to_string(se.picks.size()) + " SLICES PICKED";
            } else {
                se.picks.push_back(se.pickCursor);
            }
            return GestureResult::TAKEN;
        case Gesture::B: {
            const auto it = std::find(se.picks.begin(), se.picks.end(), se.pickCursor);
            if (it != se.picks.end()) se.picks.erase(it);
            else if (!se.picks.empty()) se.picks.pop_back();
            else se.picking = false;
            return GestureResult::TAKEN;
        }
        case Gesture::START:
            audition_slice(se.pickCursor);
            return GestureResult::TAKEN;
        case Gesture::R_LEFT: case Gesture::R_RIGHT:
            se.picking = false;          // leaves; the page changes as usual, the picks stay
            return GestureResult::PASS;
        case Gesture::R_UP: case Gesture::R_DOWN: case Gesture::SELECT:
            return GestureResult::PASS;  // zoom and help as usual
        default:
            return GestureResult::TAKEN;
    }
}

bool InputDispatcher::on_b_held() {
    SampleEditorState& se = s_.sampleEditor;
    if (s_.currentScreen != ScreenType::SAMPLE_EDITOR || !se.picking) return false;
    se.picks.clear();
    se.toolMessage = "PICKS CLEARED";
    return true;
}

/** Every picked slice's start moves by the same amount, and the group stops where one would reach its
 *  neighbour, so the slices keep their order and the picks still name them. Slice 00's start stays. */
void InputDispatcher::nudge_picked_starts(int64_t delta) {
    SampleEditorState& se = s_.sampleEditor;
    materialise_manual_markers();
    std::vector<SliceMarker>& m = se.manualMarkers;
    const int count = static_cast<int>(m.size());
    std::vector<int> moving;
    for (const int k : se.picks)
        if (k >= 1 && k - 1 < count) moving.push_back(k - 1);
    if (moving.empty()) return;
    auto moves = [&](int j) { return std::find(moving.begin(), moving.end(), j) != moving.end(); };
    int64_t room = delta > 0 ? delta : -delta;
    for (const int j : moving) {
        const int64_t at = m[static_cast<size_t>(j)].frame;
        if (delta > 0) {
            if (j + 1 < count && moves(j + 1)) continue;
            const int64_t next = j + 1 < count ? m[static_cast<size_t>(j + 1)].frame : se.totalFrames;
            room = std::min(room, next - at - 1);
        } else {
            if (j > 0 && moves(j - 1)) continue;
            const int64_t prev = j > 0 ? m[static_cast<size_t>(j - 1)].frame : 0;
            room = std::min(room, at - prev - 1);
        }
    }
    if (room <= 0) return;
    for (const int j : moving) m[static_cast<size_t>(j)].frame += static_cast<int>(delta > 0 ? room : -room);
    se.toolMessage = "MOVING " + std::to_string(moving.size()) + " PICKED STARTS";
    select_current_slice();
}

/** The marks, method and slice as they are now, as a history step. Throws std::bad_alloc. */
SampleEditorState::HistoryStep InputDispatcher::marks_now(bool audio) const {
    const SampleEditorState& se = s_.sampleEditor;
    SampleEditorState::HistoryStep step;
    step.audio                 = audio;
    step.marks.length          = se.totalFrames;
    step.marks.fileMarkers     = se.fileMarkers;
    step.marks.manualMarkers   = se.manualMarkers;
    step.marks.manualKeyMethod = se.manualKeyMethod;
    step.marks.manualKeyParam  = se.manualKeyParam;
    step.method                = se.sliceMethod;
    step.slice                 = se.sliceIndex;
    return step;
}

/** A mark edit is about to happen: the marks before it become an UNDO step. False: no memory for it
 *  (the edit still happens, without its undo). */
bool InputDispatcher::remember_marks() {
    SampleEditorState& se = s_.sampleEditor;
    se.markDragSlice = -1;
    try {
        se.history.push_back(marks_now(/*audio=*/false));
    } catch (const std::bad_alloc&) {
        return false;
    }
    se.future.clear();
    host_.clear_sample_redo(se.instrumentId);
    return true;
}

/** An audio step went through (its backup committed, or a level edit): it joins the history, and the
 *  oldest steps go when the engine has dropped their sound for memory. */
void InputDispatcher::push_audio_step(SampleEditorState::HistoryStep step) {
    SampleEditorState& se = s_.sampleEditor;
    step.audio = true;
    se.history.push_back(std::move(step));
    se.future.clear();
    const int depth = host_.undo_depth(se.instrumentId);
    int audioSteps = 0;
    for (const auto& h : se.history) audioSteps += h.audio ? 1 : 0;
    while (audioSteps > depth && !se.history.empty()) {   // up to and with the oldest audio step
        audioSteps -= se.history.front().audio ? 1 : 0;
        se.history.erase(se.history.begin());
    }
}

/** The marks, method and slice a history step holds, when they belong to audio of this length. */
void InputDispatcher::apply_marks(const SampleEditorState::HistoryStep& step) {
    SampleEditorState& se = s_.sampleEditor;
    if (step.marks.length != se.totalFrames) return;
    se.fileMarkers     = step.marks.fileMarkers;
    se.manualMarkers   = step.marks.manualMarkers;
    se.manualKeyMethod = step.marks.manualKeyMethod;
    se.manualKeyParam  = step.marks.manualKeyParam;
    se.sliceMethod     = step.method;
    se.sliceIndex      = std::clamp(step.slice, 0, se.slice_index_ceiling());
}

/** RATE and BIT show the step the restored buffer stands on. */
void InputDispatcher::show_restored_format() {
    SampleEditorState& se = s_.sampleEditor;
    const int factor = host_.sample_rate_factor(se.instrumentId);
    se.rateMode = factor >= 4 ? 2 : (factor >= 2 ? 1 : 0);
    const int bits = host_.sample_level_bits(se.instrumentId);
    se.bitDepth = bits > 0 ? bits : se.sourceBitDepth;
    se.sampleRate = host_.sample_rate_of(se.instrumentId);
}

/** UNDO (its button, SELECT+UP): one step back, audio or marks; what was undone can come back with REDO. */
void InputDispatcher::sample_editor_undo() {
    SampleEditorState& se = s_.sampleEditor;
    const int instId = se.instrumentId;
    if (se.history.empty()) { se.toolMessage = "NOTHING TO UNDO"; return; }
    // An auditioned effect has processed the sample itself: the clean audio comes back first.
    run_due_sample_preview_restore(/*force=*/true);
    host_.restore_fx_preview_backup();
    before_long_operation();
    SampleEditorState::HistoryStep back;
    try { back = marks_now(se.history.back().audio); } catch (const std::bad_alloc&) { se.toolMessage = "UNDO REFUSED: NOT ENOUGH MEMORY"; return; }
    SampleEditorState::HistoryStep step = std::move(se.history.back());
    se.history.pop_back();
    se.picks.clear();
    se.markDragSlice = -1;
    if (!step.audio) {
        apply_marks(step);
        select_current_slice();
        se.future.push_back(std::move(back));
        se.toolMessage = "MARKS BACK";
        return;
    }
    const int depthBefore = host_.undo_depth(instId);
    const int lengthBefore = se.totalFrames;
    const bool bufferBack = host_.undo_sample(instId);
    if (host_.undo_depth(instId) == depthBefore) {   // refused for memory: nothing changed
        se.history.push_back(std::move(step));
        se.toolMessage = "UNDO REFUSED: NOT ENOUGH MEMORY";
        return;
    }
    show_restored_format();
    // An in-place cleanup's undo keeps the user's slices and selection.
    // Bounds must be rebuilt only when the restored audio has another length.
    const int lengthAfter = host_.sample_length(instId);
    const bool lengthChanged = lengthAfter != lengthBefore;
    const auto& kept = step.marks;
    // Undoing an edit that reset the markers (a cut, a crop, a SYNC: even one that kept the length)
    // brings back the markers of the audio it restores.
    const bool restoreKept = bufferBack && kept.restoreOnUndo && kept.length == lengthAfter;
    // Undoing an in-place edit keeps the markers as they are now; if the length moves (the RATE basis
    // came back with it), they move with it.
    auto current = std::make_tuple(se.fileMarkers, se.manualMarkers, se.manualKeyMethod, se.manualKeyParam);
    if (!restoreKept && lengthChanged) {
        rescale_positions(se, lengthBefore, lengthAfter);
        current = std::make_tuple(se.fileMarkers, se.manualMarkers, se.manualKeyMethod, se.manualKeyParam);
    }
    refresh_sample_view(/*reset_selection=*/lengthChanged);
    if (restoreKept) {
        se.fileMarkers     = kept.fileMarkers;
        se.manualMarkers   = kept.manualMarkers;
        se.manualKeyMethod = kept.manualKeyMethod;
        se.manualKeyParam  = kept.manualKeyParam;
    } else if (lengthChanged) {
        std::tie(se.fileMarkers, se.manualMarkers, se.manualKeyMethod, se.manualKeyParam) = current;
    }
    // ⚠️ `isModified` is NOT cleared: an undo is a step back, not back to the file.
    se.slicePosition = std::clamp<int64_t>(se.slicePosition, 0, se.totalFrames);
    se.future.push_back(std::move(back));
}

/** REDO (its button, SELECT+DOWN): the step UNDO took back, with the marks it had then. */
void InputDispatcher::sample_editor_redo() {
    SampleEditorState& se = s_.sampleEditor;
    const int instId = se.instrumentId;
    if (se.future.empty()) { se.toolMessage = "NOTHING TO REDO"; return; }
    run_due_sample_preview_restore(/*force=*/true);
    host_.restore_fx_preview_backup();
    before_long_operation();
    SampleEditorState::HistoryStep back;
    try { back = marks_now(se.future.back().audio); } catch (const std::bad_alloc&) { se.toolMessage = "REDO REFUSED: NOT ENOUGH MEMORY"; return; }
    SampleEditorState::HistoryStep step = std::move(se.future.back());
    se.future.pop_back();
    se.picks.clear();
    se.markDragSlice = -1;
    if (step.audio) {
        const int lengthBefore = se.totalFrames;
        if (!host_.redo_sample(instId)) {
            se.future.push_back(std::move(step));
            se.toolMessage = "REDO REFUSED: NOT ENOUGH MEMORY";
            return;
        }
        show_restored_format();
        refresh_sample_view(/*reset_selection=*/host_.sample_length(instId) != lengthBefore);
    }
    apply_marks(step);
    select_current_slice();
    se.history.push_back(std::move(back));
    se.toolMessage = step.audio ? "REDONE" : "MARKS AGAIN";
}

void InputDispatcher::clear_slice_cuts() {
    SampleEditorState& se = s_.sampleEditor;
    if (current_slices().size() <= 1) return;   // DIVIDE's own cuts count: they are not in a list
    const bool kept = remember_marks();
    se.picks.clear();
    if (!kept) {
        se.toolMessage = "NOT ENOUGH MEMORY TO KEEP THE MARKS";
        set_status(s_, se.toolMessage, false);
        return;
    }
    se.manualMarkers.clear();
    se.sliceSettings.clear();
    store_slice_settings();
    se.sliceMethod = SampleEditorModule::SLICE_MANUAL;   // an empty MANUAL list: one slice, the whole sample
    se.manualKeyMethod = se.sliceMethod;
    se.manualKeyParam = 0;
    se.isModified = true;
    se.sliceIndex = 0;
    select_current_slice();   // one slice again: the whole sample, as before any mark
    se.toolMessage = "MARKS CLEARED / UNDO BRINGS THEM BACK";
}

void InputDispatcher::take_cuts_as_own() {
    SampleEditorState& se = s_.sampleEditor;
    for (auto& m : se.manualMarkers) m.originFrame = -1;   // A+B now deletes any of them
    se.isModified = true;
    if (se.sliceMethod == SampleEditorModule::SLICE_MANUAL) return;
    se.sliceMethod     = SampleEditorModule::SLICE_MANUAL;
    se.manualKeyMethod = se.sliceMethod;
    se.manualKeyParam  = 0;
    se.toolMessage     = "YOUR MARKS NOW / MODE MANUAL";
}

/**
 * Cut a boundary at the playhead, while the sample sounds, under any method (the cuts become the
 * user's). The frame is the playhead as A went down (the line the user tapped to); SNAP searches
 * backward, since a tap is always late.
 */
void InputDispatcher::tap_slice_marker() {
    SampleEditorState& se = s_.sampleEditor;

    // Consumed: a press that ended in an A+DPAD must not leave a snapshot for the next tap.
    const float at                  = samplePending_.sliceTapPlayhead;
    samplePending_.sliceTapPlayhead = -1.0f;

    if (se.sliceMethod == SampleEditorModule::SLICE_OFF) return;
    if (se.totalFrames <= 0 || at < 0.0f) return;

    const int64_t last = static_cast<int64_t>(se.totalFrames) - 1;
    int64_t       want = std::clamp<int64_t>(
        static_cast<int64_t>(at * static_cast<float>(se.totalFrames)), 0, last);
    if (se.snapEnabled)
        want = host_.find_zero_crossing(se.instrumentId, static_cast<int>(want), -1, se.sourceMode);

    materialise_manual_markers();
    std::vector<SliceMarker>& m = se.manualMarkers;

    // ⚠️ Past the end of the list on purpose: a tap always MAKES a boundary (origin −1, so A+B removes it).
    const int landed = place_slice_marker(m, static_cast<int>(m.size()), want, +1, se.totalFrames);
    if (landed < 0) return;
    slice_settings_split(landed);

    take_cuts_as_own();
    se.picks.clear();
    se.sliceIndex = landed + 1;   // the cursor follows the cut onto the slice it opens
    select_current_slice();
}

// ─── RATE and BIT: the two cells that rebuild the audio ──────────────────────────────────────────

void InputDispatcher::apply_sample_rate_and_bits() {
    before_long_operation();
    SampleEditorState& se     = s_.sampleEditor;
    const int          factor = (se.rateMode == 1) ? 2 : (se.rateMode == 2) ? 4 : 1;
    const int          oldLen = se.totalFrames;

    // ⚠️ Notes already scheduled (up to LONG_OPERATION_MS) keep the old base frequency.
    host_.apply_rate_and_bits(se.instrumentId, factor, se.bitDepth);
    {   // A refused step (too short a buffer) stays where it was: no change, nothing modified.
        const int done = host_.sample_rate_factor(se.instrumentId);
        se.rateMode = done >= 4 ? 2 : (done >= 2 ? 1 : 0);
        if (done != factor) {
            se.toolMessage = "TOO SHORT FOR THIS RATE";
            set_status(s_, se.toolMessage, false);
            return;
        }
    }

    const int newLen = host_.sample_length(se.instrumentId);
    rescale_positions(se, oldLen, newLen);
    se.totalFrames = newLen;
    se.viewCenter = -1;
    se.zoomLevel = std::clamp(se.zoomLevel, 0, se.max_zoom());
    se.sampleRate  = host_.sample_rate_of(se.instrumentId);
    se.waveformData = host_.sample_waveform(se.instrumentId, waveform_bins(), 0, 0,
                                            waveform_channel(se.sourceMode));
    se.isModified = true;
}

// ─── The view, after an op ───────────────────────────────────────────────────────────────────────

void InputDispatcher::refresh_sample_view(bool reset_selection) {
    SampleEditorState& se     = s_.sampleEditor;
    const int          newLen = host_.sample_length(se.instrumentId);
    se.totalFrames = newLen;
    se.transientScanReady = false;
    se.transientMarkers.clear();

    // ⚠️ Reset, not clamp: a clamped selection after a shortening op is one the user never made.
    if (reset_selection) {
        se.selectionStart = 0;
        se.selectionEnd   = newLen;

        // ⚠️ And the instrument's START/END and LOOP: 0-255 fractions of the buffer, re-aimed by a
        // length change. The ops reset the engine's copy; this is the project's.
        Instrument& ins = host_.edit_project().instruments[static_cast<size_t>(se.instrumentId)];
        if (ins.sampleStart != 0x00 || ins.sampleEnd != 0xFF ||
            ins.loopStart   != 0x00 || ins.loopEnd   != 0xFF) {
            ins.sampleStart = 0x00;
            ins.sampleEnd   = 0xFF;
            ins.loopStart   = 0x00;
            ins.loopEnd     = 0xFF;
            host_.push_instrument(se.instrumentId);
            mark_modified();
        }

        // ⚠️ And every marker list: they index audio just replaced, and a stale line looks right. This
        // also keeps a save after a resize from writing back half the old cue points.
        se.fileMarkers.clear();
        se.manualMarkers.clear();
        se.manualKeyMethod = -1;
        se.manualKeyParam  = -1;
        se.sliceIndex      = 0;   // the ceiling has just collapsed to a single slice, the whole sample
    }

    // The picture is the last step and never the reason an edit is half done: without the memory
    // for it the editor stays on the new audio, with no waveform and a word saying why.
    try {
        se.waveformData = host_.sample_waveform(se.instrumentId, waveform_bins(),
                                                static_cast<int>(se.view_start()),
                                                static_cast<int>(se.view_end()),
                                                waveform_channel(se.sourceMode));
        se.overviewData = host_.sample_waveform(se.instrumentId, waveform_bins(), 0, newLen,
                                              waveform_channel(se.sourceMode));
    } catch (const std::bad_alloc&) {
        se.waveformData.clear();
        se.overviewData.clear();
        se.toolMessage = "WAVEFORM NOT SHOWN: NOT ENOUGH MEMORY";
        set_status(s_, se.toolMessage, false);
    }
}

// ─── A on the op rows, the FX row, the name and the save buttons ─────────────────────────────────

void InputDispatcher::sample_editor_confirm() {
    SampleEditorState& se     = s_.sampleEditor;
    se.toolMessage.clear();
    // OVERWRITE asks once; any other button here takes the question back.
    const bool armedOverwrite = se.overwriteArmed && se.cursorRow == 19 && se.cursorCol == 2;
    se.overwriteArmed = false;
    // Recording is an overlay: even a modified buffer, its selection and pending
    // pitch stay intact when the user returns. Use Take separately protects it.
    if(se.cursorRow==19&&se.cursorCol==(se.sliceMethod==SampleEditorModule::SLICE_OFF?3:4)){
        run_due_sample_preview_restore(/*force=*/true);host_.restore_fx_preview_backup();host_.stop_preview();
        open_studio_capture(s_);return;
    }
    if (se.cursorRow == 9) {
        switch (se.cursorCol) {
            // FIT: on the SLICE page the slice you are on, even when the selection is still the whole sample.
            case 0: se.fit_selection(se.page == SampleEditorModule::PAGE_SLICE && se.sliceMethod != SampleEditorModule::SLICE_OFF); break;
            case 1: se.fit_selection(true); break;
            case 2: se.set_zoom(0); break;
            case 3: se.snapEnabled = !se.snapEnabled; break;
            case 4: se.waveformGain = (se.waveformGain + 1) % 4; break;
        }
        return;
    }
    before_long_operation();
    // ⚠️ First: an auditioned effect has processed the sample itself, and SAVE or COPY would take it.
    // Not on row 11, whose tap must not stop the audition it is tapped against.
    if (se.cursorRow != 11) host_.restore_fx_preview_backup();
    const int          instId = se.instrumentId;
    // Within the buffer: a range past either end edits (or copies) only what is there.
    const int          startF = static_cast<int>(std::clamp<int64_t>(se.selectionStart, 0, se.totalFrames));
    const int          endF   = static_cast<int>(std::clamp<int64_t>(se.selectionEnd, 0, se.totalFrames));

    // The engine keeps at least one frame: a cut of everything is refused before it touches Undo.
    auto refuse_whole_cut = [&] {
        se.toolMessage = "KEEPS AT LEAST ONE FRAME: SELECT LESS";
        set_status(s_, se.toolMessage, false);
    };
    // The new buffer an edit will allocate, checked together with its Undo backup (and a staged
    // CUT/DUPL copy) as one peak against the load budget.
    const int64_t channels = host_.has_stereo_data(instId) ? 2 : 1;
    auto bufferBytes = [&](int64_t frames) { return std::max<int64_t>(frames, 0) * channels * int64_t(sizeof(float)); };
    auto cancel = [&](const char* message) {
        se.toolMessage = message;
        set_status(s_, se.toolMessage, false);
    };
    auto begin_destructive = [&](int64_t extraBytes, bool resizes) {
        return begin_sample_backup(instId, extraBytes, resizes);
    };
    // An edit that could not get its memory after all: the previous backup and its markers come
    // back, nothing else has changed (the engine builds every new buffer before it touches the slot).
    auto failed = [&] {
        settle_sample_backup(instId, /*ok=*/false);
        cancel("EDIT CANCELLED: NOT ENOUGH MEMORY");
    };
    // Off HIGH (or below the source BIT) an edit that goes through makes the reduced buffer the
    // original (the engine drops the RATE basis then); one it refuses keeps it. RATE shows which.
    auto show_rate_step = [&] {
        const int factor = host_.sample_rate_factor(instId);
        se.rateMode = factor >= 4 ? 2 : (factor >= 2 ? 1 : 0);
    };
    // With picks, an edit acts on each picked slice. ⚠️ The list is built only then, and inside a
    // try: an edit with no picks allocates nothing here, and a refused allocation is a message, not a crash.
    const bool picks = !se.picks.empty();
    std::vector<std::pair<int, int>> ranges;
    if (picks) {
        try { ranges = picked_ranges(); }
        catch (const std::bad_alloc&) { cancel("EDIT CANCELLED: NOT ENOUGH MEMORY"); return; }
    }
    auto one_range = [&] {
        if (!picks) return true;
        cancel("NEEDS ONE RANGE: CLEAR PICKS FIRST");
        return false;
    };
    auto in_place = [&](auto&& op) {   // an op that does NOT change the length; op(first, end) per range
        // Checked against the buffer before Undo is replaced: an empty selection edits nothing.
        if (picks ? ranges.empty() : std::clamp(startF, 0, se.totalFrames) >= std::clamp(endF, 0, se.totalFrames)) {
            cancel("SELECT AT LEAST ONE FRAME");
            return;
        }
        if (!begin_destructive(0, /*resizes=*/false)) return;
        try {
            if (picks) for (const auto& r : ranges) op(r.first, r.second);
            else op(startF, endF);
        } catch (const std::bad_alloc&) { failed(); return; }
        settle_sample_backup(instId, /*ok=*/true);
        show_rate_step();
        refresh_sample_view(/*reset_selection=*/false);
        se.isModified = true;
    };
    // An op that DOES change the length: returns false when the engine could not build its buffer.
    auto resizing = [&](int64_t newFrames, auto&& op) {
        if (!begin_destructive(bufferBytes(newFrames), /*resizes=*/true)) return false;
        bool ok = false;
        try { ok = op(); } catch (const std::bad_alloc&) { ok = false; }
        if (!ok) { failed(); return false; }
        settle_sample_backup(instId, /*ok=*/true);
        se.picks.clear();   // the slices moved: the picks no longer name them
        show_rate_step();
        refresh_sample_view(/*reset_selection=*/true);
        se.isModified = true;
        return true;
    };
    // CUT and DUPL: the copy is built first, the backup next, then the edit; the old clipboard is let
    // go only once all of it went through. Any refusal leaves clipboard, Undo, audio, selection and
    // markers exactly as they were.
    auto cut_or_dupl = [&](bool cut) {
        if (!host_.stage_copy(instId, startF, endF)) { cancel("EDIT CANCELLED: NOT ENOUGH MEMORY TO COPY"); return; }
        const int64_t span = endF - startF;
        const bool ok = resizing(cut ? se.totalFrames - span : se.totalFrames + span, [&] {
            if (cut) {
                if (!host_.delete_sample_region(instId, startF, endF)) return false;
                host_.commit_copy();   // the cut audio is the clipboard now
                return true;
            }
            host_.commit_copy();       // DUPL pastes from the clipboard...
            if (host_.paste_region(instId, se.totalFrames)) return true;
            host_.uncommit_copy();     // ...and gives the old one back if it cannot
            return false;
        });
        (void)ok;
        host_.discard_copy();   // the staged copy (refused) or the old clipboard (done)
    };

    switch (se.cursorRow) {
        // ── Row 11: cut a boundary at the playhead, mid-audition ─────────────────────────────────
        // On A's release (defer_a_to_release), at the playhead of the press. Editor state: no backup.
        case 11:
            if (se.cursorCol == SampleEditorModule::AUDITION_COL) {
                se.sliceAudition = !se.sliceAudition;
                break;
            }
            if (se.cursorCol == 2) { clear_slice_cuts(); break; }
            if (se.cursorCol == 3) { sample_editor_to_phrase(); break; }
            tap_slice_marker();
            break;

        case SampleEditorModule::TO_INST_ROW:
            // shortcut: TO INST makes one instrument from one range; one per pick is for later.
            if (se.cursorCol == SampleEditorModule::TO_INST_COL) { if (one_range()) sample_editor_to_instrument(); break; }
            if (se.cursorCol == SampleEditorModule::FIND_HITS_COL) { sample_editor_find_hits(); break; }
            if (se.cursorCol == 2) { se.picks.clear(); select_current_slice(); break; }
            if (se.cursorCol == 3) { se.picks.clear(); se.selectionStart=0;se.selectionEnd=se.totalFrames; break; }
            if (se.totalFrames < 2) break;
            if (se.cursorCol == 0) {
                // ADD @S. Held, the cut waits for A's release (`finish_pending_cut`); this is the press
                // that reaches here without a hold (no mapper deferral, as in the checks).
                if (se.pendingCut < 0) add_cut_at(split_point());
            } else if (se.cursorCol == 1 && se.sliceMethod!=SampleEditorModule::SLICE_OFF) {
                remember_marks();
                se.picks.clear();
                materialise_manual_markers();
                const int index=se.slice_marker_index();
                if(index>=0&&index<static_cast<int>(se.manualMarkers.size())){
                    se.manualMarkers.erase(se.manualMarkers.begin()+index);
                    slice_settings_merge(index + 1);
                    take_cuts_as_own();
                    se.sliceIndex=std::max(0,se.sliceIndex-1);select_current_slice();
                }
            }
            break;

        // ── Row 13: CROP  COPY  CUT  DUPL  PASTE  DEL ────────────────────────────────────────────
        case 13:
            if (picks && se.cursorCol != 5 && !one_range()) break;
            switch (se.cursorCol) {
                case 0:   // CROP — keep the selection, discard the rest
                    if (startF < endF) resizing(endF - startF, [&] { return host_.crop_sample(instId, startF, endF); });
                    break;
                case 1:   // COPY — the ONE op on this row that changes nothing, so it takes no backup
                    host_.copy_region(instId, startF, endF);
                    break;
                case 2:   // CUT = copy, then delete
                    if (startF <= 0 && endF >= se.totalFrames) { refuse_whole_cut(); break; }
                    if (startF < endF) cut_or_dupl(/*cut=*/true);
                    break;
                case 3:   // DUPL = copy the selection and paste it at the END
                    // Never the old clipboard: DUPL appends only what it has just copied.
                    if (startF < endF) cut_or_dupl(/*cut=*/false);
                    break;
                case 4:   // PASTE — inserts at the selection's START
                    if (host_.clipboard_length() > 0)
                        resizing(se.totalFrames + host_.clipboard_length(),
                                 [&] { return host_.paste_region(instId, startF); });
                    break;
                case 5:   // DEL
                    if (picks) try {   // every picked slice goes; the others keep their marks, closed up
                        const auto slices = current_slices();
                        int64_t removed = 0;
                        for (const auto& r : ranges) removed += r.second - r.first;
                        if (removed <= 0) break;
                        if (removed >= se.totalFrames) { refuse_whole_cut(); break; }
                        std::vector<SliceMarker> kept;
                        int64_t at = 0;
                        for (size_t k = 0; k < slices.size(); ++k) {
                            if (se.picked(static_cast<int>(k))) continue;
                            if (at > 0) kept.push_back({static_cast<int>(at), -1});
                            at += slices[k].second - slices[k].first;
                        }
                        const int gone = static_cast<int>(se.picks.size());
                        auto backwards = ranges;   // the last range first, so the earlier ones stay put
                        std::sort(backwards.begin(), backwards.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
                        const bool ok = resizing(se.totalFrames - removed, [&] {
                            for (const auto& r : backwards)
                                if (!host_.delete_sample_region(instId, r.first, r.second)) return false;
                            return true;
                        });
                        if (ok) {
                            std::vector<int> gonePicks = se.picks;   // their settings go with them, the last first
                            std::sort(gonePicks.rbegin(), gonePicks.rend());
                            for (const int k : gonePicks)
                                if (k < static_cast<int>(se.sliceSettings.size())) se.sliceSettings.erase(se.sliceSettings.begin() + k);
                            store_slice_settings();
                            se.manualMarkers = std::move(kept);
                            se.sliceMethod = SampleEditorModule::SLICE_MANUAL;
                            se.manualKeyMethod = se.sliceMethod;
                            se.manualKeyParam = 0;
                            se.sliceIndex = 0;
                            select_current_slice();
                            se.toolMessage = std::to_string(gone) + " PICKED SLICES DELETED";
                        }
                        break;
                    } catch (const std::bad_alloc&) { cancel("EDIT CANCELLED: NOT ENOUGH MEMORY"); break; }
                    if (startF <= 0 && endF >= se.totalFrames) { refuse_whole_cut(); break; }
                    if (startF < endF)
                        resizing(se.totalFrames - (endF - startF),
                                 [&] { return host_.delete_sample_region(instId, startF, endF); });
                    break;
                default: break;
            }
            break;

        // ── Row 14: NORM  FADE+  FADE-  SLNC  REV  UNDO ──────────────────────────────────────────
        case 14:
            switch (se.cursorCol) {
                case 0: {
                    // shortcut: NORM keeps its own one-range undo; per-pick NORM waits for multi-range undo (phase 3).
                    if (picks) { cancel("NORM: ONE RANGE FOR NOW / CLEAR PICKS"); break; }
                    if (startF >= endF) break;
                    const auto gain = sample_level::plan(host_.sample_level_peak(instId, startF, endF), true, -1);
                    apply_sample_level(startF, endF, gain.factor, true, gain.limited);
                    break;
                }
                case 1: in_place([&](int a, int b) { host_.fade_in_sample(instId, a, b); }); break;
                case 2: in_place([&](int a, int b) { host_.fade_out_sample(instId, a, b); }); break;
                case 3: in_place([&](int a, int b) { host_.silence_region(instId, a, b); }); break;
                case 4: in_place([&](int a, int b) { host_.reverse_sample(instId, a, b); }); break;

                case SampleEditorModule::REDO_COL:   // REDO (SELECT+DOWN too)
                    sample_editor_redo();
                    break;
                case 5: {   // UNDO (SELECT+UP too): one step back; it may restore a DIFFERENT length
                    sample_editor_undo();
                    break;
                }
                default: break;
            }
            break;

        case 15:
            if (startF < endF || picks) {
                switch (se.cursorCol) {
                    case 0: in_place([&](int a, int b) { host_.remove_dc_offset_sample(instId, a, b); }); break;
                    case 1: in_place([&](int a, int b) { host_.invert_polarity_sample(instId, a, b); }); break;
                    case 2: in_place([&](int a, int b) { host_.declick_sample(instId, a, b,
                                                      std::max(1, se.sampleRate / 500)); }); break;
                    case SampleEditorModule::XFADE_COL: {
                        // The selection is the loop: its end is blended into its start, then cut off.
                        if (!one_range()) break;
                        const int ms = SampleEditorModule::xfade_ms()[static_cast<size_t>(std::clamp(se.xfadeIndex, 0, 5))];
                        const int frames = static_cast<int>(int64_t(se.sampleRate) * ms / 1000);
                        if (frames < 1 || frames * 2 > endF - startF) { cancel("SELECT A LOOP TWICE AS LONG AS XFADE"); break; }
                        if (resizing(se.totalFrames - frames, [&] {
                                host_.crossfade_loop_head(instId, startF, endF, frames);
                                return host_.delete_sample_region(instId, endF - frames, endF);
                            })) {
                            se.selectionStart = startF;
                            se.selectionEnd = endF - frames;
                            se.toolMessage = "LOOP CROSSFADED: " + std::to_string(ms) + " ms";
                        }
                        break;
                    }
                    case SampleEditorModule::LEVEL_COL:
                        // shortcut: the level box measures and keeps one range; per-pick levels wait for multi-range undo (phase 3).
                        if (picks) { cancel("GAIN dB: ONE RANGE FOR NOW / CLEAR PICKS"); break; }
                        stop_sample_editor_preview();
                        se.levelEdit.instrument = instId;
                        se.levelEdit.first = startF;
                        se.levelEdit.end = endF;
                        se.levelEdit.generation = host_.sample_generation(instId);
                        se.levelEdit.peak = host_.sample_level_peak(instId, startF, endF);
                        break;
                }
            }
            break;

        // ── Row 16: the FX row. Col 2 is APPLY; the other two are dialled with A+DPAD. ───────────
        case 16: {
            if (se.cursorCol != 2) break;

            if (se.fxType <= SampleEditorModule::FX_EQ) {
                if (!se.fx_armed()) break;

                if (!begin_destructive(0, /*resizes=*/false)) break;
                try {
                    if (picks) for (const auto& r : ranges) host_.apply_sample_fx(instId, se.fxType, se.fx_param(), r.first, r.second);
                    else host_.apply_sample_fx(instId, se.fxType, se.fx_param());
                }
                catch (const std::bad_alloc&) { failed(); break; }
                settle_sample_backup(instId, /*ok=*/true);
                // Applied (not auditioned): the processed buffer is the original now.
                host_.adopt_sample_as_original(instId);
                se.rateMode = 0;
                refresh_sample_view(/*reset_selection=*/false);
                se.isModified = true;
                // Spent — left in the cell, START would audition it over its own result.
                if (se.fxType == SampleEditorModule::FX_EQ) se.fxEqSlot = -1;
                else                                        se.fxValue  = 0;
                break;
            }

            if (!one_range()) break;   // SYNC changes the length: the whole sample, never picks
            apply_sample_sync();
            break;
        }

        // ── The EDIT page's PICK SLICES and CLEAR PICKS ─────────────────────────────────────────
        case SampleEditorModule::PICK_ROW:
            if (se.cursorCol == 1) {
                se.picks.clear();
                se.toolMessage = "PICKS CLEARED";
                break;
            }
            if (current_slices().size() < 2) {
                cancel("NO SLICES TO PICK: ADD MARKS ON THE SLICE PAGE");
                break;
            }
            stop_sample_editor_preview();
            se.picking = true;
            se.pickCursor = std::clamp(se.sliceIndex, 0, static_cast<int>(current_slices().size()) - 1);
            se.toolMessage.clear();
            break;

        // ── Row 18: NAME ────────────────────────────────────────────────────────────────────────
        case 18:
            open_qwerty(QwertyContext::SAMPLE_NAME, se.sampleName, "SAMPLE NAME:",
                        fs_.samples_directory());
            break;

        // ── Row 19: LOAD  SAVE  OVERWRITE  CHOP ─────────────────────────────────────────────────
        case 19:
            switch (se.cursorCol) {
                case 0: {   // LOAD — a different sample, into the slot the editor is already open on
                    // ⚠️ Keep previousScreen as the editor's return target.
                    const ScreenType keep = s_.previousScreen;
                    open_file_browser(AppState::BrowserPurpose::LOAD_SAMPLE_EDITOR,
                                      browser_dir(BrowserDir::SAMPLES), {"wav"}, true);
                    s_.previousScreen = keep;
                    break;
                }

                case 1: {   // SAVE — to <name>.wav, or ask for a name if that one is taken
                    const std::string base = se.sampleName.empty() ? "SAMPLE" : se.sampleName;
                    const std::string dir  = fs_.samples_directory();
                    if (!bake_pending_pitch()) break;

                    // Taken: suggest the next free name — SAVE is not OVERWRITE.
                    const std::string stem = free_wav_stem(fs_, dir, base);
                    if (stem == base)
                        save_sample_to(dir + "/" + base + ".wav", /*adopt_name=*/true);
                    else
                        open_qwerty(QwertyContext::SAMPLE_SAVE, stem, "SAVE AS:", dir,
                                    /*max_length=*/24, /*clear_on_first_b=*/true);
                    break;
                }

                case 2: {   // OVERWRITE — back over the file it came from. Nothing to do if it has none.
                    if (se.sampleFilePath.empty()) break;
                    const bool isWav = to_lower(path_extension(se.sampleFilePath)) == "wav";
                    // Final, as in hardware samplers: the first A asks, the second replaces the file.
                    if (!armedOverwrite) {
                        se.overwriteArmed = true;
                        se.toolMessage = isWav ? "REPLACES THE FILE FOR GOOD / A AGAIN TO OVERWRITE"
                                               : "KEEPS THE FILE, WRITES A WAV BESIDE IT / A AGAIN";
                        break;
                    }
                    if (!bake_pending_pitch()) break;
                    if (isWav) {
                        save_sample_to(se.sampleFilePath, /*adopt_name=*/false);
                        break;
                    }
                    // What is written is a WAV, and the loader picks its decoder by extension: an MP3
                    // overwritten in place would never load again. Keep it; the WAV goes beside it.
                    const std::string dir  = fs_.parent_path(se.sampleFilePath);
                    const std::string stem = free_wav_stem(fs_, dir, path_stem(se.sampleFilePath));
                    const std::string wav  = dir + "/" + stem + ".wav";
                    save_sample_to(wav, /*adopt_name=*/false);
                    if (se.sampleFilePath == wav) set_status(s_, "SAVED: " + stem + ".wav", true);
                    break;
                }

                case 3:   // CHOP
                    sample_editor_chop();
                    break;

                default: break;
            }
            break;

        default:
            break;
    }
}

// ─── SYNC: fit the sample to the grid ────────────────────────────────────────────────────────────

songcore::SampleSync InputDispatcher::planned_sample_sync() const {
    const SampleEditorState& se = s_.sampleEditor;
    if (se.fxType != SampleEditorModule::FX_SYNC) return {};

    // RPITCH resamples to the song's tempo (faster is higher); TSTRETCH holds the pitch and fits its
    // box's BPM.
    const bool   stretch = (se.syncType == SampleEditorModule::SYNC_TSTRETCH);
    const int    bpm     = stretch ? se.stretch_bpm(s_.project->tempo) : s_.project->tempo;
    const double rawSecs = (se.sampleRate > 0)
                               ? static_cast<double>(se.totalFrames) / se.sampleRate
                               : 0.0;
    if (rawSecs <= 0.0 || bpm <= 0) return {};

    const double targetSecs = SampleEditorModule::duration_beats(se.durationIndex) * 60.0 / bpm;

    // ⚠️ "Already on the grid" is asked in frames: ±0.1 % is most of a tick on a 4-bar loop.
    const double  ratio      = targetSecs / rawSecs;
    const int64_t wantFrames = std::llround(static_cast<double>(se.totalFrames) * ratio);
    if (ratio <= 0.001 || wantFrames < 1) return {};
    const bool fits = (wantFrames == se.totalFrames);

    songcore::SampleSync sync;
    if (stretch) {
        // The pending PITCH is part of a stretch, so a sample that fits can still have work to do.
        if (fits && se.pitchSemitones == 0) return {};
        sync.kind      = songcore::SampleSync::Kind::STRETCH;
        sync.frames    = static_cast<int>(wantFrames);
        sync.semitones = static_cast<float>(se.pitchSemitones);
        sync.grainMs   = static_cast<float>(se.stretchGrainMs);
    } else {
        if (fits) return {};
        // ⚠️ Fractional: whole semitones can miss a 4-bar loop by ~230 ms.
        const double exact = 12.0 * std::log(rawSecs / targetSecs) / std::log(2.0);
        sync.kind      = songcore::SampleSync::Kind::REPITCH;
        sync.semitones = static_cast<float>(std::clamp(exact, -24.0, 24.0));
    }
    return sync;
}

// The Undo backup and the markers that belong to it are taken, kept and given back together. The
// snapshot is copied first (it may need memory); the backup next; the swap then cannot fail.
bool InputDispatcher::begin_sample_backup(int instId, int64_t extraBytes, bool resizes) {
    SampleEditorState& se = s_.sampleEditor;
    SampleEditorState::UndoMarkers snapshot;
    try {
        snapshot.restoreOnUndo   = resizes;
        snapshot.length          = se.totalFrames;
        snapshot.fileMarkers     = se.fileMarkers;
        snapshot.manualMarkers   = se.manualMarkers;
        snapshot.manualKeyMethod = se.manualKeyMethod;
        snapshot.manualKeyParam  = se.manualKeyParam;
    } catch (const std::bad_alloc&) {
        se.toolMessage = "EDIT CANCELLED: NOT ENOUGH MEMORY";
        set_status(s_, se.toolMessage, false);
        return false;
    }
    // The snapshot is held beside the backup: its real size counts against the budget too.
    const int64_t markerBytes =
        int64_t(snapshot.fileMarkers.capacity()) * int64_t(sizeof(snapshot.fileMarkers[0])) +
        int64_t(snapshot.manualMarkers.capacity()) * int64_t(sizeof(snapshot.manualMarkers[0]));
    if (!host_.backup_sample(instId, extraBytes + markerBytes)) {
        se.toolMessage = "EDIT CANCELLED: UNDO MEMORY UNAVAILABLE";
        set_status(s_, se.toolMessage, false);
        return false;
    }
    se.pendingStep.audio = true;
    se.pendingStep.marks = std::move(snapshot);
    se.pendingStep.method = se.sliceMethod;
    se.pendingStep.slice = se.sliceIndex;
    return true;
}

void InputDispatcher::settle_sample_backup(int instId, bool ok) {
    SampleEditorState& se = s_.sampleEditor;
    if (ok) {
        host_.commit_backup(instId);
        push_audio_step(std::move(se.pendingStep));
    } else {
        host_.revert_backup(instId);
    }
    se.pendingStep = {};
}

void InputDispatcher::apply_sample_sync() {
    SampleEditorState&         se   = s_.sampleEditor;
    const songcore::SampleSync sync = planned_sample_sync();
    if (sync.kind == songcore::SampleSync::Kind::NONE) return;

    const int instId = se.instrumentId;
    const int oldLen = se.totalFrames;

    host_.restore_fx_preview_backup();   // act on the clean audio
    // Every buffer SYNC holds at its peak (pitched, stretched, SOLA's work, the published copy) is
    // checked with the backup, at the length SOLA will really make.
    const int channels = host_.has_stereo_data(instId) ? 2 : 1;
    // + a little for the editor's own bookkeeping on the way (the marker snapshot, strings).
    constexpr int64_t kBookkeepingBytes = 4096;
    const int64_t extra = songcore::sync_peak_bytes(oldLen, channels, sync,
                                                    static_cast<float>(host_.sample_rate_of(instId))) +
                          kBookkeepingBytes;
    if (!begin_sample_backup(instId, extra, /*resizes=*/true)) return;
    bool ok = false;
    try { ok = host_.sync_sample(instId, sync); } catch (const std::bad_alloc&) { ok = false; }
    if (!ok) {
        settle_sample_backup(instId, /*ok=*/false);
        se.toolMessage = "EDIT CANCELLED: NOT ENOUGH MEMORY";
        set_status(s_, se.toolMessage, false);
        return;
    }
    settle_sample_backup(instId, /*ok=*/true);
    // Spent either way: TSTRETCH has baked the pending shift in, RPITCH has replaced it.
    se.pitchSemitones = 0;

    rescale_positions(se, oldLen, host_.sample_length(instId));
    // ⚠️ RATE resets (the result is the new original; it would decimate twice). BIT stays: SAVE writes it.
    se.rateMode = 0;
    se.isModified = true;   // the audio is the new one from here on, whatever the view manages
    // SYNC rescales the whole sample end to end: the markers just rescaled stay (a cut clears them).
    // Moved aside and back (no copy, nothing to allocate), so they cannot be lost on the way.
    auto fileMarkers = std::move(se.fileMarkers);
    auto manualMarkers = std::move(se.manualMarkers);
    const int keyMethod = se.manualKeyMethod, keyParam = se.manualKeyParam;
    refresh_sample_view(/*reset_selection=*/true);
    se.fileMarkers = std::move(fileMarkers);
    se.manualMarkers = std::move(manualMarkers);
    se.manualKeyMethod = keyMethod;
    se.manualKeyParam = keyParam;
}

// ─── The pending pitch shift ─────────────────────────────────────────────────────────────────────

bool InputDispatcher::bake_pending_pitch() {
    SampleEditorState& se = s_.sampleEditor;
    if (se.pitchSemitones == 0) return true;

    const int oldLen = se.totalFrames;
    // The shifted buffer is built beside the old one: it must fit before anything changes, or the
    // save is refused with the audio, markers, RATE and the file on the card as they were.
    const int channels = host_.has_stereo_data(se.instrumentId) ? 2 : 1;
    songcore::SampleSync pitch;
    pitch.kind = songcore::SampleSync::Kind::REPITCH;
    pitch.semitones = static_cast<float>(se.pitchSemitones);
    bool ok = songcore::SongcoreHost::edit_fits(songcore::sync_peak_bytes(oldLen, channels, pitch, 0.f));
    if (ok) {
        try { ok = host_.pitch_shift_sample(se.instrumentId, pitch.semitones); }
        catch (const std::bad_alloc&) { ok = false; }
    }
    if (!ok) {
        se.toolMessage = "SAVE CANCELLED: NOT ENOUGH MEMORY FOR PITCH";
        set_status(s_, se.toolMessage, false);
        return false;
    }
    const int newLen = host_.sample_length(se.instrumentId);
    // Everything frame-measured moves with the audio; the selection is scaled, not reset.
    rescale_positions(se, oldLen, newLen);
    se.totalFrames    = newLen;
    se.pitchSemitones = 0;   // spent
    se.rateMode       = 0;   // the shifted buffer IS the new original — see sample_edit.h
    // ⚠️ BIT is NOT reset. This runs on the way INTO a save, and BIT is the depth that save writes.
    se.isModified     = true;   // the audio is the pitched one now, saved or not
    // The picture only: without memory for it the save still goes on with the processed audio.
    try {
        se.waveformData = host_.sample_waveform(se.instrumentId, waveform_bins(), 0, 0,
                                                waveform_channel(se.sourceMode));
    } catch (const std::bad_alloc&) {
        se.waveformData.clear();
    }

    // The instrument's playback params were derived from the old buffer's length.
    host_.push_instrument(se.instrumentId);
    mark_modified();
    return true;
}

// ─── The slices ──────────────────────────────────────────────────────────────────────────────────

std::vector<int> InputDispatcher::compute_slice_cue_points() const {
    const SampleEditorState& se = s_.sampleEditor;

    // DIVIDE only while it is still arithmetic — once a boundary is dragged, it is a list like any other.
    if (se.sliceMethod == SampleEditorModule::SLICE_DIVIDE && se.marker_count() == 0)
        return divide_points(se.totalFrames, se.sliceDivisions);

    // Whichever list the method answers with (MANUAL is seeded from the file's). ⚠️ Under OFF the file's
    // own: a save with slicing OFF can neither add nor drop a slice. Frames 0 and the end are dropped.
    std::vector<int> cues;
    for (int i = 0; i < se.marker_count(); ++i) {
        const int m = static_cast<int>(se.marker_position(i));
        if (m > 0 && m < se.totalFrames) cues.push_back(m);
    }
    return cues;
}

std::vector<std::pair<int64_t, int64_t>> InputDispatcher::current_slices() const {
    const SampleEditorState& se = s_.sampleEditor;

    // N markers → N+1 slices. OFF, TRANSIENT before detection, and MANUAL with no boundaries are one
    // slice — the whole sample.
    const int markers = se.marker_count();
    const int count   = (se.sliceMethod == SampleEditorModule::SLICE_OFF)
                            ? 0
                            : (markers > 0)
                                  ? markers + 1
                                  : (se.sliceMethod == SampleEditorModule::SLICE_DIVIDE)
                                        ? std::max(se.sliceDivisions, 1)
                                        : 1;

    std::vector<std::pair<int64_t, int64_t>> out;
    out.reserve(static_cast<size_t>(std::max(count, 0)));
    for (int i = 0; i < count; ++i) {
        int64_t start = 0, end = 0;
        se.slice_bounds(i, start, end);
        out.emplace_back(start, end);
    }
    return out;
}

// ─── SAVE ────────────────────────────────────────────────────────────────────────────────────────

void InputDispatcher::save_sample_to(const std::string& path, bool adopt_name) {
    before_long_operation();
    SampleEditorState& se = s_.sampleEditor;
    auto failed = [&](const char* message) {   // nothing published: the edits stay, unsaved, for a retry
        se.toolMessage = message;
        set_status(s_, se.toolMessage, false);
    };

    // Everything the project and the editor take over after the file is written is prepared first,
    // so once the WAV is published only moves remain — WAV, project cues and the saved state then
    // always agree. (`path` may be se.sampleFilePath itself: copied before anything moves.)
    std::vector<int> cues;
    std::vector<int64_t> projectCues;
    std::string projectPath, editorPath, name;
    try {
        cues = compute_slice_cue_points();
        projectCues.assign(cues.begin(), cues.end());
        projectPath = path;
        editorPath = path;
        if (adopt_name) name = path_stem(path);
    } catch (const std::bad_alloc&) {
        failed("SAVE FAILED: NOT ENOUGH MEMORY");
        return;
    }

    bool written = false;
    try {
        written = host_.save_sample_wav(se.instrumentId, path, cues, se.sourceMode, se.hasStereoData,
                                        se.bitDepth);
    } catch (const std::bad_alloc&) {
        failed("SAVE FAILED: NOT ENOUGH MEMORY");   // the file on the card is still the old one
        return;
    }
    if (!written) {
        // Both the publish and the restore failed: the original is safe beside it, and comes back
        // by itself on the next load of this path.
        if (songcore::detail::last_publish_kept_backup()) failed("SAVE FAILED: ORIGINAL KEPT AS .PTBAK");
        else if (songcore::detail::last_publish_backup_in_way()) failed("SAVE FAILED: EARLIER .PTBAK IN THE WAY");
        else failed("SAVE FAILED");
        return;
    }

    // Published. First what must agree with the file — moves only, nothing to allocate.
    Instrument& ins = host_.edit_project().instruments[static_cast<size_t>(se.instrumentId)];
    ins.sampleFilePath = std::move(projectPath);
    // The markers go into the PROJECT too — the .ptp is what a reload reads first.
    ins.sliceMarkers = std::move(projectCues);
    se.sampleFilePath = std::move(editorPath);
    if (adopt_name) se.sampleName = std::move(name);
    se.isModified = false;
    if (se.toolMessage == FIRST_BEAT_SAMPLE_HINT) se.toolMessage.clear();   // the First beat hint is answered
    if (songcore::detail::last_publish_rescued_backup())
        set_status(s_, "SAVED; OLD BACKUP KEPT AS _PTBAK.WAV", true);

    // Then the session's own housekeeping. Without memory for a part of it the file and the project
    // are still saved; the status says so instead of the editor breaking off.
    try {
        host_.adopt_saved_sample(se.instrumentId, se.bitDepth);
        // The editor closes on a save: its Undo session ends with it (a mono save reloads, which
        // frees it too; a stereo save keeps the buffer and must not keep the pre-save backup).
        host_.free_sample_undo(se.instrumentId);
        se.history.clear();
        se.future.clear();
        // ⚠️ A mono save reloads the file: the buffer may still be stereo, and the slot must match.
        const bool wrote_mono = !(se.hasStereoData && se.sourceMode == 2);
        bool reloaded = true;
        if (wrote_mono) {
            try { reloaded = host_.load_sample(se.instrumentId, se.sampleFilePath); }
            catch (const std::bad_alloc&) { reloaded = false; }
        }
        if (!reloaded) {
            // The file is mono; the slot must not go on playing the two channels it no longer has.
            // Reduced in place to the channel that was written (no memory needed), and said so.
            host_.collapse_to_channel(se.instrumentId, se.sourceMode);
            set_status(s_, "SAVED; RELOAD NOT DONE: NOT ENOUGH MEMORY", false);
        }
        se.hasStereoData = host_.has_stereo_data(se.instrumentId);
        se.foldedStereo  = host_.is_folded_stereo(se.instrumentId);
        mark_modified();
    } catch (const std::bad_alloc&) {
        set_status(s_, "SAVED; RELOAD NOT DONE: NOT ENOUGH MEMORY", false);
        mark_modified();
    }

    // A save LEAVES the editor, as it does on Android — with the same cleanup as B: an audition
    // ringing or still queued ends, its restore is paid, the scratch slots go.
    host_.stop_preview();
    se.playbackPosition = -1.0f;
    run_due_sample_preview_restore(/*force=*/true);
    host_.clear_previews();
    s_.currentScreen = s_.previousScreen;
    resume_sample_granular_from_editor();
}

// ─── CHOP ────────────────────────────────────────────────────────────────────────────────────────

void InputDispatcher::sample_editor_chop() {
    auto& se = s_.sampleEditor;
    if (se.sliceMethod == SampleEditorModule::SLICE_OFF) return;
    if (se.sliceMethod == SampleEditorModule::SLICE_TRANSIENT && !se.transientScanReady && !se.manual_markers_live()) {
        se.toolMessage = "WAIT FOR TRANSIENT SCAN";
        return;
    }
    auto slices = current_slices();
    const int length = host_.sample_length(se.instrumentId);
    slices.erase(std::remove_if(slices.begin(), slices.end(), [length](const auto& range) {
        return range.first < 0 || range.first >= range.second || range.second > length;
    }), slices.end());
    if (slices.empty()) {
        se.toolMessage = "NO AUDIO SLICES TO EXPORT";
        return;
    }
    stop_sample_editor_preview();
    auto& review = se.chopReview;
    review.slices = std::move(slices);
    review.instrument = se.instrumentId;
    review.sourceMode = se.sourceMode;
    review.bitDepth = se.bitDepth;
    review.generation = host_.sample_generation(se.instrumentId);
    review.selected = std::clamp(se.sliceIndex, 0, static_cast<int>(review.slices.size()) - 1);
    review.single = false;
}

void InputDispatcher::export_sample_chops() {
    auto& se = s_.sampleEditor;
    const auto& review = se.chopReview;
    const int first = review.single ? review.selected : 0;
    const int end = review.single ? review.selected + 1 : static_cast<int>(review.slices.size());
    const auto tell = [&](std::string message, bool success = false) {
        se.toolMessage = message;
        set_status(s_, std::move(message), success);
    };
    int64_t largest = 0;
    for (int i = first; i < end; ++i)
        largest = std::max(largest, review.slices[i].second - review.slices[i].first);
    if (!can_export_sample_range(se, largest)) {
        tell("TOO LITTLE RAM / SPLIT THIS SLICE");
        return;
    }

    before_long_operation();
    const LoadScope loading(*this, now_ms_, "Writing reviewed slices to WAV");
    if (!pt::load_tick(0.f)) {
        tell("CHOP EXPORT CANCELLED");
        return;
    }
    const std::string library = fs_.make_app_folder("Samples/Chops");
    if (library.empty()) {
        tell("CANNOT OPEN THE CHOPS FOLDER");
        return;
    }
    const std::string base = safe_file_name(se.sampleName.empty() ? "SAMPLE" : se.sampleName).substr(0, 28);
    const auto stamp = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    std::string pending, finalName;
    for (int attempt = 0; attempt < 100; ++attempt) {
        finalName = base + "_" + std::to_string(stamp) + "_" + std::to_string(attempt);
        const auto final = library + "/" + finalName;
        if (fs_.is_directory(final) || fs_.file_exists(final)) continue;
        pending = fs_.create_folder(library, "Pending_" + finalName);
        if (!pending.empty()) break;
    }
    if (pending.empty()) {
        tell("CANNOT CREATE A NEW CHOP FOLDER");
        return;
    }

    // Expose a completed folder only after every WAV succeeded. The existing
    // filesystem API supports this same no-overwrite rename on native and SAF.
    bool complete = true;
    for (int i = first; i < end; ++i) {
        const auto [startFrame, endFrame] = review.slices[i];
        char suffix[12];
        std::snprintf(suffix, sizeof(suffix), "_%03d.wav", i + 1);
        const std::string path = pending + "/" + base + suffix;
        if (!pt::load_tick(float(i - first) / (end - first)) ||
            review.generation != host_.sample_generation(review.instrument) || fs_.file_exists(path) ||
            !host_.save_sample_selection_wav(review.instrument, path, static_cast<int>(startFrame),
                                             static_cast<int>(endFrame), {}, review.sourceMode, review.bitDepth)) {
            complete = false;
            break;
        }
    }
    if (complete && pt::load_tick(1.f) && fs_.rename_file(pending, finalName)) {
        tell("EXPORTED " + std::to_string(end - first) + " WAV / SAMPLES/CHOPS", true);
        return;
    }
    const bool removed = fs_.delete_path(pending);
    if (!removed) tell("INCOMPLETE EXPORT / CHECK PENDING FOLDER");
    else if (pt::load_cancelled()) tell("CHOP EXPORT CANCELLED");
    else tell("CHOP EXPORT FAILED / ORIGINAL KEPT");
}

void InputDispatcher::sample_editor_to_instrument() {
    SampleEditorState& se = s_.sampleEditor;
    const auto tell = [&](std::string message, bool success = false) {
        se.toolMessage = message;
        set_status(s_, std::move(message), success);
    };
    const int source = se.instrumentId;
    if (se.selectionStart < 0 || se.selectionEnd <= se.selectionStart ||
        se.selectionEnd > host_.sample_length(source)) {
        tell("SELECT AN AUDIO RANGE FIRST");
        return;
    }
    const int target = unused_instrument(host_, source);
    if (target < 0) {
        tell("NO FREE INSTRUMENT SLOT");
        return;
    }
    const int first = static_cast<int>(se.selectionStart);
    const int end = static_cast<int>(se.selectionEnd);
    if (!can_export_sample_range(se, int64_t(end) - first)) {
        tell("TOO LITTLE RAM / SELECT A SHORTER RANGE");
        return;
    }

    run_due_sample_preview_restore(/*force=*/true);
    host_.stop_preview();
    se.playbackPosition = -1.0f;
    const LoadScope loading(*this, now_ms_, "Saving selection to a new instrument");
    const std::string library = fs_.make_app_folder("Samples/Chops");
    if (library.empty()) {
        tell("CANNOT OPEN THE CHOPS FOLDER");
        return;
    }
    const bool virtualLibrary = pt_path_is_uri(library.c_str());
    const auto nativeDirectory = virtualLibrary ? std::filesystem::path(fs_.settings_path()).parent_path()
                                                : std::filesystem::path(library);
    const std::string base = safe_file_name(se.sampleName.empty() ? "SAMPLE" : se.sampleName).substr(0, 28);
    const auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    SelectionStage stage;
    std::string destination;
    std::error_code error;
    for (int attempt = 0; attempt < 100; ++attempt) {
        const std::string name = base + "_SEL_" + std::to_string(stamp) + "_" + std::to_string(attempt);
        destination = library + "/" + name + ".wav";
        if (fs_.file_exists(destination)) continue;
        const auto directory = nativeDirectory / (".trackwerk-" + name);
        if (std::filesystem::create_directory(directory, error)) {
            stage.directory = directory;
            break;
        }
        if (error) break;
    }
    if (stage.directory.empty()) {
        tell("CANNOT PREPARE THE NEW WAV FILE");
        return;
    }
    std::vector<int> cues = compute_slice_cue_points();
    cues.erase(std::remove_if(cues.begin(), cues.end(), [&](int frame) { return frame <= first || frame >= end; }),
               cues.end());
    for (int& frame : cues) frame -= first;

    const auto staged = stage.wav().string();
    if (!host_.save_sample_selection_wav(source, staged, first, end, cues, se.sourceMode, se.bitDepth)) {
        tell("SELECTION SAVE FAILED / ORIGINAL KEPT");
        return;
    }
    const bool published = virtualLibrary ? fs_.copy_file(staged, destination)
        : live_resample_files::publish_no_replace(staged, destination, error);
    if (!published) {
        tell("SELECTION COPY FAILED / ORIGINAL KEPT");
        return;
    }
    if (!host_.load_sample(target, destination)) {
        tell(pt::load_cancelled() ? "LOAD CANCELLED / WAV SAVED IN CHOPS" : "LOAD FAILED / WAV SAVED IN CHOPS");
        return;
    }
    auto& instrument = host_.edit_project().instruments[target];
    instrument.name = adopted_name(base.substr(0, 16) + " SEL");
    mark_modified();
    tell("NEW INSTRUMENT " + songcore::hex2(target) + " / SELECTION SAVED", true);
}

void InputDispatcher::sample_editor_find_hits() {
    auto& se = s_.sampleEditor;
    const int source = se.instrumentId;
    if (se.selectionStart < 0 || se.selectionEnd <= se.selectionStart ||
        se.selectionEnd > host_.sample_length(source)) {
        se.toolMessage = "SELECT AN AUDIO RANGE FIRST";
        return;
    }
    run_due_sample_preview_restore(/*force=*/true);
    host_.stop_preview();
    se.playbackPosition = -1.f;
    const LoadScope loading(*this, now_ms_, "Finding attacks in the selected audio");
    SampleEditorState::HitReview review;
    review.instrument = source;
    review.first = static_cast<int>(se.selectionStart);
    review.end = static_cast<int>(se.selectionEnd);
    review.sourceMode = se.sourceMode;
    review.sensitivity = se.sliceSensitivity;
    review.type = se.sliceType;
    review.count = se.sliceCount;
    review.snap = se.snapEnabled;
    review.generation = host_.sample_generation(source);
    review.originalCuts = compute_slice_cue_points();
    const AudioEngine::TransientScan scan{review.first, review.end, review.sourceMode, review.snap, true,
                                          review.type, review.count};
    review.hits = host_.detect_transients(source, review.sensitivity, scan);
    if (pt::load_cancelled()) {
        se.toolMessage = "HIT SCAN CANCELLED";
        return;
    }
    if (review.hits.empty()) {
        se.toolMessage = "NO HITS IN THE SELECTED RANGE";
        return;
    }
    review.auditionSlice = 1; // Start on the first suggested hit, after any leading silence.
    review.open = true;
    se.hitReview = std::move(review);
}

void InputDispatcher::stop_sample_editor_preview() {
    host_.stop_preview();
    run_due_sample_preview_restore(/*force=*/true);
    auto& se = s_.sampleEditor;
    if (se.chopReview.previewEnd > 0 || se.levelEdit.previewEnd > 0) {
        host_.clear_previews();
        se.chopReview.previewEnd = 0;
        se.levelEdit.previewEnd = 0;
    }
    se.playbackPosition = -1.f;
}

GestureResult InputDispatcher::sample_slice_review_layer(Gesture gesture) {
    // Help borrows the view without closing the edit or its audition.
    if (gesture == Gesture::SELECT) return GestureResult::PASS;
    if (gesture == Gesture::STOP_PREVIEW) {
        stop_sample_editor_preview();
        return GestureResult::TAKEN;
    }
    if (s_.sampleEditor.levelEdit.open()) return sample_level_layer(gesture);
    return s_.sampleEditor.chopReview.open() ? sample_chop_review_layer(gesture) : sample_hit_review_layer(gesture);
}

bool InputDispatcher::apply_sample_level(int first, int end, float factor, bool normalize, bool limited) {
    auto& se = s_.sampleEditor;
    if (std::abs(factor - 1.f) < 0.00001f) {
        se.toolMessage = limited ? "ALREADY NEAR FULL SCALE" : "LEVEL ALREADY MATCHES";
        return true;
    }
    before_long_operation();
    SampleEditorState::HistoryStep step;
    try { step = marks_now(/*audio=*/true); }
    catch (const std::bad_alloc&) { se.toolMessage = "EDIT CANCELLED: NOT ENOUGH MEMORY"; set_status(s_, se.toolMessage, false); return false; }
    if (!host_.edit_sample_level(se.instrumentId, first, end, factor)) {
        se.toolMessage = "EDIT CANCELLED: UNDO MEMORY UNAVAILABLE";
        set_status(s_, se.toolMessage, false);
        return false;
    }
    push_audio_step(std::move(step));
    refresh_sample_view(/*reset_selection=*/false);
    se.isModified = true;
    char text[64];
    std::snprintf(text, sizeof(text), "%s  %+.1f dB%s", normalize ? "NORMALIZED" : "GAIN APPLIED",
                  sample_level::db(factor), limited ? "  /  -1 dBFS PEAK" : "");
    se.toolMessage = text;
    set_status(s_, se.toolMessage, true);
    return true;
}

GestureResult InputDispatcher::sample_level_layer(Gesture gesture) {
    auto& se = s_.sampleEditor;
    auto& level = se.levelEdit;
    if (level.instrument != se.instrumentId || level.generation != host_.sample_generation(se.instrumentId) ||
        level.first != se.selectionStart || level.end != se.selectionEnd) {
        stop_sample_editor_preview();
        level = {};
        se.toolMessage = "SELECTION CHANGED / OPEN GAIN AGAIN";
        return GestureResult::TAKEN;
    }
    const int targetCount = static_cast<int>(sample_level::normalize_targets.size());
    const int value = level.normalize ? sample_level::normalize_targets[level.target] : level.gainDb;
    const auto gain = sample_level::plan(level.peak, level.normalize, value);
    switch (gesture) {
        case Gesture::DPAD_UP:
        case Gesture::DPAD_DOWN:
            stop_sample_editor_preview();
            level.normalize = gesture == Gesture::DPAD_DOWN;
            se.toolMessage.clear();
            break;
        case Gesture::DPAD_LEFT:
        case Gesture::DPAD_RIGHT: {
            const int step = gesture == Gesture::DPAD_RIGHT ? 1 : -1;
            stop_sample_editor_preview();
            if (level.normalize) level.target = std::clamp(level.target + step, 0, targetCount - 1);
            else level.gainDb = std::clamp(level.gainDb + step, sample_level::min_gain_db, sample_level::max_gain_db);
            se.toolMessage.clear();
            break;
        }
        case Gesture::START: {
            const bool wasPlaying = se.playbackPosition >= 0.f;
            stop_sample_editor_preview();
            if (wasPlaying) break;
            const int end = static_cast<int>(preview_end(se, level.first, level.end, se.sourceMode));
            if (end <= level.first ||
                !host_.preview_sample_chop(level.instrument, se.sourceMode, level.first, end, gain.factor)) {
                se.toolMessage = "NOT ENOUGH RAM FOR PREVIEW";
                break;
            }
            level.previewEnd = end;
            se.toolMessage = end < level.end ? "PREVIEW PARTIAL / APPLY FULL SELECTION" : "";
            break;
        }
        case Gesture::A:
            stop_sample_editor_preview();
            if (apply_sample_level(level.first, level.end, gain.factor, level.normalize, gain.limited))
                level = {};
            break;
        case Gesture::B:
            stop_sample_editor_preview();
            level = {};
            se.toolMessage.clear();
            break;
        default: break;
    }
    return GestureResult::TAKEN;
}

GestureResult InputDispatcher::sample_chop_review_layer(Gesture gesture) {
    auto& se = s_.sampleEditor;
    auto& review = se.chopReview;
    if (review.instrument != se.instrumentId || review.sourceMode != se.sourceMode || review.bitDepth != se.bitDepth ||
        review.generation != host_.sample_generation(se.instrumentId)) {
        stop_sample_editor_preview();
        review = {};
        se.toolMessage = "SOURCE CHANGED / OPEN CHOP AGAIN";
        return GestureResult::TAKEN;
    }
    switch (gesture) {
        case Gesture::DPAD_LEFT:
        case Gesture::DPAD_RIGHT:
            review.selected = std::clamp(review.selected + (gesture == Gesture::DPAD_RIGHT ? 1 : -1),
                                         0, static_cast<int>(review.slices.size()) - 1);
            se.toolMessage.clear();
            break;
        case Gesture::DPAD_UP:
        case Gesture::DPAD_DOWN:
            review.single = gesture == Gesture::DPAD_DOWN;
            se.toolMessage.clear();
            break;
        case Gesture::START: {
            if (se.playbackPosition >= 0.f) {
                stop_sample_editor_preview();
                break;
            }
            stop_sample_editor_preview();
            const auto [first, end] = review.slices[review.selected];
            const int64_t previewEnd = preview_end(se, first, end, review.sourceMode);
            if (previewEnd <= first || !host_.preview_sample_chop(review.instrument, review.sourceMode,
                                                               static_cast<int>(first), static_cast<int>(previewEnd))) {
                se.toolMessage = "NOT ENOUGH RAM FOR PREVIEW";
                break;
            }
            review.previewEnd = previewEnd;
            se.toolMessage = previewEnd < end ? "PREVIEW PARTIAL / EXPORT FULL SLICE" : "";
            break;
        }
        case Gesture::A:
            stop_sample_editor_preview();
            export_sample_chops();
            break;
        case Gesture::B:
            stop_sample_editor_preview();
            review = {};
            break;
        default: break;
    }
    return GestureResult::TAKEN;
}

GestureResult InputDispatcher::sample_hit_review_layer(Gesture gesture) {
    auto& se = s_.sampleEditor;
    auto& review = se.hitReview;
    if (review.instrument != se.instrumentId || review.first != se.selectionStart ||
        review.end != se.selectionEnd || review.sourceMode != se.sourceMode ||
        review.sensitivity != se.sliceSensitivity || review.type != se.sliceType ||
        review.count != se.sliceCount || review.snap != se.snapEnabled ||
        review.generation != host_.sample_generation(se.instrumentId)) {
        stop_sample_editor_preview();
        se.hitReview = {};
        se.toolMessage = "SOURCE CHANGED / FIND HITS AGAIN";
        return GestureResult::TAKEN;
    }
    switch (gesture) {
        case Gesture::DPAD_LEFT:
        case Gesture::DPAD_RIGHT:
            review.auditionSlice = std::clamp(review.auditionSlice + (gesture == Gesture::DPAD_RIGHT ? 1 : -1),
                                              0, static_cast<int>(review.hits.size()));
            break;
        case Gesture::START:
            sample_editor_audition(review.audition_start(), review.audition_end());
            break;
        case Gesture::B:
            stop_sample_editor_preview();
            se.hitReview = {};
            se.toolMessage = "HIT SUGGESTIONS CANCELLED";
            break;
        case Gesture::A: {
            auto next = review.originalCuts;
            const auto inside = [&](int frame) { return frame > review.first && frame < review.end; };
            next.erase(std::remove_if(next.begin(), next.end(), inside), next.end());
            next.insert(next.end(), review.hits.begin(), review.hits.end());
            std::sort(next.begin(), next.end());
            if (next.size() > songcore::PROGRAM_SLICE_MARKERS) {
                se.toolMessage = "SLICE LIMIT: 256 BOUNDARIES";
                break;
            }
            const auto count = review.hits.size();
            const bool changed = next != review.originalCuts;
            stop_sample_editor_preview();
            se.hitReview = {};
            if (changed) {
                remember_marks();
                se.picks.clear();
                se.manualMarkers.clear();
                for (const int frame : next) se.manualMarkers.push_back({frame, -1});
                se.sliceMethod = SampleEditorModule::SLICE_MANUAL;
                se.manualKeyMethod = se.sliceMethod;
                se.manualKeyParam = 0;
                se.sliceIndex = static_cast<int>(std::upper_bound(next.begin(), next.end(), se.selectionStart) - next.begin());
                se.isModified = true;
            }
            se.toolMessage = std::to_string(count) + " HITS / " + (changed ? "SLICES UPDATED" : "CUTS ALREADY MATCH");
            break;
        }
        default: break;
    }
    return GestureResult::TAKEN;
}

// ─── The audition's deferred restore ─────────────────────────────────────────────────────────────

void InputDispatcher::run_due_sample_preview_restore(bool force) {
    if (!samplePending_.previewRestore) return;
    if (!force && now_ms_ < samplePending_.previewRestoreAtMs) return;

    samplePending_.previewRestore = false;
    host_.finish_sample_preview(samplePending_.previewRestoreInst);
}

// ─── The cursor and the edit ─────────────────────────────────────────────────────────────────────

CursorContext InputDispatcher::sample_editor_context() const {
    return sample_.cursor_context(s_.sampleEditor);
}

bool InputDispatcher::sample_editor_edit(const InputAction& action) {
    const SampleEditorInputResult r = sample_.handle_input(s_.sampleEditor, action);
    if (r.rateModeChanged || r.bitDepthChanged) apply_sample_rate_and_bits();
    if (r.sliceSettingChanged) {
        store_slice_settings();
        if (s_.sampleEditor.sliceAudition) audition_slice(s_.sampleEditor.sliceIndex);
    }

    // ⚠️ false: the editor's session is not the document (a held A+UP on ZOOM would arm an autosave).
    // RATE and BIT push for themselves.
    return false;
}

}  // namespace pt::ui
