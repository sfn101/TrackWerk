#include "ui/modules/strip_views.h"

#include "mods/primitives/lfo-oscillator.h"
#include "songcore/effects.h"
#include "songcore/scales.h"
#include "songcore/timing.h"
#include "ui/helpers.h"
#include "ui/style.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace pt::ui {

using songcore::PHRASE_ROWS;
using songcore::TICS_PER_STEP;

int phrase_note_bars(const songcore::Phrase& phrase, NoteBar out[PHRASE_ROWS]) {
    const int rows = std::min<int>(PHRASE_ROWS, static_cast<int>(phrase.steps.size()));
    const int hop  = songcore::phrase_certain_hop_row(phrase);
    int count = 0, killAt = -1;
    bool open = false;
    const auto close = [&](int tic) {
        if (!open) return;
        NoteBar& bar = out[count - 1];
        bar.end = std::clamp(killAt >= 0 ? std::min(tic, killAt) : tic, bar.start, PHRASE_ROWS * TICS_PER_STEP);
        open = false;
    };
    for (int row = 0; row < rows; ++row) {
        const songcore::PhraseStep step = songcore::as_played(phrase.steps[static_cast<size_t>(row)]);
        const int start = row * TICS_PER_STEP, midi = songcore::note_to_midi(step.note);
        if (row == hop || midi >= 0 || songcore::note_is_off(step.note)) close(start);
        if (midi >= 0) {
            out[count++] = {row, start, start, midi};
            open   = true;
            killAt = -1;
        }
        // KIL's value is its delay in tics; the last slot wins, the first KIL to land ends the note.
        for (int slot = 3; slot >= 1; --slot)
            if (songcore::step_fx_type(step, slot) == songcore::FX_KILL) {
                const int at = start + (songcore::step_fx_value(step, slot) & 0xFF);
                killAt = killAt < 0 ? at : std::min(killAt, at);
                break;
            }
    }
    close(rows * TICS_PER_STEP);
    return count;
}

namespace {

void ground(Canvas& c, const StripFrame& f, const Theme& t) {
    if (!f.plain) style::picture_box(c, f.x, f.y, f.width, f.height, t);
}

void rule(Canvas& c, const StripFrame& f, const Theme& t) {
    c.fill_rect(f.left(), f.baseline() + 1, f.plot_width(), 1, with_alpha(t.textParam, .3f));
}

// Where PHRASE's overview has it: the right end of the strip's last line.
void readout(Canvas& c, const StripFrame& f, const Theme& t, const std::string& text) {
    if (f.plain) return;   // the screen below says it
    shaded_label(c, Canvas::clip_label(text, 140, style::SMALL), f.x + f.width - 150, f.y + f.height - 15, t.textValue,
                 t.background, style::SMALL);
}

// `count` equal columns with every other group of four shaded, as on PHRASE.
void columns(Canvas& c, const StripFrame& f, const Theme& t, int count, int w) {
    for (int i = 0; i < count; i += 4) {
        if ((i / 4) % 2 == 0)
            c.fill_rect(f.left() + i * w, f.top(), 4 * w, f.baseline() - f.top() + 2, with_alpha(t.rowEvery4th, .52f));
        c.fill_rect(f.left() + i * w, f.top(), 1, f.baseline() - f.top() + 2, with_alpha(t.textParam, .48f));
    }
}

void cursor_box(Canvas& c, const StripFrame& f, const Theme& t, int x, int w) {
    c.stroke_rect(x + 1, f.top(), std::max(3, w - 2), f.baseline() - f.top() + 3, t.rowCursor, w > 6 ? 2 : 1);
}

std::string signed_semis(int v) { return (v < 0 ? "-" : "+") + std::to_string(std::abs(v)); }

// A kit's notes and a slice's pick a sound, so TSP leaves them alone, as playback does.
bool tsp_moves(const songcore::Project& p, const songcore::PhraseStep& step) {
    int slice = -1;
    for (int slot = 1; slot <= 3; ++slot)
        if (songcore::step_fx_type(step, slot) == songcore::FX_SLI) slice = songcore::step_fx_value(step, slot);
    if (step.instrument < 0 || static_cast<size_t>(step.instrument) >= p.instruments.size()) return true;
    const songcore::Instrument& ins = p.instruments[static_cast<size_t>(step.instrument)];
    return ins.transposeEnabled && !songcore::note_selects_slice(ins, slice);
}

std::string key_name(int pc) {
    std::string name = songcore::NOTE_NAMES[songcore::scale_mod12(pc)];
    if (name.back() == '-') name.pop_back();
    return name;
}

}  // namespace

