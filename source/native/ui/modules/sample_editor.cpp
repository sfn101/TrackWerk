#include "ui/modules/sample_editor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "common/sample_level.h"
#include "ui/helpers.h"
#include "ui/modules/confirm_dialog.h"

namespace pt::ui {

namespace {

// A bounds-safe `list[i]`: a slip shows a wrong label rather than reading past the end.
const std::string& at(const std::vector<std::string>& v, int i) {
    static const std::string kEmpty;
    if (v.empty()) return kEmpty;
    return v[static_cast<size_t>(std::clamp(i, 0, static_cast<int>(v.size()) - 1))];
}

int at_int(const std::vector<int>& v, int i) {
    return v.empty() ? 0 : v[static_cast<size_t>(std::clamp(i, 0, static_cast<int>(v.size()) - 1))];
}

/** A vertical 1px rule from (x, y0), `h` tall. */
void v_line(Canvas& c, int x, int y0, int h, Argb color, int thickness = 1) {
    if (h <= 0) return;   // a zero-length butt-capped line draws nothing; neither does this
    c.fill_rect(x, y0, thickness, h, color);
}

}  // namespace

// ─── The vocabularies ────────────────────────────────────────────────────────────────────────────

const std::vector<std::string>& SampleEditorModule::source_values() {
    static const std::vector<std::string> v{"LEFT", "RIGHT", "STEREO", "MONO"};
    return v;
}
const std::vector<std::string>& SampleEditorModule::rate_values() {
    static const std::vector<std::string> v{"HIGH", "NORM", "LOFI"};
    return v;
}
std::vector<std::string> SampleEditorModule::bit_depth_choices(int source_bits) {
    std::vector<std::string> v;
    for (const int bits : {32, 24, 16, 8})
        if (bits <= source_bits) v.push_back(std::to_string(bits));
    if (v.empty()) v.push_back("8");
    return v;
}
const std::vector<std::string>& SampleEditorModule::duration_values() {
    static const std::vector<std::string> v{"4 BAR", "2 BAR", "1 BAR", "1/2",
                                            "1/4",   "1/8",   "1/16",  "1/32"};
    return v;
}
double SampleEditorModule::duration_beats(int duration_index) {
    const int i = std::clamp(duration_index, 0, static_cast<int>(duration_values().size()) - 1);
    return 16.0 / static_cast<double>(1 << i);   // 4 BAR = 16 beats, halving to 1/32 = 0.125
}
const std::vector<std::string>& SampleEditorModule::fx_types() {
    static const std::vector<std::string> v{"OTT", "DUST", "DRIVE", "EQ", "SYNC"};
    return v;
}
const std::vector<std::string>& SampleEditorModule::sync_types() {
    static const std::vector<std::string> v{"RPITCH", "TSTRETCH"};
    return v;
}
const std::vector<std::string>& SampleEditorModule::slice_methods() {
    static const std::vector<std::string> v{"TRANSIENT", "DIVIDE", "OFF", "MANUAL", "BEAT"};
    return v;
}
const std::vector<int>& SampleEditorModule::xfade_ms() {
    static const std::vector<int> v{10, 25, 50, 100, 250, 500};
    return v;
}
const std::vector<std::string>& SampleEditorModule::beat_grids() {
    static const std::vector<std::string> v{"1/4", "1/8", "1/16"};
    return v;
}
const std::vector<std::string>& SampleEditorModule::slice_types() {
    static const std::vector<std::string> v{"DRUMS", "TONAL"};
    return v;
}
const std::vector<std::string>& SampleEditorModule::ops_row1() {
    static const std::vector<std::string> v{"CROP", "COPY", "CUT", "DUPL", "PASTE", "DEL"};
    return v;
}
const std::vector<std::string>& SampleEditorModule::ops_row2() {
    static const std::vector<std::string> v{"NORM -1", "FADE IN", "FADE OUT", "SILENCE", "REVERSE", "UNDO"};
    return v;
}
const std::vector<std::string>& SampleEditorModule::ops_row3() {
    static const std::vector<std::string> v{"DC FIX", "INVERT", "DECLICK", "GAIN dB"};
    return v;
}

// ─── The pages (specs/sample-editor-pages.md) ────────────────────────────────────────────────────
// Each page lists its rows top to bottom, the view strip first; each cell is a row/column ID, the
// same IDs the actions and the help read. A cell may sit on two pages (TO INST, UNDO).

std::vector<std::vector<SampleEditorModule::Cell>> SampleEditorModule::page_rows(const SampleEditorState& s,
                                                                                   int page) {
    std::vector<std::vector<Cell>> rows;
    rows.push_back({{1, 0}, {9, 0}, {9, 2}, {9, 3}, {9, 4}, {14, 5}, {14, REDO_COL}});   // ZOOM FIT ALL SNAP WAVE UNDO REDO
    const bool off = s.sliceMethod == SLICE_OFF;
    switch (page) {
        case PAGE_SLICE:
            if (off) {   // only the way in: a MODE, or a mark or the hit finder (they turn slicing on)
                rows.push_back({{10, 0}});
                rows.push_back({{12, 0}, {12, FIND_HITS_COL}});
                break;
            }
            if (s.sliceMethod == SLICE_TRANSIENT || s.sliceMethod == SLICE_MANUAL) rows.push_back({{10, 3}});   // HITS, in the line under the wave
            rows.push_back({{11, 0}, {11, 1}, {-1, SHOW_SLICE_LENGTH}, {11, SLICE_PITCH_COL}});       // SLICE  START  LENGTH  PITCH
            if (s.sliceMethod == SLICE_DIVIDE) rows.push_back({{10, 0}, {10, 1}, {11, SLICE_PAN_COL}});   // MODE  PARTS  PAN
            else if (s.sliceMethod == SLICE_BEAT) rows.push_back({{10, 0}, {10, 1}, {10, 2}, {11, SLICE_PAN_COL}});   // MODE  TEMPO  GRID  PAN
            else rows.push_back({{10, 0}, {10, 2}, {10, 1}, {11, SLICE_PAN_COL}});                    // MODE  TYPE  SENS  PAN
            rows.push_back({{12, FIND_HITS_COL}, {12, 0}, {12, 1}, {11, 2}});                         // FIND HITS  ADD  REMOVE  CLEAR
            rows.push_back({{11, AUDITION_COL}, {11, 3}, {12, TO_INST_COL}, {19, 3}});                // AUDITION  TO PHRASE  TO INST  CHOP
            break;
        case PAGE_EDIT:
            if (s.picks.empty()) rows.push_back({{8, 0}, {8, 1}, {-1, SHOW_SELECTION_LENGTH}});   // START  END  LENGTH
            else rows.push_back({{-1, SHOW_PICKS}});                                              // PICKED 03 OF 09 ...
            rows.push_back({{PICK_ROW, 0}, {PICK_ROW, 1}, {12, 2}, {12, 3}});           // PICK  CLEAR  SEL SLICE  SEL ALL
            rows.push_back({{13, 0}, {13, 2}, {13, 1}, {13, 4}, {13, 5}});            // CROP CUT COPY PASTE DEL
            rows.push_back({{14, 0}, {15, LEVEL_COL}, {14, 1}, {14, 2}, {14, 4}, {14, 3}});   // NORM GAIN FADES REVERSE SILENCE
            rows.push_back({{13, 3}, {15, 0}, {15, 1}, {15, 2}, {15, XFADE_COL}, {12, TO_INST_COL}});  // DUPL DC FIX INVERT DECLICK XFADE TO INST
            break;
        case PAGE_FX:
            rows.push_back({{16, 0}, {16, 1}, {1, 2}});   // EFFECT  AMOUNT  RATE
            rows.push_back({{2, 0}, {2, 1}});             // PITCH  FIT TO
            rows.push_back({{16, 2}});                    // APPLY
            break;
        default:
            rows.push_back({{18, 0}});                    // NAME
            rows.push_back({{1, 1}, {2, 2}});             // SOURCE  BIT
            rows.push_back({{19, 0}, {19, 1}, {19, 2}, {19, off ? 3 : 4}});   // LOAD SAVE OVERWRITE RECORD
            break;
    }
    return rows;
}

namespace {

using Rows = std::vector<std::vector<SampleEditorModule::Cell>>;

bool find_cell(const Rows& rows, int row, int col, int& r, int& c) {
    for (r = 0; r < static_cast<int>(rows.size()); ++r)
        for (c = 0; c < static_cast<int>(rows[static_cast<size_t>(r)].size()); ++c)
            if (rows[static_cast<size_t>(r)][static_cast<size_t>(c)] == SampleEditorModule::Cell{row, col}) return true;
    return false;
}

// The selectable cell nearest column `c` (a row is never only shown cells).
int nearest_selectable(const std::vector<SampleEditorModule::Cell>& row, int c) {
    const int n = static_cast<int>(row.size());
    c = std::clamp(c, 0, n - 1);
    for (int d = 0; d < n; ++d) {
        if (c - d >= 0 && row[static_cast<size_t>(c - d)].row >= 0) return c - d;
        if (c + d < n && row[static_cast<size_t>(c + d)].row >= 0) return c + d;
    }
    return 0;
}

void put(SampleEditorState& s, const SampleEditorModule::Cell& cell) {
    s.cursorRow = cell.row;
    s.cursorCol = cell.col;
}

}  // namespace

void SampleEditorModule::snap_cursor(SampleEditorState& s) {
    const Rows rows = page_rows(s, s.page);
    int r = 0, c = 0;
    if (find_cell(rows, s.cursorRow, s.cursorCol, r, c)) return;
    // A cell this page lost (slicing turned OFF, RECORD moved): the first cell under the strip.
    // HITS sits in the line under the wave, so SLICE's first cell is one row further down.
    const bool hits = s.page == PAGE_SLICE && rows.size() > 2 && find_cell(rows, 10, 3, r, c) && r == 1;
    const auto& first = rows[hits ? 2 : rows.size() > 1 ? 1 : 0];
    put(s, first[static_cast<size_t>(nearest_selectable(first, 0))]);
}

void SampleEditorModule::step_row(SampleEditorState& s, int delta) {
    s.overwriteArmed = false;
    snap_cursor(s);
    const Rows rows = page_rows(s, s.page);
    int r = 0, c = 0;
    find_cell(rows, s.cursorRow, s.cursorCol, r, c);
    const int n = static_cast<int>(rows.size());
    const int to = ((r + (delta < 0 ? -1 : 1)) % n + n) % n;   // the strip and the last row meet
    // The same place across the screen: rows with fewer cells have wider ones.
    const auto& from = rows[static_cast<size_t>(r)];
    const auto& dest = rows[static_cast<size_t>(to)];
    const int across = static_cast<int>((c + 0.5) * static_cast<double>(dest.size()) / static_cast<double>(from.size()));
    put(s, dest[static_cast<size_t>(nearest_selectable(dest, across))]);
}

void SampleEditorModule::step_col(SampleEditorState& s, int delta) {
    s.overwriteArmed = false;
    snap_cursor(s);
    const Rows rows = page_rows(s, s.page);
    int r = 0, c = 0;
    find_cell(rows, s.cursorRow, s.cursorCol, r, c);
    const auto& row = rows[static_cast<size_t>(r)];
    for (int k = c + (delta < 0 ? -1 : 1); k >= 0 && k < static_cast<int>(row.size()); k += delta < 0 ? -1 : 1)
        if (row[static_cast<size_t>(k)].row >= 0) { put(s, row[static_cast<size_t>(k)]); return; }
}

void SampleEditorModule::set_page(SampleEditorState& s, int page) {
    s.overwriteArmed = false;
    s.pageCursor[s.page] = {s.cursorRow, s.cursorCol};
    s.page = ((page % PAGE_COUNT) + PAGE_COUNT) % PAGE_COUNT;
    const auto kept = s.pageCursor[s.page];
    if (kept.row >= 0) { s.cursorRow = kept.row; s.cursorCol = kept.col; }
    else s.cursorRow = -2;   // never visited: snap_cursor puts it on the page's first cell
    snap_cursor(s);
}

// ─── SampleEditorState: the derived values ───────────────────────────────────────────────────────

int SampleEditorState::manual_key_param() const {
    if (sliceMethod == SampleEditorModule::SLICE_TRANSIENT) return sliceSensitivity | sliceType << 8 | sliceCount << 9;
    if (sliceMethod == SampleEditorModule::SLICE_DIVIDE)    return sliceDivisions;
    if (sliceMethod == SampleEditorModule::SLICE_BEAT)      return beat_bpm() | beatGrid << 12;
    return 0;   // MANUAL and OFF have no parameter for the markers to be keyed to
}

bool SampleEditorState::manual_markers_live() const {
    // ⚠️ The stamp alone: an empty live list (MANUAL, every boundary deleted) must still override
    // the file's cue points.
    return manualKeyMethod == sliceMethod && manualKeyParam == manual_key_param();
}

const std::vector<int>& SampleEditorState::method_markers() const {
    // Methods that compute rather than store read this empty list.
    static const std::vector<int> computed;

    switch (sliceMethod) {
        case SampleEditorModule::SLICE_TRANSIENT: return transientMarkers;
        case SampleEditorModule::SLICE_BEAT: {
            // A mark every 1/4, 1/8 or 1/16 at TEMPO from the start; at most the engine's 256.
            const int bpm = beat_bpm();
            if (beatKeyBpm != bpm || beatKeyGrid != beatGrid || beatKeyFrames != totalFrames || beatKeyRate != sampleRate) {
                beatMarkers.clear();
                const double step = sampleRate > 0 && bpm > 0 ? sampleRate * 60.0 / bpm / static_cast<double>(1 << beatGrid) : 0.0;
                for (int k = 1; step > 0.0 && beatMarkers.size() < 255; ++k) {
                    const int64_t at = static_cast<int64_t>(std::llround(k * step));
                    if (at >= totalFrames) break;
                    beatMarkers.push_back(static_cast<int>(at));
                }
                beatKeyBpm = bpm; beatKeyGrid = beatGrid; beatKeyFrames = totalFrames; beatKeyRate = sampleRate;
            }
            return beatMarkers;
        }
        // OFF and MANUAL both answer with the file's cue points, so MANUAL edits what it carries.
        case SampleEditorModule::SLICE_OFF:
        case SampleEditorModule::SLICE_MANUAL:    return fileMarkers;
        // DIVIDE derives its boundaries from `sliceDivisions` on every read, so there is no list.
        default:                                  return computed;
    }
}

int SampleEditorState::marker_count() const {
    return static_cast<int>(manual_markers_live() ? manualMarkers.size() : method_markers().size());
}

int64_t SampleEditorState::marker_position(int k) const {
    const int n = marker_count();
    if (k < 0 || n == 0) return 0;
    const int i = std::min(k, n - 1);   // past the end: the boundary an unplaced one is born on
    return manual_markers_live() ? static_cast<int64_t>(manualMarkers[static_cast<size_t>(i)].frame)
                                 : static_cast<int64_t>(method_markers()[static_cast<size_t>(i)]);
}

int SampleEditorState::slice_marker_index() const {
    if (sliceMethod == SampleEditorModule::SLICE_OFF) return -1;
    return sliceIndex - 1;   // −1 at index 0: slice 00's left edge is the sample's own start
}

int SampleEditorState::slice_index_ceiling() const {
    const int markers = marker_count();
    switch (sliceMethod) {
        // N markers make N + 1 slices …
        case SampleEditorModule::SLICE_TRANSIENT: return markers;
        case SampleEditorModule::SLICE_BEAT:      return markers;
        // … and MANUAL reaches one further, a slice born when dragged off its left neighbour.
        case SampleEditorModule::SLICE_MANUAL:    return markers + 1;
        case SampleEditorModule::SLICE_DIVIDE:
            return markers > 0 ? markers : std::max(sliceDivisions - 1, 0);
        default:                                  return 0;
    }
}

void SampleEditorState::slice_bounds(int idx, int64_t& start, int64_t& end) const {
    const int64_t total = static_cast<int64_t>(totalFrames);
    if (sliceMethod == SampleEditorModule::SLICE_OFF) {
        start = 0;
        end   = total;
        return;
    }

    // Marker `idx − 1` is slice `idx`'s left edge, marker `idx` its right.
    const int n = marker_count();
    if (n > 0) {
        // `marker_position` clamps past the end (MANUAL's free slot); the right edge does not —
        // past the last boundary the slice runs to the end.
        start = (idx == 0) ? 0 : marker_position(idx - 1);
        end   = (idx < n) ? marker_position(idx) : total;
        return;
    }

    if (sliceMethod == SampleEditorModule::SLICE_DIVIDE) {
        const int64_t div = std::max(sliceDivisions, 1);
        start = (static_cast<int64_t>(idx) * total) / div;
        end   = std::min((static_cast<int64_t>(idx + 1) * total) / div, total);
        return;
    }

    start = 0;   // TRANSIENT before the detector has run, and MANUAL on a sample with no boundaries
    end   = total;
}

void SampleEditorState::slice_selection(int idx, int64_t& start, int64_t& end) const {
    slice_bounds(idx, start, end);
    const int64_t total = totalFrames;
    start = std::clamp<int64_t>(start, 0, std::max<int64_t>(total - 1, 0));
    end   = std::clamp<int64_t>(end, start, total);
    if (end <= start && total > 0) end = start + 1;
}

int64_t SampleEditorState::effective_slice_position() const {
    int64_t start = 0, end = 0;
    slice_bounds(sliceIndex, start, end);
    return start;
}

int64_t SampleEditorState::view_start() const {
    if (zoomLevel == 0 || totalFrames <= 0) return 0;

    const int64_t total   = static_cast<int64_t>(totalFrames);
    const int64_t visible = visible_frames();

    const auto window_for = [&](int64_t center) {
        return std::clamp<int64_t>(center - visible / 2, 0, std::max<int64_t>(total - visible, 0));
    };

    // With nothing sounding, centre on the marker the cursor points at.
    int64_t center;
    if (viewCenter >= 0) {
        center = viewCenter;
    } else if (cursorRow == 8 && cursorCol == 1) {
        center = selectionEnd;
    } else if (cursorRow == 11 && sliceMethod != SampleEditorModule::SLICE_OFF) {
        center = effective_slice_position();
    } else {
        center = selectionStart;   // row 8 col 0, and every other row
    }
    const int64_t anchored = window_for(center);

    // A playhead pulls the window only when the selection does not fit; otherwise the view would
    // shake with nothing to reveal.
    if (viewCenter < 0 && playbackPosition >= 0.0f &&
        !(selectionStart >= anchored && selectionEnd <= anchored + visible)) {
        return window_for(static_cast<int64_t>(playbackPosition * static_cast<float>(total)));
    }
    return anchored;
}

int64_t SampleEditorState::view_end() const {
    const int64_t total = static_cast<int64_t>(totalFrames);
    if (zoomLevel == 0 || totalFrames <= 0) return total;
    const int64_t visible = visible_frames();
    return std::min<int64_t>(view_start() + visible, total);
}

int SampleEditorState::max_zoom() const {
    // 64 visible frames leaves room to inspect the waveform between individual samples.
    int level = 0;
    const int64_t total = std::max(totalFrames, 1);
    while (level < 24 && (total >> level) > 64) ++level;
    return std::max(4, level);
}

int64_t SampleEditorState::visible_frames() const {
    return std::max<int64_t>(static_cast<int64_t>(std::max(totalFrames, 0)) >>
                            std::clamp(zoomLevel, 0, max_zoom()), 1);
}

int64_t SampleEditorState::fine_step() const {
    return std::max<int64_t>(visible_frames() / SampleEditorModule::waveform_w(), 1);
}

void SampleEditorState::set_zoom(int level) {
    zoomLevel = std::clamp(level, 0, max_zoom());
    viewCenter = -1;
}

void SampleEditorState::fit_selection(bool slice) {
    int64_t start = selectionStart, end = selectionEnd;
    if (slice) slice_bounds(sliceIndex, start, end);
    start = std::clamp<int64_t>(start, 0, std::max(totalFrames, 0));
    end = std::clamp<int64_t>(end, start, std::max(totalFrames, 0));
    const int64_t length = std::max<int64_t>(end - start, 1);
    zoomLevel = 0;
    while (zoomLevel < max_zoom() &&
           std::max<int64_t>(static_cast<int64_t>(totalFrames) >> (zoomLevel + 1), 1) >= length)
        ++zoomLevel;
    viewCenter = start + (end - start) / 2;
}

std::string SampleEditorState::zoom_display() const {
    const int level = std::clamp(zoomLevel, 0, max_zoom());
    if (level >= 20) return std::to_string(1 << (level - 20)) + "MX";
    if (level >= 10) return std::to_string(1 << (level - 10)) + "KX";
    return std::to_string(1 << level) + "X";
}

std::string SampleEditorState::duration_display() const {
    if (sampleRate <= 0 || totalFrames <= 0) return "--:--.--";

    // The pending pitch is counted in: DURATION says what SAVE will bake.
    const double  ratio      = std::pow(2.0, pitchSemitones / 12.0);
    const int64_t effFrames  = std::max<int64_t>(static_cast<int64_t>(totalFrames / ratio), 1);
    const int64_t ms         = (effFrames * 1000) / sampleRate;

    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d.%02d", static_cast<int>(ms / 60000),
                  static_cast<int>((ms % 60000) / 1000), static_cast<int>((ms % 1000) / 10));
    return std::string(buf);
}

