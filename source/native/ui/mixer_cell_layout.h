#pragma once

// The MIXER's cells — the cursor is (row, column) over a grid that is not rectangular:
//   row 0: columns 0..7 track volumes, 8 master volume
//   row 1: 0 REV return, 1 DEL return, 8 master EQ slot
//   row 2: 8 OTT|DUST depth        row 3: 8 LIM pre-gain
//   rows 4, 5: columns 0..7, a track's two effect slots (new looks only: drawn under its fader)
// Everything switches on `mixer_cell_at`, with no `default`, so a new cell warns at every switch.

namespace pt::ui {

enum class MixerCell {
    NONE,         // between cells: unreachable by the D-pad, but a pair carried in can land here
    TRACK_VOL,    // the column is the track
    MASTER_VOL,
    REV_WET,
    DLY_WET,
    MASTER_EQ,
    MASTER_FX,    // OTT or DUST depth, whichever the project has switched on
    LIMITER,
    TRACK_SLOT,   // the column is the track, the row - 4 the slot
};

inline constexpr int MIXER_SLOT_ROW = 4;

inline MixerCell mixer_cell_at(int row, int column) {
    if (column < 0 || column > 8) return MixerCell::NONE;
    switch (row) {
        case 0:  return column < 8 ? MixerCell::TRACK_VOL : MixerCell::MASTER_VOL;
        case 1:  return column == 0   ? MixerCell::REV_WET
                      : column == 1   ? MixerCell::DLY_WET
                      : column == 8   ? MixerCell::MASTER_EQ
                                      : MixerCell::NONE;
        case 2:  return column == 8 ? MixerCell::MASTER_FX : MixerCell::NONE;
        case 3:  return column == 8 ? MixerCell::LIMITER : MixerCell::NONE;
        case MIXER_SLOT_ROW:
        case MIXER_SLOT_ROW + 1: return column < 8 ? MixerCell::TRACK_SLOT : MixerCell::NONE;
        default: return MixerCell::NONE;
    }
}

// Writing one of the two ints alone can land between cells, where the cursor vanishes.
inline bool mixer_cell_exists(int row, int column) {
    return mixer_cell_at(row, column) != MixerCell::NONE;
}

// The track whose strip the cursor is on, or -1.
inline int mixer_cursor_track(int row, int column) {
    const MixerCell at = mixer_cell_at(row, column);
    return at == MixerCell::TRACK_VOL || at == MixerCell::TRACK_SLOT ? column : -1;
}

struct MixerCursor { int row = 0, column = 0; };

// The new look's MIXER: the strips with the whole mix last, each track's two slots at its foot, over
// REVERB DELAY EQ / OTT LIMITER MIX. MIX is
// the mix strip's own setting shown again, so the cursor on it is on both.
inline MixerCursor mixer_grid_step(MixerCursor at, int dRow, int dCol) {
    constexpr MixerCursor GRID[2][3] = {{{1, 0}, {1, 1}, {1, 8}}, {{2, 8}, {3, 8}, {0, 8}}};
    if (at.row == 0) {
        if (dCol) return {0, (at.column + dCol + 9) % 9};
        if (dRow > 0 && at.column < 8) return {MIXER_SLOT_ROW, at.column};
        return dRow > 0 ? GRID[0][at.column / 4] : at.column < 4 ? GRID[1][0] : GRID[1][1];
    }
    if (at.row >= MIXER_SLOT_ROW) {   // right of track 8 is the whole mix, whose strip has no slots
        const int to = at.column + dCol;
        if (dCol) return to < 0 || to > 7 ? MixerCursor{0, 8} : MixerCursor{at.row, to};
        if (dRow < 0) return {at.row == MIXER_SLOT_ROW ? 0 : MIXER_SLOT_ROW, at.column};
        return at.row == MIXER_SLOT_ROW ? MixerCursor{MIXER_SLOT_ROW + 1, at.column} : GRID[0][at.column / 4];
    }
    for (int r = 0; r < 2; ++r)
        for (int i = 0; i < 3; ++i) {
            if (GRID[r][i].row != at.row || GRID[r][i].column != at.column) continue;
            if (dCol) return GRID[r][i + dCol < 0 ? 0 : i + dCol > 2 ? 2 : i + dCol];
            const int to = r + dRow;
            if (to < 0) return i < 2 ? MixerCursor{MIXER_SLOT_ROW + 1, i * 4} : MixerCursor{0, 8};
            return to > 1 ? MixerCursor{0, i * 4} : GRID[to][i];
        }
    return {0, 0};
}

}  // namespace pt::ui
