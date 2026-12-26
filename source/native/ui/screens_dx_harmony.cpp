// The Studio's HARMONY page in the new look: the chord slots, the settings, the voicing of the chord that
// sounds (else of the current slot) and the three actions. Rows and keys are those of harmony.cpp.
#include "ui/studio_pages_dx.h"

#include <algorithm>
#include <cstring>
#include <utility>

#include "songcore/chords.h"
#include "ui/harmony.h"

namespace pt::ui {

namespace {

constexpr int kSlotRow = 5, kFirstAction = 10;

void slots(const StudioPage& v) {
    const DxLook& l = v.l;
    const auto& h = v.s.harmony;
    const int count = std::clamp(h.count, 1, 8), cols = count > 4 ? 4 : count, gap = l.px(8);
    const int cw = (v.w - (cols - 1) * gap) / cols, ch = count > 4 ? l.px(43) : l.px(94);
    for (int i = 0; i < count; ++i) {
        const int x = v.x + i % cols * (cw + gap), y = l.px(92) + i / cols * (ch + gap);
        const bool here = i == h.slot, bar = here && h.cursor == kSlotRow, sounds = i == h.sounding;
        const Argb fill = bar ? v.p.bar_fill(l, l.track(v.tint)) : l.pal.panel, ink = bar ? l.ink_on(fill) : l.pal.text;
        v.p.box(v.c, l, x, y, cw, ch, fill);
        if (here && !bar) v.c.stroke_rect(x, y, cw, ch, l.track(v.tint), l.px(2));
        if (bar) v.c.mark_focus(x, y, cw, ch);
        const int room = cw - l.px(20), top = count > 4 ? y + l.px(7) : y + l.px(14);
        const std::string degree = caps(harmony_degree(v.s, i)), side = sounds ? "SOUNDS" : h.slots[size_t(i)].locked ? "LOCK" : "";
        v.p.text(v.c, l, degree, x + l.px(10), top, ink, count > 4 ? 12 : 18);
        if (!side.empty()) v.right_text(side, x + cw - l.px(10), top, ink);
        std::string chord = harmony_chord(v.s, i);
        if (count > 4 && v.wrap(chord, room).size() > 1)   // one line only here: the long words go short
            for (const auto& [word, brief] : {std::pair{"DOMINANT", "DOM"}, {"DIMINISHED", "DIM"}, {"AUGMENTED", "AUG"}, {"SUSPENDED", "SUS"}, {"MINOR", "MIN"}, {"MAJOR", "MAJ"}})
                if (const size_t at = caps(chord).find(word); at != std::string::npos) chord.replace(at, std::strlen(word), brief);
        const auto name = v.wrap(chord, room);
        for (size_t n = 0; n < std::min<size_t>(count > 4 ? 1 : 2, name.size()); ++n)
            v.p.text(v.c, l, name[n], x + l.px(10), y + l.px(count > 4 ? 25 : 46 + int(n) * 16), ink, 12);
    }
}

void voicing(const StudioPage& v, int x, int y, int w, int h) {
    const DxLook& l = v.l;
    const auto& state = v.s.harmony;
    const int slot = state.sounding >= 0 ? state.sounding : state.slot;
    v.p.picture_box(v.c, l, x, y, w, h, songcore::chord_layout_name(state.slots[size_t(slot)].chord));
    int notes[4];
    harmony_notes(v.s, slot, notes);
    const int low = *std::min_element(notes, notes + 4), span = std::max(1, *std::max_element(notes, notes + 4) - low);
    DxPlot plot;
    const int left = x + l.px(26), wide = w - l.px(52);
    for (int i = 0; i < 4; ++i) {
        const std::pair<float, float> at{float(i) / 3.f, .08f + .84f * float(notes[i] - low) / float(span)};
        plot.line.push_back(at);
        plot.stops.push_back(at);
        const std::string name = harmony_root(notes[i]);
        v.p.text(v.c, l, name, left + i * (wide - 1) / 3 - v.p.text_width(l, name, 12) / 2, y + h - l.px(18), l.pal.text, 12);
    }
    v.p.plot(v.c, l, plot, {left, y + l.px(28), wide, h - l.px(54)}, v.tint);
}

}  // namespace

void draw_harmony_dx(Canvas& c, const AppState& s) {
    const auto& h = s.harmony;
    const StudioPage v(c, s, "HARMONY", h.loop ? "LOOP" : "", "");
    const DxLook& l = v.l;
    slots(v);

    const int left = v.w * 57 / 100, rx = v.x + left + l.px(16), rw = v.w - left - l.px(16);
    for (int row = 0; row < kFirstAction; ++row)
        v.p.control(c, l, caps(harmony_row_label(row)), caps(harmony_row_value(s, row)), v.x, l.px(198 + row * 25), c.row_w(left), -1.f, h.cursor == row, v.tint);

    voicing(v, rx, l.px(198), rw, l.px(140));
    const char* actions[] = {"NEW VARIATION", h.loop ? "STOP LOOP" : "PLAY LOOP", h.confirm ? "PRESS A AGAIN" : "FILL EMPTY PHRASE"};
    for (int i = 0; i < 3; ++i) v.p.button(c, l, actions[i], rx, l.px(350 + i * 34), rw, l.px(28), h.cursor == kFirstAction + i, v.tint);

    const char* keys = h.cursor == kSlotRow ? "HOLD A: HEAR  L: LOCK  LEFT/RIGHT: SLOT"
                     : h.cursor == 7        ? "LEFT/RIGHT: SHAPE  A: CHORD FILE"
                     : h.cursor >= kFirstAction ? "A: USE  UP/DOWN: MOVE" : "LEFT/RIGHT: CHANGE  UP/DOWN: MOVE";
    v.foot(caps(h.status), keys);
}

}  // namespace pt::ui