int SampleEditorState::source_bpm() const {
    if (sampleRate <= 0 || totalFrames <= 0) return 0;

    const double ratio   = std::pow(2.0, pitchSemitones / 12.0);
    const double seconds = static_cast<double>(totalFrames) / (ratio * sampleRate);
    if (seconds <= 0.0) return 0;

    const long bpm = std::lround(SampleEditorModule::duration_beats(durationIndex) * 60.0 / seconds);
    return (bpm < 1 || bpm > 999) ? 0 : static_cast<int>(bpm);
}

std::string SampleEditorState::bpm_display() const {
    const int bpm = source_bpm();
    return bpm > 0 ? std::to_string(bpm) + "BPM" : "---BPM";
}

void SampleEditorState::reset_stretch() {
    const SampleEditorState fresh;
    durationIndex  = fresh.durationIndex;
    stretchBpm     = fresh.stretchBpm;
    pitchSemitones = fresh.pitchSemitones;
    stretchGrainMs = fresh.stretchGrainMs;
}

bool SampleEditorState::fx_armed() const {
    if (fxType == SampleEditorModule::FX_EQ) return fxEqSlot >= 0;
    return fxType <= SampleEditorModule::FX_DRIVE && fxValue > 0;
}

int SampleEditorState::fx_param() const {
    return (fxType == SampleEditorModule::FX_EQ) ? fxEqSlot : fxValue;
}

