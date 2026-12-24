#include "ui/parts_dx.h"

#include <algorithm>

#include "ui/look_dx.h"
#include "ui/song_pointer.h"

namespace pt::ui {

Dx dx_begin(Canvas& c, const AppState& s) {
    const DxLook l = make_look(s.settings);
    c.set_palette_font(l.pal.font);
    if (l.pal.font == FONT_DEFAULT) c.set_font_style(7);   // the themes' own letters, as their title line sets them
    return {c, l, theme_parts(l.kind)};
}

SidebarInfo top_line(const AppState& s, const std::string& subtitle) {
    SidebarInfo si;
    si.subtitle = subtitle;
    si.playing = s.isPlaying;
    si.screen = -1;
    if (!s.project) return si;
    si.tempo = s.project->tempo;
    si.currentTrack = std::clamp(pointer_track(s), -1, 7);
    return si;
}

std::string dx_fit(const Dx& d, const std::string& s, int w, int size, bool head) {
    if (d.width(s, size) <= w) return s;
    // Whole UTF-8 characters only: a continuation byte goes with the one before it.
    std::string t = s;
    const auto tail = [](char ch) { return (static_cast<unsigned char>(ch) & 0xC0) == 0x80; };
    while (!t.empty() && d.width(head ? ".." + t : t + "..", size) > w) {
        if (head) {
            t.erase(0, 1);
            while (!t.empty() && tail(t[0])) t.erase(0, 1);
        } else {
            while (!t.empty() && tail(t.back())) t.pop_back();
            if (!t.empty()) t.pop_back();
        }
    }
    return t.empty() ? t : head ? ".." + t : t + "..";
}

void dx_label(const Dx& d, const std::string& s, int x, int y, int w, int h, Argb ink, int align, int size) {
    const std::string t = dx_fit(d, s, w, size);
    if (t.empty()) return;
    const int tw = d.width(t, size);
    d.text(t, x + (align == 0 ? 0 : align == 1 ? (w - tw) / 2 : w - tw), y + (h - (size < 15 ? 10 : 15) * d.l.size) / 2, ink, size);
}

void dx_button(const Dx& d, const std::string& s, int x, int y, int w, int h, bool cursor, Argb fill) {
    if (cursor) d.c.fill_rect(x, y, w, h, fill);
    else d.c.stroke_rect(x, y, w, h, d.l.label_ink());
    dx_label(d, s, x + 4, y, w - 8, h, cursor ? d.l.ink_on(fill) : d.ink(), 1);
}

int dx_tabs(const Dx& d, const std::vector<std::string>& names, int open, int x, int y, int w, Argb mark) {
    int tx = x + 12;
    for (size_t i = 0; i < names.size(); ++i) {
        const bool on = static_cast<int>(i) == open;
        const int tw = d.text(names[i], tx, y, on ? d.ink() : d.l.label_ink());
        if (on) d.c.fill_rect(tx, y + 14, tw, 3, mark);
        tx += tw + 26;
    }
    d.c.fill_rect(x, y + 17, w, 1, d.l.empty_ink());
    return 18;
}

void dx_more(const Dx& d, int first, int shown, int total, int right, int topY, int bottomY) {
    const auto tab = [&](int n, char dir, int y) {
        const std::string t = std::to_string(n);
        d.p.scroll_tab(d.c, d.l, t, dir, right - d.width(t) - 28, y);   // 28: the arrow and the tab's margins
    };
    if (first > 0) tab(first, '^', topY);
    if (first + shown < total) tab(first + shown + 1, 'v', bottomY);
}

}  // namespace pt::ui
