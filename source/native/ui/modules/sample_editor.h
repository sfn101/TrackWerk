#pragma once

// The sample editor: trim, slice, normalise, pitch to the grid, chop into one-shots. Full-screen
// (640×480): a waveform needs the width. All DSP is in the engine (`native/sample-editor.cpp`); this
// draws and walks the cursor.
//
// The row map is sparse: rows 3–7 are the waveform; row 17 is a spacer.
// Rows 9, 12 and 15 expose view, marker and cleanup tools. Row 11 is skipped with slicing OFF.
// ⚠️ On rows 3..8 the D-pad drags a selection edge (the dispatcher does it), so `cursor_context()`
// answers `none()` there.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "songcore/model.h"
#include "ui/canvas.h"
#include "ui/cursor.h"
#include "ui/theme.h"

namespace pt::ui {

// A slice boundary the user has moved or made.
// ⚠️ `originFrame` is its identity (the list is sorted by `frame`, so an index moves): A+B puts it
// back there; −1 = made by hand, so A+B removes it.
struct SliceMarker {
    int frame       = 0;
    int originFrame = -1;
};

// The TSTRETCH box's cells in cursor order. PREVIEW and APPLY share the last line.
enum class StretchCell { DURATION, BPM, PITCH, GRAIN, PREVIEW, APPLY };

// The editor's session state. The audio is in the engine (only the waveform's min/max pairs are
// here); name, path and slice markers reach the document only when saved.
struct SampleEditorState {
    int sampleId     = 0;
    int instrumentId = 0;

    // The cell under the cursor, by its row/column ID (the IDs every action reads). Pages arrange
    // these IDs on screen (SampleEditorModule::page_rows); the IDs never change with the layout.
    int cursorRow = 1;
    int cursorCol = 0;
    // SLICE / EDIT / FX / FILE (specs/sample-editor-pages.md), and each page's last cursor (row −1 = none).
    int page = 0;
    struct PageCursor { int row = -1, col = 0; };
    PageCursor pageCursor[4];

    // ── The sample, as the engine reports it ─────────────────────────────────────────────────────
    std::string sampleName;
    std::string sampleFilePath;      // empty = none (the `sampleFilePath == null` convention)
    int         sampleRate  = 44100; // the FILE's rate, not the device's
    int         totalFrames = 0;

    // 620 (min, max) pairs, one per pixel column. Refilled by the feed on zoom/scroll.
    std::vector<float> waveformData;
    std::vector<float> overviewData;  // full-sample min/max, retained while the detail view moves
    int                audioVersion = 0;   // bumped when the audio is rewritten: the feed re-bins both
    std::string toolMessage;

    // ── Row 1: the view ──────────────────────────────────────────────────────────────────────────
    int  zoomLevel     = 0;      // powers of two; max_zoom() reaches individual sample frames
    int  waveformGain = 0;      // visual gain only: 0..3 = 1x, 2x, 4x, 8x
    int64_t viewCenter = -1;    // FIT commands pin the view; nudging returns to the edited edge
    // 0 = LEFT, 1 = RIGHT, 2 = STEREO, 3 = MONO. Opens on STEREO when there is a right channel —
    // only that mode saves both.
    int  sourceMode    = 0;
    int  rateMode      = 0;      // 0 = HIGH, 1 = NORM, 2 = LOFI  (a DESTRUCTIVE decimation)
    bool hasStereoData = false;  // the loaded sample has a right channel
    bool foldedStereo = false;   // a stereo file with identical sides, kept as one channel

    // ── Row 2: the edit controls ─────────────────────────────────────────────────────────────────
    // A pending shift in semitones; SAVE bakes it.
    int  pitchSemitones = 0;
    int  durationIndex  = 2;     // "1 BAR" — the target SYNC stretches/pitches to
    // BIT: the depth the sample came in at, and the depth now (never above it). A destructive
    // requantise, and the depth SAVE writes. ⚠️ Not the instrument's CRUSH.
    int  sourceBitDepth = 16;
    int  bitDepth       = 16;
    // Snap a dragged edge to a zero crossing; explicitly switchable on the view-tools row.
    bool snapEnabled    = true;

    // ── The selection, in FRAMES (not the 0..255 the instrument stores) ──────────────────────────
    int64_t selectionStart = 0;
    int64_t selectionEnd   = 0;