// ─── The draw ────────────────────────────────────────────────────────────────────────────────────

namespace {

// Compact, consistent cards distinguish parameters from actions. Row IDs still belong to the
// existing dispatcher; these helpers only arrange and draw them.
void sample_button(Canvas& c, int x, int y, int w, const std::string& text,
                   bool active, const Theme& t, int scale = 3) {
    (void)scale;
    const Argb base = active ? t.rowCursor : t.rowEvery4th;
    c.panel_rect(x, y, w, 19, base, active ? t.rowCursor : with_alpha(t.textParam, .15f), 3);
    if (active) c.mark_focus(x, y, w, 19);   // the First Beat card keeps clear of it
    const auto label = Canvas::clip_label(text,w-12,12);
    c.draw_label(label,x+(w-Canvas::label_width(label,12))/2,y+3,
                 active?cursor_cell_ink(t):t.textValue,12);
}

void sample_field(Canvas& c, int x, int y, int w, const std::string& label,
                  const std::string& value, bool active, const Theme& t, int scale = 3) {
    c.panel_rect(x, y, w, 19, active ? t.rowCursor : t.rowEvery4th,
                 active ? t.rowCursor : with_alpha(t.textParam, .12f), 3);
    if (active) c.mark_focus(x, y, w, 19);
    const auto ink = active ? cursor_cell_ink(t) : t.textValue;
    c.draw_label(label, x + 7, y + 3, active ? ink : t.textParam,12);
    const int labelW = Canvas::label_width(label,12);
    const int available = std::max(1, w - labelW - 22);
    const auto v = Canvas::clip_text(value, std::max(1, (available + 1) / (5 * scale + 1)));
    c.draw_text(v, x + w - 8 - Canvas::text_width(v, 1, scale),
                y + (19 - 5 * scale) / 2, ink, 1, scale);
}

}  // namespace

// Seconds to the millisecond, minutes from a minute up: 0.500 s, 1:02.345.
std::string SampleEditorModule::time_text(int64_t frames, int sample_rate) {
    const int64_t ms = sample_rate > 0 ? frames * 1000 / sample_rate : 0;
    char b[32];
    if (ms < 60000) std::snprintf(b, sizeof(b), "%d.%03d s", int(ms / 1000), int(ms % 1000));
    else std::snprintf(b, sizeof(b), "%d:%02d.%03d", int(ms / 60000), int(ms % 60000 / 1000), int(ms % 1000));
    return b;
}

namespace {

std::string level_label(float gain, const char* unit) {
    char value[32];
    std::snprintf(value, sizeof(value), "%+.1f %s", sample_level::db(gain), unit);
    return value;
}

void draw_sample_level(Canvas& c, int x, int y, const SampleEditorState::LevelEdit& level,
                       const Theme& t) {
    constexpr int panelW = 496, panelH = 204;
    const int left = x + (SampleEditorModule::WIDTH - panelW) / 2;
    const int top = y + 240;
    c.panel_rect(left, top, panelW, panelH, t.background, t.rowCursor, 8);
    c.fill_rect(left + 1, top + 34, panelW - 2, 1, with_alpha(t.textParam, .20f));
    c.draw_label("SAMPLE LEVEL", left + 16, top + 8, t.textTitle, 18);
    const int valueDb = level.normalize ? sample_level::normalize_targets[level.target] : level.gainDb;
    const auto plan = sample_level::plan(level.peak, level.normalize, valueDb);
    const auto value = (valueDb > 0 ? "+" : "") + std::to_string(valueDb) +
                       (level.normalize ? " dBFS" : " dB");
    sample_button(c, left + 16, top + 47, 139, "CLEAN GAIN", !level.normalize, t);
    sample_button(c, left + 160, top + 47, 145, "PEAK NORMALIZE", level.normalize, t);
    sample_button(c, left + 312, top + 47, 168, "<   " + value + "   >", true, t);

    const auto meter = [&](int row, const char* name, float peak) {
        const int yy = top + row;
        c.draw_label(name, left + 17, yy, t.textParam, 12);
        c.fill_rect(left + 118, yy + 2, 244, 10, t.meterBackground);
        const float db = peak > 0.f ? sample_level::db(peak) : -60.f;
        const int fill = static_cast<int>(244.f * std::clamp((db + 60.f) / 60.f, 0.f, 1.f));
        if (fill > 0) c.fill_rect(left + 118, yy + 2, fill, 10, db >= 0.f ? t.meterHigh : t.meterLow);
        c.draw_label(peak > 0.f ? level_label(peak, "dBFS") : "SILENT",
                     left + 378, yy, t.textValue, 12);
    };
    meter(82, "INPUT PEAK", level.peak);
    meter(105, "OUTPUT PEAK", level.peak * plan.factor);
    std::string status = "GAIN TO APPLY  " + level_label(plan.factor, "dB");
    if (plan.limited) status += "  /  PEAK LIMIT";
    c.draw_label(status, left + 17, top + 132, plan.limited ? t.meterMid : t.textTitle, 12);
    c.draw_label("UP / DOWN: MODE     LEFT / RIGHT: VALUE", left + 17, top + 160, t.textParam, 12);
    c.draw_label("START: AUDITION     A: APPLY     B: CANCEL", left + 17, top + 180, t.textValue, 12);
}

}  // namespace