// ─── CHAIN: the chain's melody ───────────────────────────────────────────────────────────────────
void draw_chain_strip(Canvas& c, const StripFrame& f, const Theme& t, const songcore::Project& p, int chainId,
                      int cursorRow, const TrackPlayhead (&heads)[8]) {
    constexpr int rows = songcore::CHAIN_ROWS, rowTics = PHRASE_ROWS * TICS_PER_STEP;
    ground(c, f, t);
    if (chainId < 0 || static_cast<size_t>(chainId) >= p.chains.size()) return;
    const songcore::Chain& chain = p.chains[static_cast<size_t>(chainId)];
    const int w = f.plot_width() / rows;
    columns(c, f, t, rows, w);
    rule(c, f, t);

    NoteBar bars[rows][PHRASE_ROWS];
    int counts[rows] = {};
    int low = 255, high = -1;
    for (int row = 0; row < rows; ++row) {
        const int ref = songcore::chain_phrase_ref(chain, row);
        if (ref < 0 || static_cast<size_t>(ref) >= p.phrases.size()) continue;
        const songcore::Phrase& phrase = p.phrases[static_cast<size_t>(ref)];
        const int shift = songcore::chain_transpose_semitones(chain, row);
        const int hop   = songcore::phrase_certain_hop_row(phrase);
        NoteBar found[PHRASE_ROWS];
        const int n = phrase_note_bars(phrase, found);
        for (int i = 0; i < n; ++i) {
            NoteBar bar = found[i];
            if (hop >= 0 && bar.step >= hop) continue;   // never reached
            const songcore::PhraseStep step = songcore::as_played(phrase.steps[static_cast<size_t>(bar.step)]);
            if (tsp_moves(p, step)) bar.midi += shift;
            low  = std::min(low, bar.midi);
            high = std::max(high, bar.midi);
            bars[row][counts[row]++] = bar;
        }
    }
    const int range = std::max(12, high - low), bottom = range == 12 ? (low + high) / 2 - 6 : low;
    const int plot = f.baseline() - f.top();
    for (int row = 0; row < rows; ++row) {
        const int x = f.left() + row * w;
        for (int i = 0; i < counts[row]; ++i) {
            const NoteBar& bar = bars[row][i];
            const int x0 = x + bar.start * w / rowTics, x1 = x + bar.end * w / rowTics;
            const int y  = f.baseline() - 3 - std::clamp(bar.midi - bottom, 0, range) * (plot - 8) / range;
            c.fill_rect(x0, y, std::max(1, x1 - x0), 2, row == cursorRow ? t.vizWave : with_alpha(t.vizWave, .7f));
        }
    }
    for (const TrackPlayhead& head : heads)
        if (head.chainId == chainId && head.chainRow >= 0 && head.chainRow < rows)
            c.fill_rect(f.left() + head.chainRow * w + std::clamp(head.step, 0, PHRASE_ROWS - 1) * w / PHRASE_ROWS,
                        f.top(), 2, plot + 1, t.textPlayhead);

    const int cursor = std::clamp(cursorRow, 0, rows - 1);
    cursor_box(c, f, t, f.left() + cursor * w, w);
    const int ref = songcore::chain_phrase_ref(chain, cursor);
    readout(c, f, t, "CHAIN  " + hex1(cursor) + "  " +
                     (ref < 0 ? "--" : hex2(ref) + " " + signed_semis(songcore::chain_transpose_semitones(chain, cursor))));
}