    // ── Slicing ──────────────────────────────────────────────────────────────────────────────────
    int sliceMethod      = 2;   // 0 = TRANSIENT, 1 = DIVIDE, 2 = OFF, 3 = MANUAL
    int sliceSensitivity = 64;  // TRANSIENT: the detector's threshold
    int sliceType        = 0;   // TRANSIENT / FIND HITS: 0 = DRUMS, 1 = TONAL (pt::OnsetType)
    int sliceCount       = 0;   // TRANSIENT / FIND HITS: 0 = "--" (as many as stand out), else the N strongest
    int sliceDivisions   = 8;   // DIVIDE: cut into N equal parts
    // Row 11: which slice, under every method. ⚠️ Slice 00's left edge is the sample start, not a
    // marker (`slice_marker_index()`). Under MANUAL it reaches one past the last slice: the next one.
    int sliceIndex       = 0;

    // ADD MARK: where the mark will go, drawn as its own line. −1 = none. Held, A's release places it;
    // tapped, it stays (`placingCut`): the D-pad moves it, START plays from it, A places, B cancels.
    int64_t pendingCut = -1;
    bool    placingCut = false;
    bool    pendingMoved = false;   // the held line was moved: the release places it rather than keeping it up

    // ⚠️ Kept for UNDO and the two SYNC ops; the slice rows read `effective_slice_position()`.
    int64_t slicePosition = 0;

    // The file's own markers (its `cue ` chunk), cleared by a length-changing op. What SLICE = OFF
    // shows and saves back, and where MANUAL starts. Sorted, unique, strictly inside the sample.
    std::vector<int> fileMarkers;

    // TRANSIENT can have a valid empty result (silence or sustained material).
    std::vector<int> transientMarkers;
    bool transientScanReady = false;

    struct HitReview {
        bool open = false;
        int instrument = -1, first = 0, end = 0, sourceMode = 0, sensitivity = 0, auditionSlice = 0;
        int type = 0, count = 0;
        bool snap = false;
        uint32_t generation = 0;
        std::vector<int> hits, originalCuts;

        int audition_start() const { return auditionSlice == 0 ? first : hits[auditionSlice - 1]; }
        int audition_end() const { return auditionSlice < static_cast<int>(hits.size()) ? hits[auditionSlice] : end; }
    } hitReview;

    struct ChopReview {
        std::vector<std::pair<int64_t, int64_t>> slices;
        int instrument = -1, sourceMode = 0, bitDepth = 16, selected = 0;
        uint32_t generation = 0;
        int64_t previewEnd = 0;
        bool single = false;
        bool open() const { return !slices.empty(); }
    } chopReview;

    struct LevelEdit {
        int instrument = -1, first = 0, end = 0, previewEnd = 0;
        uint32_t generation = 0;
        float peak = 0.f;
        int gainDb = 6, target = 2;
        bool normalize = false;
        bool open() const { return instrument >= 0; }
    } levelEdit;

    // The boundaries the user placed or moved, sorted, strictly increasing; they override the
    // method's. ⚠️ Live only while the stamp below matches (`manual_markers_live()`); empty is live.
    std::vector<SliceMarker> manualMarkers;

    // The (method, parameter) `manualMarkers` was made under; a change makes them stale.
    int manualKeyMethod = -1;
    int manualKeyParam  = -1;