void SampleEditorModule::draw(Canvas& c, int x, int y, const SampleEditorState& s,
                              const Theme& t) const {
    c.set_surface_style(t.surfaceStyle);
    c.surface_rect(x, y, DESIGN_W, HEIGHT, t.background);
    const int W = DESIGN_W - 20;   // every row spans the canvas: 620, or 834 wide
    const int L = x + 10;

    // Header: the page tabs, then the sample's name (with * when edited) on the right.
    static const char* const tabs[PAGE_COUNT] = {"SLICE", "EDIT", "FX", "FILE"};
    int tabX = L;
    for (int i = 0; i < PAGE_COUNT; ++i) {
        const int w = Canvas::label_width(tabs[i], 15) + 22;
        if (i == s.page)
            c.panel_rect(tabX, y + 4, w, 22, mix_rgb(t.rowEvery4th, t.background, 60), with_alpha(t.textTitle, .55f), 4);
        c.draw_label(tabs[i], tabX + 11, y + 7, i == s.page ? t.textTitle : t.textParam, 15);
        tabX += w + 4;
    }
    const std::string name = Canvas::clip_label((s.sampleName.empty() ? "UNTITLED" : s.sampleName) +
                                                    (s.isModified ? " *" : ""), L + W - tabX - 12, 15);
    c.draw_label(name, L + W - Canvas::label_width(name, 15), y + 7, t.textValue, 15);

    // The page's rows: the strip above the wave, the rest in one panel under it, five rows tall on
    // every page so the wave never moves.
    const auto rows = page_rows(s, s.page);
    constexpr int PANEL_ROWS = 5;
    const int panelH = 8 + PANEL_ROWS * 25 + 3, panelTop = y + 452 - panelH;
    const int waveTop = y + 55;
    draw_waveform(c, x, waveTop, W, panelTop - 5 - waveTop, s, t);
    c.panel_rect(L, panelTop, W, panelH, t.sceneChrome ? mix_rgb(t.rowEvery4th, t.background, 38)
                                                       : recess(t.background, t.rowEvery4th, .75f),
                 with_alpha(t.textParam, .13f), 5);
    const bool reviewing = s.hitReview.open || s.chopReview.open();
    for (size_t r = 0; r < rows.size(); ++r) {
        const int rowY = r == 0 ? y + 31 : panelTop + 8 + int(r - 1) * 25;
        const int left = r == 0 ? L : L + 8, width = r == 0 ? W : W - 16;
        // A review takes the page's first row: which suggested slice plays, and how to move.
        if (r == 1 && s.page == PAGE_SLICE && reviewing) {
            const bool chop = s.chopReview.open();
            const auto shown = chop ? std::to_string(s.chopReview.selected + 1) + " / " + std::to_string(s.chopReview.slices.size())
                                    : std::to_string(s.hitReview.auditionSlice + 1) + " / " + std::to_string(s.hitReview.hits.size() + 1);
            sample_field(c, left, rowY, width / 2 - 4, chop ? "SLICE PREVIEW" : "PREVIEW", shown, false, t, 2);
            c.draw_label("LEFT / RIGHT: SLICE    START: PLAY", left + width / 2 + 8, rowY + 3, t.textParam, 12);
            continue;
        }
        const int n = static_cast<int>(rows[r].size());
        for (int i = 0; i < n; ++i) {
            const int a = left + i * (width + 4) / n, b = left + (i + 1) * (width + 4) / n - 4;
            const Cell cell = rows[r][static_cast<size_t>(i)];
            draw_cell(c, a, rowY, b - a, cell, s, t, cell.row >= 0 && s.cursorRow == cell.row && s.cursorCol == cell.col);
        }
    }
    if (s.page == PAGE_SLICE && s.sliceMethod == SLICE_OFF && !reviewing)
        c.draw_label("SLICING OFF: SET A MODE, ADD A MARK OR FIND HITS", L + 10, panelTop + 8 + 2 * 25 + 3, t.textEmpty, 12);

    if (s.picking) {
        c.fill_rect(L, y + 29, W, 23, with_alpha(t.background, .72f));
        c.panel_rect(L, panelTop, W, panelH, t.sceneChrome ? mix_rgb(t.rowEvery4th, t.background, 38)
                                                           : recess(t.background, t.rowEvery4th, .75f),
                     with_alpha(t.textParam, .13f), 5);
        c.draw_label("PICKING SLICES", L + 10, panelTop + 8 + 25 + 3, t.textTitle, 15);
        c.draw_label("A PICKS / A ON A PICK: DONE", L + 10, panelTop + 8 + 2 * 25 + 3, t.textValue, 12);
        c.draw_label("B UNPICKS / HOLD B: CLEAR ALL", L + 10, panelTop + 8 + 3 * 25 + 3, t.textValue, 12);
        c.draw_label("START PLAYS THE SLICE", L + 10, panelTop + 8 + 4 * 25 + 3, t.textValue, 12);
        c.draw_label("LEFT/RIGHT MOVE  UP/DOWN 4 SLICES  R+LEFT/RIGHT LEAVES", L + 2, y + 459, t.textTitle, 12);
        return;
    }
    // Footer: how to change page, and what this page's buttons do.
    const char* picksHint = "EDITS ACT ON EACH PICKED SLICE  SELECT+UP: UNDO";
    static const char* const hints[PAGE_COUNT] = {"REVERSE, GAIN dB: EDIT PAGE, ON THE SELECTED SLICE",
                                                  "EDITS ACT ON THE SELECTION  SELECT+UP: UNDO",
                                                  "START PLAYS WITH THE EFFECT  APPLY BAKES IT IN",
                                                  "SAVE AS A NEW FILE, OR OVERWRITE THIS ONE"};
    c.draw_label("R+LEFT/RIGHT PAGE", L + 2, y + 459, t.textTitle, 12);
    const char* hint = s.page == PAGE_EDIT && !s.picks.empty() ? picksHint : hints[std::clamp(s.page, 0, PAGE_COUNT - 1)];
    c.draw_label(hint, L + W - Canvas::label_width(hint, 12) - 2, y + 459, t.textParam, 12);

    // The boxes over the page keep their 640 layout in the middle of a wide canvas.
    const Canvas::OriginScope middle(c, c.origin_x() + wide_dx());
    if (s.levelEdit.open()) draw_sample_level(c, x, y, s.levelEdit, t);
    if (s.showConfirmClose) draw_confirm_dialog(c, x, y, t);
}

SampleEditorModule::CellText SampleEditorModule::cell_text(const Cell& cell, const SampleEditorState& s) {
    CellText out;
    const auto field = [&](const std::string& label, const std::string& value) { out = {label, value, false}; };
    const auto button = [&](const std::string& label) { out = {label, "", true}; };
    const auto secs = [&](int64_t frames) { return time_text(frames, s.sampleRate); };
    switch (cell.row) {
        case -1: {
            if (cell.col == SHOW_PICKS) {
                std::vector<int> sorted = s.picks;
                std::sort(sorted.begin(), sorted.end());
                std::string list = hex2(static_cast<int>(sorted.size())) + " OF " + hex2(s.slice_index_ceiling() + 1) + ":";
                for (const int k : sorted) list += " " + hex2(k);
                field("PICKED", list);
                return out;
            }
            int64_t a = s.selectionStart, b = s.selectionEnd;
            if (cell.col == SHOW_SLICE_LENGTH) s.slice_bounds(s.sliceIndex, a, b);
            field("LENGTH", secs(std::max<int64_t>(b - a, 0)));
            return out;
        }
        case 1:
            if (cell.col == 0) field("ZOOM", s.zoom_display());
            else if (cell.col == 1) field("SOURCE", s.hasStereoData ? at(source_values(), s.sourceMode)
                                                    : s.foldedStereo ? "MONO (L=R)" : "MONO");
            else field("RATE", at(rate_values(), s.rateMode));
            return out;
        case 2:
            if (cell.col == 0) field("PITCH", (s.pitchSemitones >= 0 ? "+" : "") + std::to_string(s.pitchSemitones));
            else if (cell.col == 1) field("FIT TO", at(duration_values(), s.durationIndex));
            else field("BIT", std::to_string(s.bitDepth));
            return out;
        case 8:
            field(cell.col == 0 ? "START" : "END", secs(cell.col == 0 ? s.selectionStart : s.selectionEnd));
            return out;
        case 9:
            if (cell.col == 0) button("FIT");
            else if (cell.col == 2) button("ALL");
            else if (cell.col == 3) field("SNAP", s.snapEnabled ? "ON" : "OFF");
            else field("WAVE", std::to_string(1 << std::clamp(s.waveformGain, 0, 3)) + "X");
            return out;
        case 10:
            if (cell.col == 0) field("MODE", at(slice_methods(), s.sliceMethod));
            else if (s.sliceMethod == SLICE_DIVIDE) field("PARTS", hex2(s.sliceDivisions));
            else if (s.sliceMethod == SLICE_BEAT && cell.col == 1)
                field("TEMPO", (s.beatBpm > 0 && !s.beatBpmGuessed ? "" : "~") + std::to_string(s.beat_bpm()));
            else if (s.sliceMethod == SLICE_BEAT) field("GRID", at(beat_grids(), s.beatGrid));
            else if (cell.col == 1) field("SENS", hex2(s.sliceSensitivity));
            else if (cell.col == 2) field("TYPE", at(slice_types(), s.sliceType));
            else field("HITS", s.sliceCount > 0 ? hex2(s.sliceCount) : "--");
            return out;
        case 11:
            if (cell.col == 0) {
                std::string index = hex2(s.sliceIndex);
                if (s.sliceMethod == SLICE_TRANSIENT || s.sliceMethod == SLICE_MANUAL || s.sliceMethod == SLICE_BEAT)
                    index += " / " + hex2(s.slice_index_ceiling() + 1);
                field("SLICE", index);
            } else if (cell.col == 1) {
                field("START", secs(s.sliceIndex == 0 ? 0 : s.effective_slice_position()));
            } else if (cell.col == AUDITION_COL) {
                field("AUDITION", s.sliceAudition ? "ON" : "OFF");
            } else if (cell.col == SLICE_PITCH_COL) {
                const int pitch = s.slice_setting(s.sliceIndex).pitch;
                field("PITCH", (pitch >= 0 ? "+" : "") + std::to_string(pitch));
            } else if (cell.col == SLICE_PAN_COL) {
                const int pan = s.slice_setting(s.sliceIndex).pan;
                field("PAN", pan < 0 ? "--" : hex2(pan));
            } else button(cell.col == 2 ? "CLEAR MARKS" : "TO PHRASE");
            return out;
        case 12: {
            static const char* const tools[] = {"ADD MARK", "REMOVE MARK", "SEL SLICE", "SEL ALL", "TO INST", "FIND HITS"};
            button(cell.col == FIND_HITS_COL && s.hitReview.open ? "APPLY HITS" : tools[std::clamp(cell.col, 0, 5)]);
            return out;
        }
        case 13: button(at(ops_row1(), cell.col)); return out;
        case 14: button(cell.col == REDO_COL ? "REDO" : at(ops_row2(), cell.col)); return out;
        case 15:
            if (cell.col == XFADE_COL) field("XFADE", std::to_string(at_int(xfade_ms(), s.xfadeIndex)) + " ms");
            else button(at(ops_row3(), cell.col));
            return out;
        case 16:
            if (cell.col == 0) field("EFFECT", at(fx_types(), s.fxType));
            else if (cell.col == 2) button("APPLY");
            else if (s.fxType == FX_EQ) field("EQ SLOT", s.fxEqSlot >= 0 ? hex2(s.fxEqSlot) + " >" : "-- >");
            else if (s.fxType == FX_SYNC) field("SYNC", at(sync_types(), s.syncType));
            else field("AMOUNT", hex2(s.fxValue));
            return out;
        case 18:
            field("NAME", s.sampleName.empty() ? "UNTITLED" : s.sampleName);
            return out;
        case PICK_ROW:
            button(cell.col == 0 ? "PICK SLICES" : "CLEAR PICKS");
            return out;
        case 19:
            if (cell.col == 3 && s.sliceMethod != SLICE_OFF)
                button(s.chopReview.open() ? (s.chopReview.single ? "EXPORT ONE" : "EXPORT ALL") : "CHOP TO FILES");
            else if (cell.col >= 3) button("RECORD");
            else if (cell.col == 2 && s.overwriteArmed) button("A: OVERWRITE");
            else button(cell.col == 0 ? "LOAD" : cell.col == 1 ? "SAVE" : "OVERWRITE");
            return out;
        default:
            break;
    }
    return out;
}