// The phrase of one chain row, its notes moved as the row plays them.
songcore::Phrase chain_row_phrase(const songcore::Project& p, const songcore::Chain& chain, int row) {
    const int ref = songcore::chain_phrase_ref(chain, row);
    if (ref < 0 || static_cast<size_t>(ref) >= p.phrases.size()) return {};
    songcore::Phrase phrase = p.phrases[static_cast<size_t>(ref)];
    const int shift = songcore::chain_transpose_semitones(chain, row);
    for (songcore::PhraseStep& step : phrase.steps)
        if (const int midi = songcore::note_to_midi(step.note); shift && midi >= 0 && tsp_moves(p, songcore::as_played(step)))
            step.note = songcore::note_from_midi(std::clamp(midi + shift, 0, 127));
    return phrase;
}

// ─── SONG: the map ───────────────────────────────────────────────────────────────────────────────
void draw_song_strip(Canvas& c, const StripFrame& f, const Theme& t, const songcore::Project& p, int cursorRow,
                     int cursorTrack, const TrackPlayhead (&heads)[8]) {
    ground(c, f, t);
    const int tracks = std::min<int>(16, static_cast<int>(p.tracks.size()));
    if (tracks <= 0) return;
    const auto filled = [&](int track, int row) {
        const auto& refs = p.tracks[static_cast<size_t>(track)].chainRefs;
        return row >= 0 && static_cast<size_t>(row) < refs.size() && refs[static_cast<size_t>(row)] >= 0;
    };
    const auto rowUsed = [&](int row) {
        for (int track = 0; track < tracks; ++track) if (filled(track, row)) return true;
        return false;
    };
    // The map ends at the last row in use (or the cursor's); a short song keeps sixteen columns.
    int rows = 0;
    for (int track = 0; track < tracks; ++track)
        for (int row = std::min<int>(256, static_cast<int>(p.tracks[static_cast<size_t>(track)].chainRefs.size())); row > rows; --row)
            if (filled(track, row - 1)) { rows = row; break; }
    const int cursor = std::clamp(cursorRow, 0, 255);
    rows = std::max({rows, cursor + 1, 16});

    const int width = f.plot_width(), plot = f.baseline() - f.top() + 1;
    const int lane = std::max(1, plot / tracks);
    const auto at = [&](int row) { return f.left() + row * width / rows; };

    // A part is a run of rows in use; every other one is shaded.
    for (int row = 0, part = 0; row < rows;) {
        if (!rowUsed(row)) { ++row; continue; }
        const int first = row;
        while (row < rows && rowUsed(row)) ++row;
        if (part++ % 2 == 0)
            c.fill_rect(at(first), f.top(), at(row) - at(first), plot, with_alpha(t.rowEvery4th, .52f));
        c.fill_rect(at(first), f.top(), 1, plot, with_alpha(t.textParam, .6f));
    }
    for (int track = 0; track < tracks; ++track) {
        const int y = f.top() + track * lane;
        const Argb ink = track == cursorTrack ? t.vizWave : with_alpha(t.vizWave, .6f);
        for (int row = 0; row < rows;) {
            if (!filled(track, row)) { ++row; continue; }
            const int first = row;
            while (row < rows && filled(track, row)) ++row;
            c.fill_rect(at(first), y, std::max(1, at(row) - at(first)), std::max(1, lane - 1), ink);
        }
    }
    rule(c, f, t);
    for (int track = 0; track < std::min(tracks, 8); ++track)
        if (heads[track].songRow >= 0 && heads[track].songRow < rows)
            c.fill_rect(at(heads[track].songRow), f.top() + track * lane,
                        std::max(2, at(heads[track].songRow + 1) - at(heads[track].songRow)), std::max(1, lane - 1),
                        t.textPlayhead);
    cursor_box(c, f, t, at(cursor) - 1, at(cursor + 1) - at(cursor) + 2);
    readout(c, f, t, "SONG  " + hex2(cursor) + "  T" + std::to_string(std::clamp(cursorTrack, 0, tracks - 1) + 1));
}