    // The markers as they were when the Undo backup was taken: an Undo that brings back that
    // length (a SYNC, a cut) brings them back too. `length` < 0 = none.
    struct UndoMarkers {
        bool restoreOnUndo = false;   // the edit reset the markers (cut, crop, SYNC): Undo restores
        int length = -1;
        std::vector<int> fileMarkers;
        std::vector<SliceMarker> manualMarkers;
        int manualKeyMethod = -1, manualKeyParam = -1;
    };
    // UNDO steps (newest last) and REDO steps, in the order they happened. An audio step's sound is
    // the engine's (its undo history, in step with these); every step carries the marks, method and
    // slice it goes back to. Mark edits (add, remove, a drag, CLEAR MARKS, applied hits) are steps too.
    struct HistoryStep {
        bool audio = false;
        UndoMarkers marks;
        int method = -1, slice = 0;
    };
    std::vector<HistoryStep> history, future;
    HistoryStep pendingStep;   // an audio edit's step, from its backup until it is settled
    // Slices picked on the EDIT page, in the order picked. While any are picked the edits act on each
    // of them instead of START..END. `picking`: the picking mode is up, its highlight on `pickCursor`.
    std::vector<int> picks;
    // AUDITION (SLICE page): stepping to a slice, or moving the picking outline, plays it. Kept across opens.
    bool sliceAudition = true;
    int  xfadeIndex = 2;   // XFADE length, an index into xfade_ms(): 50 ms to begin with
    // MODE BEAT: the loop's tempo and the grid. `beatBpmGuess`: what the file name or its length in whole
    // bars says (the editor fills it on open); TEMPO starts there, drawn "~" while it is still the guess.
    int  beatBpm = 0, beatBpmGuess = 120, beatGrid = 2;   // grid 0 = 1/4, 1 = 1/8, 2 = 1/16
    bool beatBpmGuessed = true;
    int  beat_bpm() const { return beatBpm > 0 ? beatBpm : beatBpmGuess; }
    // The grid's marks, worked out when read, for the tempo, grid and audio they were made for.
    mutable std::vector<int> beatMarkers;
    mutable int beatKeyBpm = -1, beatKeyGrid = -1, beatKeyFrames = -1, beatKeyRate = -1;
    // OVERWRITE asked once: the next A on it replaces the file. Anything else, or a move, takes it back.
    bool overwriteArmed = false;
    // SLICE PITCH and SLICE PAN, by slice number: the instrument's, mirrored here and written back on each
    // change. `openSliceSettings`: as the editor opened, put back if the session is left unsaved.
    std::vector<songcore::Instrument::SliceSetting> sliceSettings, openSliceSettings;
    songcore::Instrument::SliceSetting slice_setting(int slice) const {
        return slice >= 0 && slice < static_cast<int>(sliceSettings.size()) ? sliceSettings[static_cast<size_t>(slice)]
                                                                           : songcore::Instrument::SliceSetting{};
    }
    bool picking = false;
    int  pickCursor = 0;
    bool picked(int slice) const { return std::find(picks.begin(), picks.end(), slice) != picks.end(); }
    int markDragSlice = -1;   // a drag of this slice's mark took the snapshot; −1 = the next one takes it

    // ── Row 16: the FX row ───────────────────────────────────────────────────────────────────────
    int fxType   = 0;   // 0 = OTT, 1 = DUST, 2 = DRIVE, 3 = EQ, 4 = SYNC
    int fxValue  = 0;   // OTT / DUST / DRIVE: the amount. 0 = nothing to audition or apply
    int fxEqSlot = -1;  // EQ: the slot in the 128-preset bank. −1 = none, drawn "--"
    int syncType = 0;   // when fxType == SYNC: 0 = RPITCH (resample), 1 = TSTRETCH (SOLA)

    // ── The TSTRETCH box (A on the TSTRETCH cell) ────────────────────────────────────────────────
    // Session settings: APPLY on the FX row uses them whether or not the box is up.
    bool        stretchOpen    = false;
    StretchCell stretchCursor  = StretchCell::DURATION;
    int         stretchBpm     = 0;    // the tempo to fit to. ⚠️ 0 = the song's, read when it is needed
    int         stretchGrainMs = 40;   // the length of each piece, in milliseconds (sola-stretch.h)

    // ── Flags ────────────────────────────────────────────────────────────────────────────────────
    // An unsaved destructive edit is in the engine's buffer. B asks before dropping it.
    bool isModified       = false;
    bool showConfirmClose = false;

    // 0..1 while the sample sounds, −1 when not: the playhead line.
    float playbackPosition = -1.0f;

    // ── Derived ──────────────────────────────────────────────────────────────────────────────────

    // The parameter `manualMarkers` is keyed to: SENS under TRANSIENT, BY under DIVIDE.
    int manual_key_param() const;

    // The hand-placed markers still belong to what is on screen. ⚠️ The stamp alone: empty can be live.
    bool manual_markers_live() const;

    // The method's own markers: the file's under OFF/MANUAL, the detector's under TRANSIENT, none
    // under DIVIDE. ⚠️ Read through `marker_count()`/`marker_position()`, where hand-placed ones win.
    const std::vector<int>& method_markers() const;

    // How many boundaries are in force. ⚠️ Every reader counts through here.
    int marker_count() const;

    // Boundary `k`'s frame; an unplaced one sits on its predecessor (or frame 0). Not clamped.
    int64_t marker_position(int k) const;

    // The marker at the left edge of slice `sliceIndex`. −1 on slice 00; one past the list on
    // MANUAL's free slot.
    int slice_marker_index() const;

    // Row 11's top index: N markers → N, MANUAL one further.
    int slice_index_ceiling() const;