void SampleEditorModule::draw_cell(Canvas& c, int x, int y, int w, const Cell& cell, const SampleEditorState& s,
                                   const Theme& t, bool active) {
    const CellText text = cell_text(cell, s);
    if (text.button) sample_button(c, x, y, w, text.label, active, t, 2);
    else if (!text.label.empty()) sample_field(c, x, y, w, text.label, text.value, active, t, 2);
}

std::string SampleEditorModule::wave_message(const SampleEditorState& s) {
    if (!s.toolMessage.empty()) return s.toolMessage;
    if (s.chopReview.open()) return "UP: ALL  DOWN: ONE  A: EXPORT  B: BACK";
    if (s.hitReview.open) return std::to_string(s.hitReview.hits.size()) + " SUGGESTED CUTS / A APPLY / B CANCEL";
    return "";
}

void SampleEditorModule::draw_waveform(Canvas& c, int x, int y, int width, int height,
                                       const SampleEditorState& s, const Theme& t) const {
    const int wfLeft  = x + 10;
    const int wfRight = wfLeft + width;
    // The last column inside the panel. Marks test against the edge and draw here, so an
    // end-of-view mark shows.
    const int wfLast  = wfRight - 1;
    const int waveTop = y + 30;
    const int waveH = height - 58;
    const int midY = waveTop + waveH / 2;

    c.panel_rect(wfLeft, y, width, height, t.vizBackground,
                 with_alpha(t.textParam, .25f), 5);
    c.fill_rect(wfLeft + 1, waveTop, width - 2, waveH, recess(t.background,t.vizBackground, .84f));
    c.fill_rect(wfLeft + 1, midY, width - 2, 1, with_alpha(t.textParam, .22f));
    for (int i = 1; i < 8; ++i)
        c.fill_rect(wfLeft + i * width / 8, waveTop, 1, waveH,
                    with_alpha(t.textParam, i % 2 ? .045f : .10f));
    c.fill_rect(wfLeft + 1, waveTop + waveH / 4, width - 2, 1, with_alpha(t.textParam, .05f));
    c.fill_rect(wfLeft + 1, waveTop + waveH * 3 / 4, width - 2, 1, with_alpha(t.textParam, .05f));

    const int64_t viewStart = s.view_start();
    const int64_t viewLen   = std::max<int64_t>(s.view_end() - viewStart, 1);
    const double viewLenF = static_cast<double>(viewLen);

    // Frame → pixel, for every mark on the panel.
    auto frame_x = [&](double frame) {
        return static_cast<double>(wfLeft) +
               ((frame - static_cast<double>(viewStart)) / viewLenF) * width;
    };

    // Picks: tinted, a bar under each; in the picking mode the highlight is a white outline.
    if (!s.picks.empty() || s.picking) {
        const int n = s.slice_index_ceiling() + 1;
        auto span = [&](int k, int& xa, int& xb) {
            int64_t a = 0, b = 0;
            s.slice_bounds(k, a, b);
            xa = std::clamp(static_cast<int>(frame_x(static_cast<double>(a))), wfLeft + 1, wfRight - 1);
            xb = std::clamp(static_cast<int>(frame_x(static_cast<double>(b))), wfLeft + 1, wfRight - 1);
        };
        for (const int k : s.picks) {
            if (k < 0 || k >= n) continue;
            int xa = 0, xb = 0;
            span(k, xa, xb);
            if (xb <= xa) continue;
            c.fill_rect(xa, waveTop, xb - xa, waveH, with_alpha(t.rowCursor, .20f));
            c.fill_rect(xa + 4, waveTop + waveH - 4, std::max(1, xb - xa - 8), 3, t.rowCursor);
        }
        if (s.picking && s.pickCursor >= 0 && s.pickCursor < n) {
            int xa = 0, xb = 0;
            span(s.pickCursor, xa, xb);
            if (xb > xa) {
                c.stroke_rect(xa, waveTop, xb - xa, waveH, 0xffffffff);
                c.stroke_rect(xa + 1, waveTop + 1, std::max(1, xb - xa - 2), waveH - 2, 0xffffffff);
            }
        }
    }
    // Whole-file overview and the current viewport remain stable while the detail is zoomed.
    c.fill_rect(wfLeft + 4, y + 3, width - 8, 12, with_alpha(t.textParam, .06f));
    const int overviewBins=static_cast<int>(s.overviewData.size()/2);
    for(int i=0;i<overviewBins;++i){
        const float lo=std::clamp(s.overviewData[i*2],-1.f,1.f);
        const float hi=std::clamp(s.overviewData[i*2+1],-1.f,1.f);
        v_line(c,wfLeft+i*width/std::max(overviewBins,1),y+9-static_cast<int>(hi*5),
               std::max(1,static_cast<int>((hi-lo)*5)),with_alpha(t.textParam,.48f));
    }
    if(s.totalFrames>0){
        const int left=wfLeft+static_cast<int>(static_cast<double>(viewStart)*width/s.totalFrames);
        const int viewportWidth=std::max(2,static_cast<int>(static_cast<double>(viewLen)*width/s.totalFrames));
        if (viewportWidth < width - 8) {
            c.fill_rect(wfLeft + 4, y + 3, std::max(0, left - wfLeft - 4), 12, with_alpha(t.vizBackground, .65f));
            const int right = left + viewportWidth;
            c.fill_rect(right, y + 3, std::max(0, wfRight - 4 - right), 12, with_alpha(t.vizBackground, .65f));
            c.stroke_rect(left - 1, y + 2, std::min(viewportWidth, wfRight - left) + 2, 14, 0xffffffff);
        } else {
            c.stroke_rect(left, y + 3, std::min(viewportWidth, wfRight - left), 12, with_alpha(t.textTitle, .85f));
        }
    }
    auto time_label=[&](int64_t frame){ return time_text(frame, s.sampleRate); };
    c.draw_text(time_label(viewStart), wfLeft + 7, y + 18, t.textParam, 1, 2);
    const auto endLabel=time_label(s.view_end());
    {   // The sample's own numbers, between the view's two edges.
        const std::string stats = s.bpm_display() + "  /  " + std::to_string(s.sampleRate) + "Hz  /  " + s.duration_display();
        c.draw_text(stats, wfLeft + (width - Canvas::text_width(stats, 1, 2)) / 2, y + 18, t.textParam, 1, 2);
    }
    c.draw_text(endLabel,wfRight-Canvas::text_width(endLabel,1,2)-7,y+18,t.textParam,1,2);
    char detail[96];
    const int64_t selected=std::max<int64_t>(s.selectionEnd-s.selectionStart,0);
    const double stepMs = s.sampleRate > 0 ? 1000.0 * static_cast<double>(s.fine_step()) / s.sampleRate : 0.0;
    if (stepMs < 1.0)
        std::snprintf(detail, sizeof(detail), "LEN %s   STEP %lld FRAMES", time_text(selected, s.sampleRate).c_str(),
                      static_cast<long long>(s.fine_step()));
    else
        std::snprintf(detail, sizeof(detail), "LEN %s   STEP %.1f ms", time_text(selected, s.sampleRate).c_str(), stepMs);
    c.fill_rect(wfLeft + 1, y + height - 18, width - 2, 1, with_alpha(t.textParam, .13f));
    std::string message = wave_message(s);
    if (message.empty()) message = detail;
    const Argb messageInk = (s.hitReview.open || s.chopReview.open()) ? 0xffffc166 :
                            s.toolMessage.empty() ? t.textParam : t.textTitle;
    if (width < waveform_w())
        c.draw_label(Canvas::clip_label(message, width - 14, 12), wfLeft + 7, y + height - 15, messageInk, 12);
    else
        c.draw_text(Canvas::clip_text(message,54), wfLeft + 7, y + height - 13, messageInk, 1, 2);


    // ── The wave itself: one vertical rule per bin, from its min to its max ──────────────────────
    if (s.waveformData.size() >= 2) {
        const int   bins  = static_cast<int>(s.waveformData.size()) / 2;
        const float halfH = waveH / 2.0f;
        const float gain=static_cast<float>(1 << std::clamp(s.waveformGain,0,3));
        int previousY=midY;
        std::vector<int64_t> markFrames;   // slice k starts at markFrames[k−1]
        if (!s.picks.empty())
            for (int k = 0; k < s.marker_count(); ++k) markFrames.push_back(s.marker_position(k));
        for (int i = 0; i < bins; ++i) {
            const float minVal = s.waveformData[static_cast<size_t>(i) * 2];
            const float maxVal = s.waveformData[static_cast<size_t>(i) * 2 + 1];

            const int cx  = wfLeft + static_cast<int>(static_cast<float>(i) *
                                                      static_cast<float>(width) /
                                                      static_cast<float>(bins));
            const int top = std::clamp(midY - static_cast<int>(maxVal * halfH * gain),waveTop,waveTop+waveH);
            const int bot = std::clamp(midY - static_cast<int>(minVal * halfH * gain),waveTop,waveTop+waveH);

            // Bins inside the selection are lit: that is the selection; S/E only mark its edges.
            const int64_t binFrame = viewStart + (static_cast<int64_t>(i) * viewLen) / bins;
            // With picks, the picked slices are what the edits act on: they are lit instead.
            const bool    inSel    = s.picks.empty()
                ? (binFrame >= s.selectionStart && binFrame < s.selectionEnd)
                : s.picked(static_cast<int>(std::upper_bound(markFrames.begin(), markFrames.end(), binFrame) - markFrames.begin()));
            const Argb ink=inSel?t.vizWave:t.textEmpty;
            v_line(c, cx, top, std::max(1,bot-top), ink);
            if(viewLen<=bins&&i>0)v_line(c,cx,std::min(previousY,top),std::abs(previousY-top)+1,ink);
            previousY=top;
        }
    } else {
        const std::string empty = s.totalFrames <= 0 ? "NO SAMPLE LOADED" : "WAVEFORM LOADING";
        c.draw_text(empty, wfLeft + (width - Canvas::text_width(empty, 1, 3)) / 2,
                    midY - 13, t.textParam, 1, 3);
        if (s.totalFrames <= 0) {
            const std::string hint = "Choose LOAD below to open a sample";
            c.draw_text(hint, wfLeft + (width - Canvas::text_width(hint, 1, 2)) / 2,
                        midY + 10, t.textEmpty, 1, 2);
        }
    }

    if (s.totalFrames <= 0) return;

    // ── The selection's two edges (not while slices are picked: the picks are the selection) ───
    if (s.picks.empty()) {
        const float sXf = frame_x(static_cast<double>(s.selectionStart));
        const float eXf = frame_x(static_cast<double>(s.selectionEnd));
        // Test the unclamped position, draw the clamped one: an edge scrolled out must vanish.
        if (sXf >= static_cast<float>(wfLeft) && sXf <= static_cast<float>(wfRight)) {
            const int sX = std::clamp(static_cast<int>(sXf), wfLeft, wfLast);
            v_line(c, sX, waveTop, waveH, t.textTitle);
            const int labelX = std::min(sX + 2, wfLast - 15);
            c.fill_rect(labelX, waveTop + 2, 14, 14, t.textTitle);
            c.draw_text("S", labelX + 2, waveTop + 4, t.vizBackground, 1, 2);
        }
        if (eXf >= static_cast<float>(wfLeft) && eXf <= static_cast<float>(wfRight)) {
            const int eX = std::clamp(static_cast<int>(eXf), wfLeft, wfLast);
            v_line(c, eX, waveTop, waveH, t.textTitle);
            const int labelX = std::max(eX - 16, wfLeft + 1);
            c.fill_rect(labelX, waveTop + 2, 14, 14, t.textTitle);
            c.draw_text("E", labelX + 2, waveTop + 4, t.vizBackground, 1, 2);
        }
    }

    const bool onSliceRow = (s.cursorRow == 11);

    // The band behind the slice under the cursor, faint so the wave shows through.
    auto highlight_slice = [&](int64_t start, int64_t end) {
        const int sX = static_cast<int>(std::clamp(frame_x(static_cast<double>(start)), static_cast<double>(wfLeft), static_cast<double>(wfRight)));
        const int eX = static_cast<int>(std::clamp(frame_x(static_cast<double>(end)), static_cast<double>(wfLeft), static_cast<double>(wfRight)));
        if (eX > sX) c.fill_rect(sX, waveTop, eX - sX, waveH, with_alpha(t.rowCursor, 0.1f));
    };

    // A slice boundary. The two bounding the current slice draw dimmer — the established look.
    auto boundary = [&](int64_t frame, bool active) {
        const float mXf = frame_x(static_cast<double>(frame));
        if (mXf < static_cast<float>(wfLeft) || mXf > static_cast<float>(wfRight)) return;
        v_line(c, std::min(static_cast<int>(mXf), wfLast), waveTop, waveH,
               active ? t.textEmpty : t.textParam);
    };

    // ── The slice boundaries: the detector's (TRANSIENT) or the file's (OFF) ─────────────────────
    const int markerCount = s.marker_count();
    if (markerCount > 0) {
        if (onSliceRow) {
            int64_t start = 0, end = 0;
            s.slice_bounds(s.sliceIndex, start, end);
            highlight_slice(start, end);
        }
        for (int idx = 0; idx < markerCount; ++idx) {
            // Marker `idx` is the right edge of slice `idx` and the left of `idx + 1`.
            const bool active = onSliceRow && (idx == s.sliceIndex - 1 || idx == s.sliceIndex);
            boundary(s.marker_position(idx), active);
        }
    }

    // ⚠️ Only while DIVIDE is arithmetic: once a marker is nudged the list above is the boundaries.
    if (s.sliceMethod == SLICE_DIVIDE && s.sliceDivisions > 0 && markerCount == 0) {
        const int64_t div   = s.sliceDivisions;
        const int64_t total = static_cast<int64_t>(s.totalFrames);
        if (onSliceRow) {
            highlight_slice((static_cast<int64_t>(s.sliceIndex) * total) / div,
                            std::min((static_cast<int64_t>(s.sliceIndex + 1) * total) / div, total));
        }
        for (int64_t i = 1; i < div; ++i) {
            const bool active = onSliceRow && (i == s.sliceIndex || i == s.sliceIndex + 1);
            boundary((i * total) / div, active);
        }
    }

    // ── ADD @S held: the cut it will make on A's release, in the cursor colour with a "+" tag. ─────
    if (s.pendingCut >= 0) {
        const float pXf = frame_x(static_cast<double>(s.pendingCut));
        if (pXf >= static_cast<float>(wfLeft) && pXf <= static_cast<float>(wfRight)) {
            const int pX = std::min(static_cast<int>(pXf), wfLast);
            v_line(c, pX, waveTop, waveH, t.rowCursor);
            const int labelX = std::min(pX + 2, wfLast - 15);
            c.fill_rect(labelX, waveTop + 18, 14, 14, t.rowCursor);
            c.draw_text("+", labelX + 2, waveTop + 20, t.vizBackground, 1, 2);
        }
    }

    // ── Slice numbers: a tracker's two hex digits at the foot of each slice wide enough to hold
    //    them; the slice under the cursor wears a filled tag, as S and E do. ─────────────────────
    if (s.sliceMethod != SLICE_OFF) {
        const int count = markerCount > 0 ? markerCount + 1
                        : (s.sliceMethod == SLICE_DIVIDE && s.sliceDivisions > 0 ? s.sliceDivisions : 0);
        constexpr int kTagH = 13;
        const int tagY = waveTop + waveH - kTagH - 2;
        for (int i = 0; i < count; ++i) {
            int64_t start = 0, end = 0;
            s.slice_bounds(i, start, end);
            const double l = frame_x(static_cast<double>(start)), r = frame_x(static_cast<double>(end));
            if (r <= wfLeft || l >= wfRight) continue;
            char tag[8];
            std::snprintf(tag, sizeof(tag), "%02X", i);   // 256 slices and more: "100", never "00" twice
            const int tagW = Canvas::label_width(tag, 11) + 6;
            const int tx = static_cast<int>(std::max<double>(l, wfLeft)) + 2;
            if (std::min<double>(r, wfRight) - tx < tagW + 2) continue;   // too narrow: the lines say it
            const bool current = onSliceRow && i == s.sliceIndex;
            if (current) {
                c.fill_rect(tx, tagY, tagW, kTagH, t.rowCursor);
                c.draw_label(tag, tx + 3, tagY, t.vizBackground, 11);
            } else {
                c.fill_rect(tx, tagY, tagW, kTagH, with_alpha(t.vizBackground, .65f));
                c.draw_label(tag, tx + 3, tagY, with_alpha(t.textParam, .85f), 11);
            }
        }
    }

    if (s.hitReview.open) {
        const auto& review = s.hitReview;
        highlight_slice(review.audition_start(), review.audition_end());
        for (const int frame : review.hits) {
            const double pos = frame_x(frame);
            if (pos < wfLeft || pos > wfRight) continue;
            const int mx = std::min(static_cast<int>(pos), wfLast);
            c.fill_rect(std::max(wfLeft, mx - 2), waveTop, 5, 3, 0xffffc166);
            for (int dy = 3; dy < waveH; dy += 8)
                v_line(c, mx, waveTop + dy, std::min(5, waveH - dy), 0xffffc166);
        }
    }

    if (s.chopReview.open()) {
        const auto [first, end] = s.chopReview.slices[s.chopReview.selected];
        const auto l = static_cast<int>(std::clamp(frame_x(first), double(wfLeft), double(wfRight)));
        const auto r = static_cast<int>(std::clamp(frame_x(end), double(wfLeft), double(wfRight)));
        if (r > l) {
            c.fill_rect(l, waveTop, r - l, waveH, with_alpha(0xffffc166, .12f));
            c.stroke_rect(l, waveTop, r - l, waveH, 0xffffc166);
        }
    }

    // ── The playhead ────────────────────────────────────────────────────────────────────────────
    if (s.playbackPosition >= 0.0f) {
        const float playFrame = s.playbackPosition * static_cast<float>(s.totalFrames);
        const float mXf       = frame_x(playFrame);
        if (mXf >= static_cast<float>(wfLeft) && mXf <= static_cast<float>(wfRight))
            v_line(c, std::min(static_cast<int>(mXf), wfLast - 1), waveTop, waveH, t.vizWave,
                   /*thickness=*/2);
    }
}