// ─── INSTRUMENT: the sample ──────────────────────────────────────────────────────────────────────
void draw_sample_strip(Canvas& c, const StripFrame& f, const Theme& t, const SampleStripState& s) {
    ground(c, f, t);
    const int cols = static_cast<int>(s.wave.size() / 2), width = f.plot_width(), plot = f.baseline() - f.top();
    if (cols <= 0 || s.frames <= 0) {
        rule(c, f, t);
        readout(c, f, t, "NO SAMPLE");
        return;
    }
    const auto at = [&](int value) { return f.left() + std::clamp(value, 0, 255) * (width - 1) / 255; };
    const int start = at(s.instrument.sampleStart), end = at(s.instrument.sampleEnd);
    const int mid = f.top() + plot / 2, half = plot / 2;
    for (int i = 0; i < cols; ++i) {
        const float lo = std::clamp(s.wave[static_cast<size_t>(i) * 2], -1.f, 1.f);
        const float hi = std::clamp(s.wave[static_cast<size_t>(i) * 2 + 1], -1.f, 1.f);
        const int x0 = f.left() + i * width / cols, x1 = f.left() + (i + 1) * width / cols;
        const int y0 = mid - static_cast<int>(hi * half), y1 = mid - static_cast<int>(lo * half);
        c.fill_rect(x0, y0, x1 - x0, std::max(1, y1 - y0 + 1),
                    x0 >= start && x0 <= end ? t.vizWave : with_alpha(t.vizWave, .3f));
    }
    for (const int64_t marker : s.instrument.sliceMarkers)
        if (marker >= 0 && marker < s.frames)
            c.fill_rect(f.left() + static_cast<int>(marker * (width - 1) / s.frames), f.top(), 1, plot + 1,
                        with_alpha(t.textParam, .8f));
    if (s.instrument.loopMode != "off") {
        const int from = at(s.instrument.loopStart), to = at(s.instrument.loopEnd);
        c.fill_rect(from, f.top() - 1, std::max(2, to - from + 1), 2, t.textValue);
        c.fill_rect(from, f.top(), 1, plot + 1, t.textValue);
        c.fill_rect(to, f.top(), 1, plot + 1, t.textValue);
    }
    c.fill_rect(start, f.top() - 2, 2, plot + 4, t.textTitle);
    c.fill_rect(end - 1, f.top() - 2, 2, plot + 4, t.textTitle);
    if (s.position >= 0.f && s.position <= 1.f)
        c.fill_rect(f.left() + static_cast<int>(s.position * (width - 1)), f.top(), 2, plot + 1, t.textPlayhead);
    const size_t slices = s.instrument.sliceMarkers.size();
    readout(c, f, t, "SAMPLE  " + hex2(s.instrument.sampleStart & 0xFF) + "-" + hex2(s.instrument.sampleEnd & 0xFF) +
                     (slices ? "  " + std::to_string(slices) + " SL" : ""));
}