    // (start, end) of slice `idx`. OFF = the whole sample.
    void slice_bounds(int idx, int64_t& start, int64_t& end) const;
    // The selection a slice gives: its bounds, inside the buffer and at least one frame wide
    // (16 slices of a 3-frame sample share frames). CHOP keeps using `slice_bounds` and skips empties.
    void slice_selection(int idx, int64_t& start, int64_t& end) const;

    // Row 11's position: the start of the slice under the cursor.
    int64_t effective_slice_position() const;

    // The visible frame window: the whole sample at zoom 0, else `totalFrames >> zoom` centred on
    // what the cursor points at. A playhead takes the centre only while the selection does not fit.
    int64_t view_start() const;
    int64_t view_end() const;
    int max_zoom() const;
    int64_t visible_frames() const;
    int64_t fine_step() const;
    void set_zoom(int level);
    void fit_selection(bool slice);
    std::string zoom_display() const;

    // "MM:SS.CC", scaled by the pending pitch — what SAVE will bake.
    std::string duration_display() const;

    // The tempo the sample is if it holds DURATION's bar count; 0 outside 1..999. Scaled by the
    // pending pitch, as `duration_display` is.
    int source_bpm() const;

    // "NNNBPM", "---BPM" when none.
    std::string bpm_display() const;

    // TSTRETCH's tempo: the box's BPM, or the song's while unmoved.
    int stretch_bpm(int song_tempo) const { return stretchBpm > 0 ? stretchBpm : song_tempo; }

    // DURATION, BPM, PITCH, GRAIN back to their opening values.
    void reset_stretch();

    // OTT / DUST / DRIVE has an amount, or EQ has a slot.
    bool fx_armed() const;

    // What the engine takes beside `fxType`: the amount, or the EQ slot.
    int fx_param() const;
};

// ── The TSTRETCH box: a modal over the lower half ───────────────────────────────────────────────

// `d_row` walks the column, `d_col` crosses between PREVIEW and APPLY.
StretchCell stretch_step(StretchCell from, int d_row, int d_col);

CursorContext stretch_cursor_context(const SampleEditorState& s, int song_tempo);

void stretch_handle_input(SampleEditorState& s, const InputAction& action, int song_tempo);

// No-op when the box is not open.
void draw_stretch_editor(Canvas& c, const SampleEditorState& s, int song_tempo, const Theme& t);

// What `handle_input` changed, so the dispatcher knows which engine calls to make.
struct SampleEditorInputResult {
    bool modified = false;
    // RATE and BIT are destructive: the dispatcher rebuilds the audio from the cached original.
    bool rateModeChanged = false;
    bool bitDepthChanged = false;
    bool sliceSettingChanged = false;   // SLICE PITCH or PAN: the dispatcher writes them to the instrument
};

// A loop's tempo from its name ("90bpm"), else from its length in whole bars, else the song's (sample_editor.cpp).
int guess_loop_bpm(const std::string& name, int frames, int sampleRate, int songTempo);

/** The TIMESTRETCH box's lines: a name, its value, and its StretchCell (-1 = a reading). */
struct StretchRow { const char* label; std::string value; int cell; };
std::vector<StretchRow> stretch_rows(const SampleEditorState& s, int song_tempo);

class SampleEditorModule {
public:
    static constexpr int WIDTH  = 640;
    static constexpr int HEIGHT = 480;   // full-screen: no top strip, no right bar

    // One (min, max) pair per pixel column: 620, or 834 across a wide canvas (specs/wide-mode.md).
    static int waveform_w() { return DESIGN_W - 20; }

    // ── Pages: each a list of rows on screen, the view strip first, each cell a row/column ID ────
    static constexpr int PAGE_SLICE = 0, PAGE_EDIT = 1, PAGE_FX = 2, PAGE_FILE = 3, PAGE_COUNT = 4;
    struct Cell {
        int row = -1, col = 0;   // row −1: shown only, never under the cursor (col says which)
        bool operator==(const Cell& o) const { return row == o.row && col == o.col; }
    };
    static constexpr int SHOW_SLICE_LENGTH = 0, SHOW_SELECTION_LENGTH = 1, SHOW_PICKS = 2;
    static constexpr int PICK_ROW = 20;   // PICK SLICES (col 0), CLEAR PICKS (col 1)
    static constexpr int AUDITION_COL = 4;   // on row 11, after SLICE, START, CLEAR MARKS, TO PHRASE
    static constexpr int SLICE_PITCH_COL = 5, SLICE_PAN_COL = 6;   // row 11 too
    static constexpr int REDO_COL = 6;   // on row 14, after UNDO
    static constexpr int XFADE_COL = 4;  // on row 15, after GAIN dB
    static const std::vector<int>& xfade_ms();   // 10 25 50 100 250 500
    static std::vector<std::vector<Cell>> page_rows(const SampleEditorState& s, int page);
    // The cursor moves on the page's grid; a cell the page no longer shows moves it to one it does.
    static void step_row(SampleEditorState& s, int delta);
    static void step_col(SampleEditorState& s, int delta);
    static void snap_cursor(SampleEditorState& s);
    static void set_page(SampleEditorState& s, int page);   // wraps; each page keeps its cursor
    static constexpr int TO_INST_ROW = 12;
    static constexpr int TO_INST_COL = 4;
    static constexpr int FIND_HITS_COL = 5;
    static constexpr int LEVEL_ROW = 15;
    static constexpr int LEVEL_COL = 3;