void SampleEditorModule::draw_confirm_dialog(Canvas& c, int x, int y, const Theme& t) const {
    // Covers the editor. ⚠️ So it is not in `modal_backdrop_active`: the bars must not dim either.
    c.fill_rect(x, y, WIDTH, HEIGHT, t.background);

    draw_confirm_box(c, "ARE YOU SURE?", t);
}

// ─── The cursor ──────────────────────────────────────────────────────────────────────────────────

CursorContext SampleEditorModule::cursor_context(const SampleEditorState& s) const {
    // The confirm dialog owns every button while it is up.
    if (s.showConfirmClose || s.hitReview.open || s.chopReview.open() || s.levelEdit.open()) return cc::none();

    switch (s.cursorRow) {
        case 0: return cc::read_only();   // the title bar

        case 1:
            switch (s.cursorCol) {
                case 0: return cc::hex_byte(s.zoomLevel, 0, s.max_zoom());
                // A mono sample: the cell reads MONO and cannot change (read_only, not none).
                case 1: return s.hasStereoData
                                   ? cc::toggle_ternary(at(source_values(), s.sourceMode), source_values())
                                   : cc::read_only();
                case 2: return cc::toggle_ternary(at(rate_values(), s.rateMode), rate_values());
                default: return cc::none();
            }

        case 2:
            switch (s.cursorCol) {
                // PITCH ±24 carried as 0..48; handle_input un-biases. A+B = +0.
                case 0: return cc::hex_byte(s.pitchSemitones + 24, 0, 48, -1, false, false, false,
                                            /*def=*/24);
                case 1: return cc::toggle_ternary(at(duration_values(), s.durationIndex), duration_values());
                case 2: {
                    // An 8-bit sample has nowhere lower to go.
                    const std::vector<std::string> choices = bit_depth_choices(s.sourceBitDepth);
                    if (choices.size() < 2) return cc::read_only();
                    return cc::toggle_ternary(std::to_string(s.bitDepth), choices);
                }
                default: return cc::none();
            }

        // Rows 3..8: A+DPAD drags a selection edge — the dispatcher's nudge_selection_edge.
        case 3: case 4: case 5: case 6: case 7: case 8:
            return cc::none();

        case 10:
            switch (s.cursorCol) {
                case 0: return cc::toggle_ternary(at(slice_methods(), s.sliceMethod), slice_methods());
                case 1:
                    if (s.sliceMethod == SLICE_DIVIDE)    return cc::hex_byte(s.sliceDivisions, 0, 255);
                    // TEMPO in BPM, 20..300; A+B back to the guess.
                    if (s.sliceMethod == SLICE_BEAT)      return cc::hex_byte(s.beat_bpm(), 20, 300, -1, false, false, false, s.beatBpmGuess);
                    return cc::hex_byte(s.sliceSensitivity, 0, 255);
                case 2:
                    if (s.sliceMethod == SLICE_BEAT) return cc::toggle_ternary(at(beat_grids(), s.beatGrid), beat_grids());
                    return cc::toggle_ternary(at(slice_types(), s.sliceType), slice_types());
                // 00 is drawn "--": as many as stand out. A+B goes back to it. Up to the engine's 128.
                case 3: return cc::hex_byte(s.sliceCount, 0, 0x80, -1, false, false, false, /*def=*/0);
                default: return cc::none();
            }

        case 11:
            // Col 1, the position, has no cell: A+DPAD drags the marker (nudge_slice_marker).
            if (s.cursorCol == 0 && s.sliceMethod != SLICE_OFF)
                return cc::hex_byte(s.sliceIndex, 0, s.slice_index_ceiling());
            // SLICE PITCH ±24 carried as 0..48, as PITCH; SLICE PAN "--" (the instrument's), A+B back to it.
            if (s.cursorCol == SLICE_PITCH_COL)
                return cc::hex_byte(s.slice_setting(s.sliceIndex).pitch + 24, 0, 48, -1, false, false, false, /*def=*/24);
            if (s.cursorCol == SLICE_PAN_COL) {
                const int pan = s.slice_setting(s.sliceIndex).pan;
                return cc::hex_byte(pan < 0 ? -1 : pan, 0, 255, /*empty_value=*/-1, /*can_delete=*/true, /*can_insert=*/true);
            }
            return cc::none();

        case 15:
            if (s.cursorCol == XFADE_COL) {   // A+LEFT/RIGHT picks the length; A applies it
                std::vector<std::string> names;
                for (const int ms : xfade_ms()) names.push_back(std::to_string(ms) + " ms");
                return cc::toggle_ternary(names[static_cast<size_t>(std::clamp(s.xfadeIndex, 0, static_cast<int>(names.size()) - 1))], names);
            }
            return cc::none();
        case 9: case 12: case 13: case 14:
            return cc::none();   // the op buttons: A fires them, there is nothing to step

        case 16:
            switch (s.cursorCol) {
                case 0: return cc::toggle_ternary(at(fx_types(), s.fxType), fx_types());
                case 1:
                    // An EQ SLOT, as every EQ cell: "--" is empty, A+RIGHT takes slot 00, A+B clears.
                    if (s.fxType == FX_EQ)
                        return cc::eq_slot(s.fxEqSlot);
                    if (s.fxType == FX_SYNC) return cc::toggle_ternary(at(sync_types(), s.syncType), sync_types());
                    return cc::hex_byte(s.fxValue, 0, 255);                            // an AMOUNT
                default: return cc::none();   // col 2 = APPLY, an action
            }

        case 18: case 19:
            return cc::none();   // NAME opens the keyboard; the save buttons are actions

        default:
            return cc::none();
    }
}

