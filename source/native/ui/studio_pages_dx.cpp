#include "ui/studio_pages_dx.h"

#include <algorithm>
#include <cmath>

#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/modules/oscilloscope.h"
#include "ui/screens_dx_parts.h"
#include "ui/song_pointer.h"
#include "ui/studio_navigation.h"

namespace pt::ui {

std::string caps(std::string s) {
    for (char& ch : s) if (ch >= 'a' && ch <= 'z') ch = char(ch - 32);
    return s;
}

Argb part_ink(int part, int count) {
    static const Argb kInk[] = {0xFF8FD3B6, 0xFF8DB7E8, 0xFFF0D27A, 0xFFEFA0B4, 0xFFB9A2E6, 0xFFF2B183};
    static const int  kFew[] = {0, 1, 3, 5};
    return kInk[count <= 4 ? kFew[part & 3] : part % 6];
}

StudioPage::StudioPage(Canvas& canvas, const AppState& state, const std::string& title, const std::string& subtitle,
                       const std::string& page, bool tabs)
    : c(canvas), s(state), l(make_look(state.settings)), p(theme_parts(l.kind)), track(pointer_track(state)),
      tint(std::max(0, track)), x(l.px(24)), w(DESIGN_W - l.px(48)) {
    l.small = true;
    c.set_palette_font(l.pal.font);
    SidebarInfo info = sidebar_info(s, -1);
    info.subtitle = subtitle;
    info.page = page;
    p.frame_full(c, l, title, s.settings.navSongRelative ? track : -1, info);
    if (!tabs) return;
    std::vector<std::string> names;
    int current = 0;
    for (const auto& tab : kStudioMusicTabs) {
        if (tab.id == s.studioTab) current = int(names.size());
        names.push_back(tab.label);
    }
    p.tabs(c, l, names, current, x, l.px(58), w, false, tint);
}

Argb StudioPage::ink() const { return ground_ink(l.pal); }

std::string StudioPage::cut(std::string text, int room, int size) const {
    if (p.text_width(l, text, size) <= room) return text;
    while (!text.empty() && p.text_width(l, text + "...", size) > room) text.pop_back();
    while (!text.empty() && text.back() == ' ') text.pop_back();
    return text + "...";
}

std::vector<std::string> StudioPage::wrap(const std::string& text, int room, int size) const {
    std::vector<std::string> out;
    std::string line, word;
    const auto place = [&] {
        if (word.empty()) return;
        const std::string longer = line.empty() ? word : line + " " + word;
        if (p.text_width(l, longer, size) <= room) line = longer;
        else {
            if (!line.empty()) out.push_back(line);
            line = cut(word, room, size);
        }
        word.clear();
    };
    for (char ch : text) {
        if (ch == ' ') place();
        else if (ch == '\n') { place(); out.push_back(line); line.clear(); }
        else word += ch;
    }
    place();
    if (!line.empty()) out.push_back(line);
    return out;
}

int StudioPage::lines(const std::string& text, int left, int y, int room, int most, Argb colour) const {
    const auto all = wrap(text, room);
    for (int i = 0; i < std::min(most, int(all.size())); ++i, y += l.px(15)) {
        const bool last = i == most - 1 && int(all.size()) > most;
        p.text(c, l, last ? cut(all[size_t(i)] + " " + all[size_t(i) + 1], room) : all[size_t(i)], left, y, colour, 12);
    }
    return y;
}

void StudioPage::foot(const std::string& message, const std::string& keys) const {
    if (message.empty()) p.key_hints(c, l, cut(keys, w), x, l.px(460));
    else p.text(c, l, cut(message, w), x, l.px(460), ink(), 12);
}

void StudioPage::right_text(const std::string& text, int right, int y, Argb colour) const {
    p.text(c, l, text, right - p.text_width(l, text, 12), y, colour, 12);
}

void StudioPage::row(const std::string& text, const std::string& note, int left, int y, int width, bool cursor, bool current) const {
    const Argb bar = l.track(tint), on = cursor ? l.ink_on(bar) : current ? ink() : l.label_ink();
    const int pad = l.px(8), nw = note.empty() ? 0 : p.text_width(l, note, 12) + l.px(16);
    if (cursor) {
        c.fill_rect(left, y, width, l.px(22), bar);
        c.mark_focus(left, y, width, l.px(22));
    }
    if (current && !cursor) c.fill_rect(left, y, l.px(3), l.px(22), bar);
    p.text(c, l, cut(text, width - 2 * pad - nw), left + pad, y + l.px(6), cursor ? on : ink(), 12);
    if (nw) right_text(note, left + width - pad, y + l.px(6), on);
}

void StudioPage::more(int first, int shown, int count, int right, int top, int bottom) const {
    const auto tab = [&](int n, char dir, int edge, int y) {
        const std::string t = std::to_string(n);
        const int wide = p.text_width(l, t, 12) + l.px(28);
        p.scroll_tab(c, l, t, dir, edge - wide, y);
        return wide;
    };
    int wide = 0;
    if (first + shown < count) wide = tab(count - first - shown, 'v', right, bottom - l.px(20));
    if (first > 0) tab(first, '^', bottom - top < l.px(40) && wide ? right - wide - l.px(6) : right, top);
}

DxPlot StudioPage::output(const std::string& name) const {
    DxPlot plot;
    plot.name = name;
    plot.middle = true;
    constexpr int STEPS = 155;
    for (int i = 0; i <= STEPS; ++i) {
        const float v = s.waveform ? s.waveform[std::min(i * WAVEFORM_SIZE / STEPS, WAVEFORM_SIZE - 1)] : 0.f;
        plot.line.push_back({float(i) / STEPS, .5f + .5f * (std::isfinite(v) ? std::clamp(v, -1.f, 1.f) : 0.f)});
    }
    return plot;
}

}  // namespace pt::ui