    static const std::vector<std::string>& source_values();    // LEFT / RIGHT / STEREO / MONO
    static const std::vector<std::string>& rate_values();      // HIGH / NORM / LOFI
    // That depth and every standard one below it, highest first. No 12: WAV has none.
    static std::vector<std::string> bit_depth_choices(int source_bits);
    static const std::vector<std::string>& duration_values();  // 4 BAR … 1/32

    // Beats per DURATION index: "1 BAR" = 4, halving each step.
    static double duration_beats(int duration_index);
    static const std::vector<std::string>& fx_types();         // OTT / DUST / DRIVE / EQ / SYNC
    static const std::vector<std::string>& sync_types();       // RPITCH / TSTRETCH
    static const std::vector<std::string>& slice_methods();    // TRANSIENT / DIVIDE / OFF / MANUAL
    static const std::vector<std::string>& slice_types();      // DRUMS / TONAL
    static const std::vector<std::string>& ops_row1();         // CROP COPY CUT DUPL PASTE DEL
    static const std::vector<std::string>& ops_row2();         // NORM FADE+ FADE- SLNC REV UNDO
    static const std::vector<std::string>& ops_row3();         // DC FIX / INVERT / DECLICK / GAIN dB

    // `fxValue` means something different under each.
    static constexpr int FX_OTT   = 0;
    static constexpr int FX_DUST  = 1;
    static constexpr int FX_DRIVE = 2;
    static constexpr int FX_EQ    = 3;   // reads `fxEqSlot`, not the amount
    static constexpr int FX_SYNC  = 4;   // fxValue is unused; syncType picks RPITCH vs TSTRETCH

    static constexpr int SYNC_RPITCH   = 0;   // resample: faster is higher
    static constexpr int SYNC_TSTRETCH = 1;   // the pitch held; A on the cell opens its box

    static constexpr int SLICE_TRANSIENT = 0;
    static constexpr int SLICE_DIVIDE    = 1;
    static constexpr int SLICE_OFF       = 2;
    // ⚠️ Appended after OFF: `sliceMethod` survives a session.
    static constexpr int SLICE_MANUAL    = 3;
    static constexpr int SLICE_BEAT      = 4;   // marks on a beat grid at TEMPO (beatBpm, beatGrid)
    static const std::vector<std::string>& beat_grids();   // 1/4 / 1/8 / 1/16



    void draw(Canvas& c, int x, int y, const SampleEditorState& s, const Theme& t) const;

    CursorContext cursor_context(const SampleEditorState& s) const;

    SampleEditorInputResult handle_input(SampleEditorState& s, const InputAction& action) const;

    // Seconds to the millisecond, minutes from a minute up: "0.500 s", "1:02.345".
    static std::string time_text(int64_t frames, int sample_rate);

    /** What a cell of page_rows says: a button's text, or a name with its value. */
    struct CellText {
        std::string label, value;
        bool        button = false;
    };
    static CellText cell_text(const Cell& cell, const SampleEditorState& s);
    /** The message of the moment for the line at the wave: a tool's answer, or what a review's buttons do. */
    static std::string wave_message(const SampleEditorState& s);

private:
    // One cell of a page, by its row/column ID.
    static void draw_cell(Canvas& c, int x, int y, int w, const Cell& cell, const SampleEditorState& s,
                          const Theme& t, bool active);
    // The wave, the S/E edges, slice boundaries and the playhead.
    void draw_waveform(Canvas& c, int x, int y, int width, int height,
                       const SampleEditorState& s, const Theme& t) const;

    // B on a modified sample.
    void draw_confirm_dialog(Canvas& c, int x, int y, const Theme& t) const;
};

}  // namespace pt::ui