// ─── MODS: the slot's curve ──────────────────────────────────────────────────────────────────────
void draw_mod_strip(Canvas& c, const StripFrame& f, const Theme& t, const songcore::ModSlot& slot, int slotIndex,
                    const ModDot& dot) {
    using songcore::ModType;
    ground(c, f, t);
    const int left = f.left(), width = f.plot_width() - 6, base = f.baseline(), plot = base - f.top();
    const float depth = std::clamp(slot.amount, 0, 255) / 255.f;
    rule(c, f, t);
    std::string label = "MOD " + std::to_string(slotIndex + 1) + "  " + songcore::mod_type_display_name(slot.type);
    const auto mark = [&](int x, int y) {
        c.fill_rect(x - 3, y - 3, 7, 7, t.background);
        c.fill_rect(x - 2, y - 2, 5, 5, t.textPlayhead);
    };

    if (slot.type == ModType::LFO) {
        // One cycle. RND and DRNK roll as they play: a fixed picture of steps stands for them.
        static constexpr float STEPS[8] = {.2f, -.6f, .8f, -.1f, .5f, -.9f, .3f, -.4f};
        constexpr float TURN = 6.2831853f;
        const int mid = f.top() + plot / 2;
        const auto level = [&](float v) { return mid - static_cast<int>(std::lround(v * depth * (plot / 2))); };
        c.fill_rect(left, mid, width, 1, with_alpha(t.textParam, .3f));
        const bool rolls = slot.oscShape >= 8;
        int lastY = 0;
        for (int i = 0; i <= width / 4; ++i) {
            const float at = std::min(.9999f, i * 4.f / width);
            const int y = level(rolls ? STEPS[static_cast<int>(at * 8)] : lfoShape(at * TURN, slot.oscShape));
            if (i) c.line(left + i * 4 - 4, lastY, left + i * 4, y, t.vizWave);
            lastY = y;
        }
        if (dot.stage == 1)
            mark(left + static_cast<int>(std::clamp(dot.progress, 0.f, 1.f) * width), level(std::clamp(dot.value, -1.f, 1.f)));
        const int tenths = static_cast<int>(std::lround((std::clamp(slot.lfoFreq, 0, 255) + 1) * 200.f / 256.f));
        label += "  " + std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + "HZ";
    } else if (slot.type == ModType::AHD || slot.type == ModType::DRUM || slot.type == ModType::ADSR ||
               slot.type == ModType::TRIG) {
        // Points between the engine's stages, in tics. SUS lasts as long as the note: a quarter of the width.
        const bool ahd = slot.type == ModType::AHD || slot.type == ModType::DRUM;
        const float sus = std::clamp(slot.sustain, 0, 255) / 255.f;
        const int   tics[4]   = {slot.attack, ahd ? slot.hold : slot.decay, ahd ? slot.decay : 0, ahd ? 0 : slot.release};
        const float levels[5] = {0.f, 1.f, ahd ? 1.f : sus, ahd ? 0.f : sus, 0.f};
        int total = 0;
        for (int v : tics) total += std::clamp(v, 0, 255);
        const int held = ahd ? 0 : width / 4, spread = width - held;
        int xs[5] = {left};
        for (int i = 0, sum = 0; i < 4; ++i) {
            sum += std::clamp(tics[i], 0, 255);
            xs[i + 1] = left + (total ? sum * spread / total : 0) + (i >= 2 ? held : 0);
        }
        const auto level = [&](float v) { return base - static_cast<int>(std::lround(v * depth * (plot - 3))); };
        for (int i = 0; i < 4; ++i) {
            c.line(xs[i], level(levels[i]), xs[i + 1], level(levels[i + 1]), t.vizWave);
            c.line(xs[i], level(levels[i]) + 1, xs[i + 1], level(levels[i + 1]) + 1, with_alpha(t.vizWave, .5f));
            if (i && xs[i] > left) c.fill_rect(xs[i], f.top(), 1, plot + 1, with_alpha(t.textParam, .35f));
        }
        if (dot.stage >= 1 && dot.stage <= (ahd ? 3 : 4)) {
            const int i = dot.stage - 1;
            const float along = !ahd && dot.stage == 3 ? .5f : std::clamp(dot.progress, 0.f, 1.f);
            mark(xs[i] + static_cast<int>(along * (xs[i + 1] - xs[i])), level(std::clamp(dot.value, 0.f, 1.f)));
        }
    } else if (slot.type == ModType::SCALAR) {
        c.fill_rect(left, base - static_cast<int>(depth * (plot - 3)), width, 2, t.vizWave);
    }
    readout(c, f, t, label);
}