// ─── The edit ────────────────────────────────────────────────────────────────────────────────────

SampleEditorInputResult SampleEditorModule::handle_input(SampleEditorState& s,
                                                         const InputAction& action) const {
    SampleEditorInputResult r;

    // The EQ slot is the one cell here that deletes and inserts.
    if (s.cursorRow == 16 && s.cursorCol == 1 && s.fxType == FX_EQ) {
        r.modified = apply_optional_byte(s.fxEqSlot, 127, action);
        return r;
    }

    // SLICE PITCH and SLICE PAN: the slice you are on, grown into the list when it is past its end.
    if (s.cursorRow == 11 && (s.cursorCol == SLICE_PITCH_COL || s.cursorCol == SLICE_PAN_COL) &&
        s.sliceMethod != SLICE_OFF && s.sliceIndex >= 0 && s.sliceIndex < 256) {
        auto setting = s.slice_setting(s.sliceIndex);
        if (s.cursorCol == SLICE_PITCH_COL) {
            if (action.type != ActionType::SET_VALUE) return r;
            setting.pitch = std::clamp(action.value, 0, 48) - 24;
        } else if (action.type == ActionType::SET_VALUE) {
            setting.pan = std::clamp(action.value, 0, 255);
        } else if (action.type == ActionType::DELETE) {
            setting.pan = -1;
        } else if (action.type == ActionType::INSERT_DEFAULT) {
            setting.pan = 0x80;   // from "--", the middle
        } else {
            return r;
        }
        if (static_cast<int>(s.sliceSettings.size()) <= s.sliceIndex) s.sliceSettings.resize(static_cast<size_t>(s.sliceIndex) + 1);
        s.sliceSettings[static_cast<size_t>(s.sliceIndex)] = setting;
        r.modified = r.sliceSettingChanged = true;
        return r;
    }

    if (action.type != ActionType::SET_VALUE) return r;   // every other cell is a SET_VALUE cell
    const int v = action.value;

    switch (s.cursorRow) {
        case 1:
            switch (s.cursorCol) {
                case 0: s.set_zoom(v); r.modified = true; break;
                case 1:
                    if (s.sourceMode != v) {
                        s.sourceMode = v;
                        s.transientMarkers.clear();
                        s.transientScanReady = false;
                    }
                    r.modified = true;
                    break;
                case 2:
                    // Destructive: the module reports it, the dispatcher makes the engine calls.
                    if (v != s.rateMode) r.rateModeChanged = true;
                    s.rateMode = v;
                    r.modified = true;
                    break;
                default: break;
            }
            break;

        case 2:
            switch (s.cursorCol) {
                case 0: s.pitchSemitones = v - 24;  r.modified = true; break;   // un-bias (see cursor_context)
                case 1: s.durationIndex  = v;       r.modified = true; break;
                case 2: {
                    // Destructive like RATE.
                    const int bits = std::atoi(at(bit_depth_choices(s.sourceBitDepth), v).c_str());
                    if (bits != s.bitDepth) r.bitDepthChanged = true;
                    s.bitDepth = bits;
                    r.modified = true;
                    break;
                }
                default: break;
            }
            break;

        case 10:
            s.picks.clear();   // other settings make other slices: the picks would name the wrong ones
            switch (s.cursorCol) {
                case 0:
                    s.sliceMethod = v;
                    if (v == SLICE_TRANSIENT) {
                        s.transientMarkers.clear();
                        s.transientScanReady = false;
                    }
                    r.modified = true;
                    break;
                case 1:
                    if (s.sliceMethod == SLICE_BEAT) {
                        s.beatBpm = v;
                        s.beatBpmGuessed = v == s.beatBpmGuess;
                    } else if (s.sliceMethod != SLICE_DIVIDE) {
                        s.sliceSensitivity = v;
                        s.transientMarkers.clear();
                        s.transientScanReady = false;
                    } else {
                        s.sliceDivisions = v;
                    }
                    r.modified = true;
                    break;
                case 2:
                    if (s.sliceMethod == SLICE_BEAT) {
                        s.beatGrid = std::clamp(v, 0, 2);
                        r.modified = true;
                        break;
                    }
                    [[fallthrough]];
                case 3:
                    // Leaving "--" upward starts from the hits found now: one step adds the next strongest.
                    (s.cursorCol == 2 ? s.sliceType : s.sliceCount) =
                        s.cursorCol == 3 && s.sliceCount == 0 && v > 0 ? std::min(0x80, s.marker_count() + v) : v;
                    s.transientMarkers.clear();
                    s.transientScanReady = false;
                    r.modified = true;
                    break;
                default: break;
            }
            break;

        case 11:
            // Stepping the index selects that slice, so CROP/CHOP/preview act on the one in view.
            if (s.cursorCol == 0 && s.sliceMethod != SLICE_OFF) {
                int64_t start = 0, end = 0;
                s.slice_selection(v, start, end);
                s.sliceIndex      = v;
                s.selectionStart  = start;
                s.selectionEnd    = end;
                r.modified        = true;
            }
            break;

        case 15:
            if (s.cursorCol == XFADE_COL) {
                s.xfadeIndex = std::clamp(v, 0, static_cast<int>(xfade_ms().size()) - 1);
                r.modified = true;
            }
            break;

        case 16:
            switch (s.cursorCol) {
                case 0: s.fxType = v; r.modified = true; break;
                case 1:
                    if (s.fxType == FX_SYNC) s.syncType = v;
                    else                     s.fxValue  = v;
                    r.modified = true;
                    break;
                default: break;
            }
            break;

        default:
            break;
    }

    return r;
}

