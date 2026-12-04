#include "ui/modules/song_editor.h"

#include "ui/helpers.h"
#include <cmath>

namespace pt::ui {

using songcore::Track;

namespace {

// Columns of the project name in the title; "SONG: " is extra.
constexpr int TITLE_MAX_CHARS = 20;

}  // namespace

void SongEditorModule::draw(Canvas& c, int x, int y, const SongEditorState& s) const {
    const Theme& t = s.theme;

    c.surface_rect(x, y, WIDTH, HEIGHT, t.background);
    c.panel_rect(x, y, WIDTH, ROW_HEIGHT + 3, t.rowEvery4th,
                 with_alpha(t.textParam, .18f), 4);

    // 56 px per track: a marker column ahead of each cell. The step gutter takes the same pitch.
    constexpr int TRACK_PITCH = 30 + 26;
    int       colX  = x + 10;
    const int stepX = colX; colX += TRACK_PITCH;
    int       trackColumns[8];
    for (int i = 0; i < 8; ++i) { trackColumns[i] = colX; colX += TRACK_PITCH; }

    int rowY = y + TEXT_PADDING;
    // The title carries the transport mode — LIVE changes what START does. Both words are four glyphs.
    // 10: the CHAIN MAP prototype: SONG's grid with a bank per column and a number per row.
    const bool chainMap = proto_bank_mode() >= 10;
    const bool flavour  = proto_bank_mode() == 11;
    c.draw_text(chainMap ? std::string(flavour ? "CHAIN MAP  " + hex1(s.cursorTrack - 1) + hex2(s.cursorRow & 0xFF) : "CHAIN MAP") : std::string(s.liveMode ? "LIVE: " : "SONG: ") +
                    Canvas::clip_text(s.project.name, TITLE_MAX_CHARS),
                x + 10, rowY, t.textTitle, CHAR_SPACING, FONT_SCALE);

    // `cursorTrack` is 1-based, so it is the header's column index.
    rowY = y + ROW_HEIGHT + 14 + TEXT_PADDING;
    for (int trackId = 0; trackId < 8; ++trackId) {
        c.draw_text(std::to_string(chainMap ? trackId : trackId + 1), trackColumns[trackId], rowY,
                    header_color(s.cursorTrack, trackId + 1, trackId + 1, t), CHAR_SPACING,
                    FONT_SCALE);
        if (flavour) {
            // How full each bank is: a short meter under its number (full width = 256 chains in use).
            int used = 0;
            for (int k = 0; k < 256; ++k)
                for (int r : s.project.chains[static_cast<size_t>((trackId << 8) | k)].phraseRefs) if (r >= 0) { ++used; break; }
            const int mx = trackColumns[trackId] - 4, mw = 2 * CHAR_W + 6;
            c.fill_rect(mx, rowY + 17, mw, 3, with_alpha(t.textEmpty, .35f));
            if (used) c.fill_rect(mx, rowY + 17, std::max(2, mw * used / 256), 3, t.textParam);
        }
    }

    for (int rowIndex = 0; rowIndex < VISIBLE_ROWS; ++rowIndex) {
        draw_row(c, x, y, rowIndex, s.scrollPosition + rowIndex, s, stepX, trackColumns);
    }
    // The rows scroll smoothly between two positions (shell/app.cpp).
    c.mark_scroll(1, x, y + ROW_HEIGHT + 14 + ROW_HEIGHT, WIDTH, VISIBLE_ROWS * ROW_HEIGHT,
                  s.scrollPosition * ROW_HEIGHT);
}

void SongEditorModule::draw_row(Canvas& c, int x, int y, int row_index, int absolute_row,
                                const SongEditorState& s, int stepX,
                                const int* trackColumns) const {
    const Theme& t = s.theme;

    const int dataRowY = y + ROW_HEIGHT + 14 + ROW_HEIGHT + (row_index * ROW_HEIGHT);

    // The map marks every sixteenth number (x0), where SONG marks every fourth row.
    c.fill_rect(x, dataRowY, WIDTH, ROW_HEIGHT,
                proto_bank_mode() == 11 ? ((absolute_row & 15) == 0 ? t.rowEvery4th : t.background) : row_bg_color(absolute_row, t));

    const int textY = dataRowY + TEXT_PADDING;

    // Left to right: RowCells joins a selected run across the gutters only in layout order.
    RowCells cells(c, textY, t);

    // Column 0 is a gutter the cursor cannot reach; its number still lights on the cursor row.
    c.draw_text(hex2(absolute_row), stepX, textY,
                (absolute_row == s.cursorRow) ? cursor_mark_ink(t)
                : (absolute_row % 4 == 0)     ? t.textParam
                                              : t.textEmpty,
                CHAR_SPACING, FONT_SCALE);

    for (int trackId = 0; trackId < 8; ++trackId) {
        const Track& track = s.project.tracks[static_cast<size_t>(trackId)];
        // chainRefs grows on demand; a row past its end is empty.
        const int chainId = (absolute_row < static_cast<int>(track.chainRefs.size()))
                                ? track.chainRefs[static_cast<size_t>(absolute_row)]
                                : -1;

        const bool isCursor   = (absolute_row == s.cursorRow) && (trackId == s.cursorTrack - 1);
        const bool isSelected = s.selectionMode && s.isCellSelected(absolute_row, trackId + 1);

        // A track making no sound draws dim, so SOLO dims the other seven for free.
        const Argb value_color = track_audible(s.project, trackId) ? t.textValue : t.textEmpty;

        if (proto_bank_mode() >= 10) {
            // Column = bank, row = the last two digits. Lit: holds a phrase. Hollow: empty but placed on
            // SONG. Dark: free. The cursor cell is lit or hollow like the rest.
            const int id = (trackId << 8) | (absolute_row & 0xFF);
            const int cx = trackColumns[trackId], bx = cx - CHAR_W;
            const int chipX = cx - 5, chipW = 2 * CHAR_W + 8;   // two digits: the chip hugs them
            bool filled = false, placed = false;
            for (int r : s.project.chains[static_cast<size_t>(id)].phraseRefs) if (r >= 0) { filled = true; break; }
            for (const Track& tr : s.project.tracks)
                for (int ref : tr.chainRefs) if (ref == id) { placed = true; break; }
            if (filled) {
                // 11: a plain tile, no stripe: the map's cells read as things in a store, not song cells.
                if (proto_bank_mode() == 11) c.fill_rect(chipX, dataRowY + 2, chipW, ROW_HEIGHT - 4, with_alpha(ref_color(t, id), .28f));
                else draw_ref_chip(c, chipX, dataRowY + 2, chipW, ROW_HEIGHT - 4, ref_color(t, id));
            }
            else if (placed) c.stroke_rect(chipX, dataRowY + 2, chipW, ROW_HEIGHT - 4, with_alpha(t.textEmpty, .9f));
            // The column names the bank, so a cell shows two digits; a free cell only a faint dot.
            if (filled || placed || isCursor)
                cells.cell(hex2(id & 0xFF), cx, isCursor, isSelected, false, filled ? t.textValue : t.textEmpty);
            else
                c.fill_rect(cx + CHAR_W - 2, dataRowY + ROW_HEIGHT / 2 - 1, 3, 3, with_alpha(t.textEmpty, .55f));
            continue;
        }
        if (proto_bank_mode() >= 8) {
            const int  bank  = chainId >= 0 ? chainId >> 8 : 0;
            const int  cx    = trackColumns[trackId], bx = cx - CHAR_W;
            const int  chipX = bx - 3, chipW = 3 * CHAR_W + 1;
            const bool plays = s.playheads[trackId].songRow == absolute_row;
            // 9: a chain with no phrase in it is hollow: an outline, its number dim. Lit = holds music.
            bool blank = false;
            if (proto_bank_mode() == 9 && chainId >= 0 && chainId < static_cast<int>(s.project.chains.size())) {
                blank = true;
                for (int r : s.project.chains[static_cast<size_t>(chainId)].phraseRefs) if (r >= 0) { blank = false; break; }
            }
            if (chainId >= 0 && !blank) draw_ref_chip(c, chipX, dataRowY + 2, chipW, ROW_HEIGHT - 4, ref_color(t, chainId));
            if (blank) c.stroke_rect(chipX, dataRowY + 2, chipW, ROW_HEIGHT - 4, with_alpha(t.textEmpty, .9f));
            if (isCursor) c.fill_rect(bx - CHAR_SPACING, dataRowY, CHAR_W, ROW_HEIGHT, t.rowCursor);
            cells.cell(chainId == -1 ? "--" : hex2(chainId & 0xFF), cx, isCursor, isSelected, chainId == -1,
                       blank ? t.textEmpty : value_color);
            // The bank: a size smaller than the number, in a quiet tint of the title colour.
            if (chainId >= 0)   // bank 0 shows its 0 too: every id reads as three digits
                c.draw_label(hex1(bank), bx + 3, textY - 1, isCursor ? cursor_cell_ink(t) : mix_rgb(t.textTitle, t.background, 30), 18);
            if (plays) {
                // A bar under the cell that breathes (about 1.2 s a cycle), and a small steady triangle at its left.
                const float ph = static_cast<float>(s.blinkPhaseMs % 1200) / 1200.0f;
                const float a  = 0.30f + 0.70f * (0.5f + 0.5f * std::cos(6.2831853f * ph));
                c.fill_rect(chipX, dataRowY + ROW_HEIGHT - 4, chipW, 3, with_alpha(t.textPlayhead, a));
                const int tx = chipX + 3, cy = dataRowY + ROW_HEIGHT / 2 - 1;
                for (int i = 0; i < 6; ++i) c.fill_rect(tx + i, cy - (5 - i), 1, 2 * (5 - i) + 1, with_alpha(t.textPlayhead, a));
            }
            continue;
        }
        if (proto_bank_mode() >= 6) {
            // Every filled cell wears the same chip over slot + number, so the edges line up down a column.
            const int  bank   = chainId >= 0 ? chainId >> 8 : 0;
            const int  cx     = trackColumns[trackId], bx = cx - CHAR_W;
            const int  chipX  = bx - 3, chipW = 3 * CHAR_W + 1;
            const bool plays  = s.playheads[trackId].songRow == absolute_row;
            // 9: a chain with no phrase in it is hollow: an outline, its number dim. Lit = holds music.
            bool blank = false;
            if (proto_bank_mode() == 9 && chainId >= 0 && chainId < static_cast<int>(s.project.chains.size())) {
                blank = true;
                for (int r : s.project.chains[static_cast<size_t>(chainId)].phraseRefs) if (r >= 0) { blank = false; break; }
            }
            if (chainId >= 0 && !blank) draw_ref_chip(c, chipX, dataRowY + 2, chipW, ROW_HEIGHT - 4, ref_color(t, chainId));
            if (blank) c.stroke_rect(chipX, dataRowY + 2, chipW, ROW_HEIGHT - 4, with_alpha(t.textEmpty, .9f));
            if (isCursor) c.fill_rect(bx - CHAR_SPACING, dataRowY, CHAR_W, ROW_HEIGHT, t.rowCursor);
            cells.cell(chainId == -1 ? "--" : hex2(chainId & 0xFF), cx, isCursor, isSelected, chainId == -1,
                       blank ? t.textEmpty : value_color);
            if (bank)
                c.draw_text(hex1(bank), bx, textY, isCursor ? cursor_cell_ink(t) : mix_rgb(t.textParam, t.background, 40),
                            CHAR_SPACING, FONT_SCALE);
            // The playhead: a bar under the playing cell, in no one's slot.
            if (plays) c.fill_rect(chipX, dataRowY + ROW_HEIGHT - 4, chipW, 3, t.textPlayhead);
            continue;
        }
        if (proto_slot()) {
            const int  bank   = chainId >= 0 ? chainId >> 8 : 0;
            const int  cx     = trackColumns[trackId], bx = cx - CHAR_W;
            const bool marker = s.playheads[trackId].songRow == absolute_row;
            if (chainId >= 0)
                draw_ref_chip(c, (bank ? bx : cx) - 5, dataRowY + 2, (bank ? 3 : 2) * CHAR_W + 8, ROW_HEIGHT - 4,
                              ref_color(t, chainId));
            if (isCursor && bank)
                c.fill_rect(bx - CHAR_SPACING, dataRowY, CHAR_W, ROW_HEIGHT, t.rowCursor);
            cells.cell(chainId == -1 ? "--" : hex2(chainId & 0xFF), cx, isCursor, isSelected, chainId == -1, value_color);
            if (bank && !marker)
                c.draw_text(hex1(bank), bx, textY, isCursor ? cursor_cell_ink(t) : t.textParam, CHAR_SPACING, FONT_SCALE);
            if (marker) draw_playhead(c, bx, textY, t);
            continue;
        }
        // Each chain number keeps its own colour, so a repeat of the same chain reads at a glance.
        if (chainId >= 0)
            draw_ref_chip(c, trackColumns[trackId] - 5, dataRowY + 2, proto_chars() * CHAR_W + 8, ROW_HEIGHT - 4,
                          ref_color(t, chainId));
        const Argb ink = chainId >= 0 && track_audible(s.project, trackId) ? proto_ref_ink(chainId, value_color) : value_color;
        cells.cell(chainId == -1 ? std::string(proto_three() ? "---" : "--") : proto_ref_text(chainId),
                   trackColumns[trackId], isCursor, isSelected, /*is_empty=*/chainId == -1, ink);
        proto_bank_mark(c, t, chainId, trackColumns[trackId], textY, isCursor ? cursor_cell_ink(t) : ink);

        // This track's marker; a stopped track answers −1. ⚠️ One glyph chosen before drawing —
        // `draw_text` does not erase. A LAUNCH draws on the row it will jump to; a STOP where the
        // channel is now.
        const int  markerX     = trackColumns[trackId] - CHAR_W;
        const bool playingHere = s.playheads[trackId].songRow == absolute_row;
        const LiveQueue& q     = s.liveQueue[trackId];
        const bool queueLit    = s.liveMode && q.pending() && blink_on(s.blinkPhaseMs, q.immediate);

        if (queueLit && q.stop && playingHere)
            c.draw_text("_", markerX, textY, t.textPlayhead, CHAR_SPACING, FONT_SCALE);
        else if (playingHere || (queueLit && !q.stop && q.row == absolute_row))
            draw_playhead(c, markerX, textY, t);
    }
}

CursorContext SongEditorModule::cursor_context(const SongEditorState& s) const {
    if (s.cursorTrack < 1 || s.cursorTrack > 8) return cc::none();

    const Track& track = s.project.tracks[static_cast<size_t>(s.cursorTrack - 1)];
    const int    chainRef = (s.cursorRow < static_cast<int>(track.chainRefs.size()))
                                ? track.chainRefs[static_cast<size_t>(s.cursorRow)]
                                : -1;
    return cc::chain_ref(chainRef, /*can_create=*/true);
}

SongInputResult SongEditorModule::handle_input(songcore::Project& project, int cursor_row,
                                               int cursor_track, const InputAction& action) const {
    SongInputResult r;

    const int trackIndex = cursor_track - 1;
    if (trackIndex < 0 || trackIndex >= static_cast<int>(project.tracks.size())) return r;

    Track& track = project.tracks[static_cast<size_t>(trackIndex)];

    // The list grows only to the row written; the rows before it stay the empties they were.
    const auto grow_to_cursor = [&] {
        while (static_cast<int>(track.chainRefs.size()) <= cursor_row) track.chainRefs.push_back(-1);
    };

    // Past the end reads as empty.
    const auto ref_at_cursor = [&] {
        return cursor_row < static_cast<int>(track.chainRefs.size())
                   ? track.chainRefs[static_cast<size_t>(cursor_row)]
                   : -1;
    };
    const int before = ref_at_cursor();

    switch (action.type) {
        case ActionType::SET_VALUE:
            grow_to_cursor();
            track.chainRefs[static_cast<size_t>(cursor_row)] = action.value;
            r.hasChain        = true;
            r.lastEditedChain = action.value;
            break;

        case ActionType::DELETE:
            // Only touches a row the list has.
            if (cursor_row < static_cast<int>(track.chainRefs.size()))
                track.chainRefs[static_cast<size_t>(cursor_row)] = -1;
            break;

        case ActionType::INSERT_DEFAULT:
            grow_to_cursor();
            track.chainRefs[static_cast<size_t>(cursor_row)] = 0;
            r.hasChain        = true;
            r.lastEditedChain = 0;
            break;

        default:
            break;
    }

    // ⚠️ `modified` compares before and after: A+B on an empty ref writes −1 over −1, and counting
    // that is a phantom unsaved-work prompt.
    r.modified = (ref_at_cursor() != before);
    return r;
}

}  // namespace pt::ui