// ─── TABLE: the columns as graphs ────────────────────────────────────────────────────────────────
void draw_table_strip(Canvas& c, const StripFrame& f, const TableState& s, const Theme& t) {
    ground(c, f, t);
    const int rows = std::min<int>(16, static_cast<int>(s.table.rows.size()));
    const int w = f.plot_width() / 16, plot = f.baseline() - f.top(), mid = f.top() + plot / 2;
    columns(c, f, t, 16, w);
    rule(c, f, t);
    c.fill_rect(f.left(), mid, 16 * w, 1, with_alpha(t.textParam, .3f));

    // The FX column under the cursor; FX1 while it is elsewhere.
    const int slot = s.cursorColumn >= 3 ? std::min(3, (s.cursorColumn - 3) / 2 + 1) : 1;
    int span = 12;
    for (int i = 0; i < rows; ++i)
        span = std::max(span, std::abs(songcore::byte_to_signed_semitones(s.table.rows[static_cast<size_t>(i)].transpose)));
    int lastX = 0, lastY = 0;
    for (int i = 0; i < rows; ++i) {
        const songcore::TableRow& row = s.table.rows[static_cast<size_t>(i)];
        const int x = f.left() + i * w, centre = x + w / 2;
        if (row.volume >= 0) {
            const int h = std::max(1, std::clamp(row.volume, 0, 255) * plot / 255);
            c.fill_rect(x + 4, f.baseline() - h + 1, w - 8, h, with_alpha(t.vizWave, .45f));
        }
        const int y = mid - songcore::byte_to_signed_semitones(row.transpose) * (plot / 2 - 1) / span;
        if (i) c.line(lastX, lastY, centre, y, with_alpha(t.textValue, .6f));
        c.fill_rect(centre - 2, y - 1, 5, 3, t.textValue);
        lastX = centre;
        lastY = y;
        const int type = slot == 1 ? row.fx1Type : slot == 2 ? row.fx2Type : row.fx3Type;
        if (type != songcore::FX_NONE) {
            const int  value = slot == 1 ? row.fx1Value : slot == 2 ? row.fx2Value : row.fx3Value;
            const bool off   = slot == 1 ? row.fx1Off : slot == 2 ? row.fx2Off : row.fx3Off;
            const int  h     = std::clamp(value, 0, 255) * (plot - 2) / 255;
            c.fill_rect(x + 2, f.baseline() - h - 1, w - 4, 2, with_alpha(t.textTitle, off ? .35f : 1.f));
        }
    }
    for (int l = 0; l < TABLE_LANES; ++l)
        if (s.playbackRows[l] >= 0 && s.playbackRows[l] < 16)
            c.fill_rect(f.left() + s.playbackRows[l] * w + 2 + l * (w - 4) / TABLE_LANES, f.top(),
                        (w - 4) / TABLE_LANES - 1, 3, t.textPlayhead);
    const int cursor = std::clamp(s.cursorRow, 0, 15);
    cursor_box(c, f, t, f.left() + cursor * w, w);
    if (cursor >= rows) return;
    const songcore::TableRow& row = s.table.rows[static_cast<size_t>(cursor)];
    readout(c, f, t, hex1(cursor) + "  " + signed_semis(songcore::byte_to_signed_semitones(row.transpose)) + "  V" +
                     (row.volume < 0 ? "--" : hex2(row.volume & 0xFF)) + "  FX" + std::to_string(slot));
}

// ─── SCALE: the keyboard ─────────────────────────────────────────────────────────────────────────
void draw_scale_strip(Canvas& c, const StripFrame& f, const ScaleState& s, const Theme& t) {
    ground(c, f, t);
    constexpr int KEY_W = 26, BLACK_W = 16;
    static constexpr int WHITE[7] = {0, 2, 4, 5, 7, 9, 11};
    static constexpr int BLACK[5][2] = {{1, 1}, {3, 2}, {6, 4}, {8, 5}, {10, 6}};   // {note, white keys to its left}
    const int left = f.left() + (f.plot_width() - 7 * KEY_W) / 2, top = f.top(), h = f.baseline() - top + 2;
    const int degree = scale_row_degree(s.cursorRow);
    const int picked = degree < 0 ? -1 : songcore::scale_mod12(s.key + degree);
    const auto key = [&](int note, int x, int w, int height, bool black) {
        const bool in = songcore::scale_contains(s.scale, s.key, note);
        if (black) c.fill_rect(x - 1, top, w + 2, height + 1, t.background);
        c.fill_rect(x, top, w, height, in ? with_alpha(t.vizWave, black ? 1.f : .72f)
                                          : with_alpha(t.textParam, black ? .4f : .16f));
        if (note == songcore::scale_mod12(s.key))   // the root
            c.fill_rect(x + 2, top + height - 5, w - 4, 3, t.textTitle);
        if (s.soundingMask & (1u << note)) c.fill_rect(x + w / 2 - 2, top + height - 11, 5, 4, t.textPlayhead);
        if (note == picked) c.stroke_rect(x, top, w, height, t.rowCursor, 2);
    };
    for (int i = 0; i < 7; ++i) key(WHITE[i], left + i * KEY_W, KEY_W - 1, h, false);
    for (const auto& b : BLACK) key(b[0], left + b[1] * KEY_W - BLACK_W / 2, BLACK_W, h * 3 / 5, true);
    readout(c, f, t, "KEY " + key_name(s.key) + (picked < 0 ? "" : "  " + key_name(picked) +
                     (songcore::scale_contains(s.scale, s.key, picked) ? " ON" : " OFF")));
}

}  // namespace pt::ui