// ─── The TSTRETCH box ────────────────────────────────────────────────────────────────────────────

namespace {

// Low over the wave, where it stood before the pages, so the playhead of a preview runs in view above it.
constexpr int STRETCH_BOX_W   = 320;
constexpr int STRETCH_BOX_X   = (DESIGN_W_4_3 - STRETCH_BOX_W) / 2;
constexpr int STRETCH_BOX_Y   = 230;
constexpr int STRETCH_PAD     = 8;
constexpr int STRETCH_GAP     = 8;    // between the title and the lines
constexpr int STRETCH_LABEL_X = STRETCH_BOX_X + 14;
constexpr int STRETCH_VALUE_X = STRETCH_LABEL_X + 10 * CHAR_W;

/** One line of the box: a label and the cell beside it. No cell = a reading, no label = a blank line. */
struct StretchLine {
    const char* label;
    int         cell;   // a StretchCell, or −1
};
constexpr StretchLine STRETCH_LINES[] = {
    {"ORIG BPM", -1},
    {"DURATION", static_cast<int>(StretchCell::DURATION)},
    {"NEW BPM",  static_cast<int>(StretchCell::BPM)},
    {"PITCH",    static_cast<int>(StretchCell::PITCH)},
    {nullptr,    -1},
    {"GRAIN",    static_cast<int>(StretchCell::GRAIN)},
    {nullptr,    -1},
};
constexpr int STRETCH_LINE_COUNT = static_cast<int>(sizeof(STRETCH_LINES) / sizeof(STRETCH_LINES[0]));

// The title, air, the lines, then the PREVIEW / APPLY line.
constexpr int STRETCH_BOX_H =
    ROW_HEIGHT + STRETCH_GAP + (STRETCH_LINE_COUNT + 1) * ROW_HEIGHT + 2 * STRETCH_PAD;
static_assert(STRETCH_BOX_Y + STRETCH_BOX_H + MODAL_BORDER - 1 <= DESIGN_H,
              "the TSTRETCH box runs off the bottom of the screen");

/** PITCH as row 2 shows it: "+0", "+7", "-12". */
std::string signed_semitones(int v) { return (v >= 0 ? "+" : "") + std::to_string(v); }

std::string stretch_value(const SampleEditorState& s, StretchCell cell, int song_tempo) {
    switch (cell) {
        case StretchCell::DURATION: return at(SampleEditorModule::duration_values(), s.durationIndex);
        case StretchCell::BPM:      return pad3(s.stretch_bpm(song_tempo));
        case StretchCell::PITCH:    return signed_semitones(s.pitchSemitones);
        case StretchCell::GRAIN:    return hex2(s.stretchGrainMs);
        default:                    return "";
    }
}

}  // namespace

std::vector<StretchRow> stretch_rows(const SampleEditorState& s, int song_tempo) {
    std::vector<StretchRow> rows;
    for (const StretchLine& line : STRETCH_LINES) {
        if (line.label == nullptr) continue;
        const int bpm = s.source_bpm();
        rows.push_back({line.label, line.cell >= 0 ? stretch_value(s, static_cast<StretchCell>(line.cell), song_tempo) : bpm > 0 ? pad3(bpm) : "---", line.cell});
    }
    return rows;
}

StretchCell stretch_step(StretchCell from, int d_row, int d_col) {
    const bool onButtons = (from == StretchCell::PREVIEW || from == StretchCell::APPLY);
    if (d_col != 0 && onButtons) return (d_col > 0) ? StretchCell::APPLY : StretchCell::PREVIEW;
    if (d_row == 0) return from;
    if (onButtons) return (d_row < 0) ? StretchCell::GRAIN : from;
    return static_cast<StretchCell>(std::clamp(static_cast<int>(from) + d_row,
                                               static_cast<int>(StretchCell::DURATION),
                                               static_cast<int>(StretchCell::PREVIEW)));
}

CursorContext stretch_cursor_context(const SampleEditorState& s, int song_tempo) {
    using M = SampleEditorModule;
    switch (s.stretchCursor) {
        case StretchCell::DURATION:
            return cc::toggle_ternary(at(M::duration_values(), s.durationIndex), M::duration_values());
        case StretchCell::BPM: {
            // The song TEMPO's own range and steps; A+B goes back to following it.
            CursorContext c = cc::hex_byte(s.stretch_bpm(song_tempo), 20, 999, -1, false, false, false,
                                           /*def=*/song_tempo);
            c.largeStep = 10;
            return c;
        }
        case StretchCell::PITCH:
            // Row 2's own cell and bias; here A+B takes it back to +0.
            return cc::hex_byte(s.pitchSemitones + 24, 0, 48, -1, false, false, false, /*def=*/24);
        case StretchCell::GRAIN:
            return cc::hex_byte(s.stretchGrainMs, 5, 255, -1, false, false, false, /*def=*/40);
        default:
            return cc::none();   // PREVIEW and APPLY are actions
    }
}

void stretch_handle_input(SampleEditorState& s, const InputAction& action, int song_tempo) {
    if (action.type != ActionType::SET_VALUE) return;
    const int v = action.value;
    switch (s.stretchCursor) {
        case StretchCell::DURATION: s.durationIndex = v; break;
        // ⚠️ The song's own tempo is stored as 0, so the cell follows the song rather than remembering it.
        case StretchCell::BPM:      s.stretchBpm = (v == song_tempo) ? 0 : v; break;
        case StretchCell::PITCH:    s.pitchSemitones = v - 24; break;
        case StretchCell::GRAIN:    s.stretchGrainMs = v; break;
        default: break;
    }
}

void draw_stretch_editor(Canvas& c, const SampleEditorState& s, int song_tempo, const Theme& t) {
    const Canvas::OriginScope inMiddle(c, wide_dx());   // a 640-wide dialog, in the middle
    if (!s.stretchOpen) return;

    c.reset_clip();
    draw_modal_backdrop(c);
    c.panel_rect(STRETCH_BOX_X + 3, STRETCH_BOX_Y + 4, STRETCH_BOX_W, STRETCH_BOX_H,
                 0x88000000, 0x00000000, 7);
    c.panel_rect(STRETCH_BOX_X, STRETCH_BOX_Y, STRETCH_BOX_W, STRETCH_BOX_H,
                 t.background, with_alpha(t.textTitle, .70f), 7);
    c.fill_rect(STRETCH_BOX_X + 12, STRETCH_BOX_Y + ROW_HEIGHT + STRETCH_PAD + 2,
                STRETCH_BOX_W - 24, 1, with_alpha(t.textParam, .18f));

    const std::string title = "TIMESTRETCH";
    int ty = STRETCH_BOX_Y + STRETCH_PAD + TEXT_PADDING;
    c.draw_text(title, STRETCH_BOX_X + (STRETCH_BOX_W - static_cast<int>(title.size()) * CHAR_W) / 2,
                ty, t.textTitle, CHAR_SPACING, FONT_SCALE);
    ty += ROW_HEIGHT + STRETCH_GAP;

    auto on = [&](StretchCell cell) { return s.stretchCursor == cell; };

    for (const StretchLine& line : STRETCH_LINES) {
        if (line.label != nullptr) {
            const bool        isCell = (line.cell >= 0);
            const StretchCell cell   = static_cast<StretchCell>(std::max(line.cell, 0));
            const bool        cur    = isCell && on(cell);
            c.draw_text(line.label, STRETCH_LABEL_X, ty, cur ? cursor_mark_ink(t) : t.textParam,
                        CHAR_SPACING, FONT_SCALE);
            if (isCell) {
                draw_cursor_cell(c, stretch_value(s, cell, song_tempo), STRETCH_VALUE_X, ty, cur,
                                 t.textValue, t);
            } else {
                // The header's reading: the sample's tempo at this DURATION, the PITCH below counted in.
                const int bpm = s.source_bpm();
                c.draw_text(bpm > 0 ? pad3(bpm) : "---", STRETCH_VALUE_X, ty, t.textParam, CHAR_SPACING,
                            FONT_SCALE);
            }
        }
        ty += ROW_HEIGHT;
    }

    draw_cursor_cell(c, "PREVIEW", STRETCH_LABEL_X, ty, on(StretchCell::PREVIEW), t.textValue, t);
    draw_cursor_cell(c, "APPLY",   STRETCH_VALUE_X, ty, on(StretchCell::APPLY),   t.textValue, t);
}

}  // namespace pt::ui
