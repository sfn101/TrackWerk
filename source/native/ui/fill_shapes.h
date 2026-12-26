#pragma once
// The shapes at the end of the L+RIGHT fill line: BUILD, SWELL, WOBBLE, PUMP, written over the rows
// of one marked FX column. Phrase steps and table rows both, so it is a template.

#include <algorithm>
#include <cmath>
#include <vector>

#include "songcore/automation.h"
#include "songcore/model.h"

namespace pt::ui {

inline constexpr int SHAPE_BUILD = -2, SHAPE_SWELL = -3, SHAPE_WOBBLE = -4, SHAPE_PUMP = -5;
inline constexpr int SHAPES[] = {SHAPE_BUILD, SHAPE_SWELL, SHAPE_WOBBLE, SHAPE_PUMP};
inline constexpr int SHAPE_MIN_ROWS = 4;

template <class Row> int& shape_type(Row& r, int slot) { return slot == 1 ? r.fx1Type : slot == 2 ? r.fx2Type : r.fx3Type; }
template <class Row> int& shape_value(Row& r, int slot) { return slot == 1 ? r.fx1Value : slot == 2 ? r.fx2Value : r.fx3Value; }

/** The command a shape writes: the first one in the column between the two rows, or FX_NONE. */
template <class Row>
int shape_command(std::vector<Row> rows, int top, int bottom, int slot) {
    for (int i = top; i <= bottom; ++i) {
        const int type = shape_type(rows[static_cast<size_t>(i)], slot);
        if (type != songcore::FX_NONE && type != songcore::FX_AUS && type != songcore::FX_AUF) return type;
    }
    return songcore::FX_NONE;
}

/** `wobbleRows`: how many rows each WOBBLE value holds (2 in a phrase, 1 in a table). */
template <class Row>
void apply_shape(std::vector<Row>& rows, int top, int bottom, int slot, int shape, int wobbleRows) {
    const int cmd = shape_command(rows, top, bottom, slot);
    if (cmd == songcore::FX_NONE || bottom - top + 1 < SHAPE_MIN_ROWS) return;
    const int max = songcore::effect_value_max(cmd);
    const auto at = [&](int i) -> Row& { return rows[static_cast<size_t>(i)]; };
    const auto put = [&](int i, int type, int value) {
        shape_type(at(i), slot) = type;
        shape_value(at(i), slot) = value;
    };
    const bool hasTop = shape_type(at(top), slot) == cmd, hasBottom = shape_type(at(bottom), slot) == cmd;
    int from = hasTop ? shape_value(at(top), slot) : 0, to = max;
    if (hasBottom && shape_value(at(bottom), slot) != from) to = shape_value(at(bottom), slot);
    if (from == to) from = 0;
    // WOBBLE and PUMP swing below the column's first value.
    int high = max;
    for (int i = top; i <= bottom; ++i)
        if (shape_type(at(i), slot) == cmd) {
            if (shape_value(at(i), slot) > 0) high = shape_value(at(i), slot);
            break;
        }
    const auto mix = [](int a, int b, double t) { return a + static_cast<int>(std::lround((b - a) * t)); };

    if (shape == SHAPE_WOBBLE || shape == SHAPE_PUMP) {
        const int low = shape == SHAPE_WOBBLE ? high / 2 : high / 4;
        for (int i = top; i <= bottom; ++i)
            put(i, cmd, shape == SHAPE_WOBBLE ? ((i - top) / wobbleRows % 2 ? low : high)
                                              : mix(low, high, (i % 4) / 3.0));   // beats are rows 0, 4, 8, C
        return;
    }

    // BUILD and SWELL: AUS / AUF where the command ramps and a slot to its right is free on the rows
    // that need an AUS; values on every row otherwise.
    const int mid = top + (bottom - top + 1) / 2;   // SWELL: first row of the fall
    const auto freeRight = [&](int i) {
        for (int s = slot + 1; s <= 3; ++s)
            if (shape_type(at(i), s) == songcore::FX_NONE) return s;
        return 0;
    };
    const songcore::AutomatableParam* param = songcore::automatable_param(cmd);
    const bool ramp = param && param->kind == songcore::RampKind::BYTE && freeRight(top) &&
                      (shape == SHAPE_BUILD || freeRight(mid));
    if (ramp) {
        for (int i = top; i <= bottom; ++i) put(i, songcore::FX_NONE, 0);
        const auto open = [&](int i, int value, int curve) {
            const int aus = freeRight(i);
            put(i, cmd, value);
            shape_type(at(i), aus)  = songcore::FX_AUS;
            shape_value(at(i), aus) = curve;
        };
        if (shape == SHAPE_BUILD) {
            open(top, from, 0x00);
            put(bottom, songcore::FX_AUF, to);
        } else {
            open(top, from, 0x80);
            put(mid - 1, songcore::FX_AUF, to);
            open(mid, to, 0x80);
            put(bottom, songcore::FX_AUF, from);
        }
        return;
    }
    for (int i = top; i <= bottom; ++i) {
        double t;
        if (shape == SHAPE_BUILD) {
            t = static_cast<double>(i - top) / (bottom - top);
            t *= t;
        } else {
            t = i < mid ? static_cast<double>(i - top) / (mid - 1 - top)
                        : static_cast<double>(bottom - i) / (bottom - mid);
        }
        put(i, cmd, mix(from, to, t));
    }
}

}  // namespace pt::ui
