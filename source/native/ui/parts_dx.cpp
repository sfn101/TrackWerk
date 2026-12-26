#include "ui/parts_dx.h"

#include <algorithm>
#include <sstream>
#include <utility>

#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/song_pointer.h"

namespace pt::ui {

Dx dx_begin(Canvas& c, const AppState& s) {
    DxLook l = make_look(s.settings);
    l.tint = std::max(0, pointer_track(s));
    c.set_palette_font(l.pal.font);
    if (l.pal.font == FONT_DEFAULT && !theme_parts(l.kind).own_parts()) c.set_font_style(7);   // the themes' own letters, as their title line sets them
    return {c, l, theme_parts(l.kind)};
}

// What the tracks play, for POCKET's step lamps and track names: the phrase that sounds, or else SONG's row.
void dx_live(const AppState& s, SidebarInfo& si) {
    const songcore::Project& p = *s.project;
    const int now = std::clamp(si.currentTrack, 0, 7);
    for (int t = 0; t < 8; ++t) {
        const TrackPlayhead& h = s.playheads[t];
        const bool on = s.isPlaying && h.phraseId >= 0;
        const int phrase = on ? h.phraseId : songcore::phrase_at(p, songcore::chain_at(p, t, pointer_song_row(s)), 0);
        const songcore::Phrase* ph = phrase >= 0 && phrase < static_cast<int>(p.phrases.size()) ? &p.phrases[static_cast<size_t>(phrase)] : nullptr;
        const songcore::Phrase* shown = t == now && !on && s.currentPhrase >= 0 && s.currentPhrase < static_cast<int>(p.phrases.size())
                                            ? &p.phrases[static_cast<size_t>(s.currentPhrase)] : ph;
        int ins = -1;
        if (ph) for (const auto& st : ph->steps) if (st.note.pitch != -1) { ins = st.instrument; break; }
        if (ins >= 0 && ins < static_cast<int>(p.instruments.size())) si.name[t] = p.instruments[static_cast<size_t>(ins)].name;
        if (t != now) continue;
        if (shown) for (size_t i = 0; i < 16 && i < shown->steps.size(); ++i) if (shown->steps[i].note.pitch != -1) si.steps |= 1u << i;
        if (on) si.step = h.step;
    }
}

SidebarInfo top_line(const AppState& s, const std::string& subtitle) {
    SidebarInfo si;
    si.subtitle = subtitle;
    si.playing = s.isPlaying;
    si.screen = -1;
    if (!s.project) return si;
    si.tempo = s.project->tempo;
    si.currentTrack = std::clamp(pointer_track(s), -1, 7);
    dx_live(s, si);
    return si;
}

std::string dx_subtitle(const Dx& d, const AppState& s, const std::string& title, int track, const std::string& text) {
    const int left = d.width(title, 26) + 18 + (track >= 0 ? d.width("T" + std::to_string(track + 1), 26) + 18 : 0);
    const int right = 110 + 8 + d.width("BPM") + d.width(std::to_string(s.project ? s.project->tempo : 120), 18);
    return dx_fit(d, text, DESIGN_W - 2 * 24 - left - right, 12);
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

Argb red_on(Argb under) {
    for (Argb red : {0xFFFF5A5Au, 0xFFE0303Au, 0xFFB0101Eu, 0xFF7A0010u})
        if (contrast_ratio(red, under) >= 4.5f) return red;
    return contrast_ratio(0xFFFFFFFFu, under) >= 4.5f ? 0xFFFFFFFFu : 0xFF000000u;
}

std::vector<std::string> dx_wrap(const ThemeParts& p, const DxLook& l, const std::string& s, int w) {
    std::vector<std::string> lines;
    std::istringstream words(s);
    std::string word, at;
    while (words >> word) {
        if (!at.empty() && p.text_width(l, at + " " + word, 12) > w) lines.push_back(std::exchange(at, {}));
        at += (at.empty() ? "" : " ") + word;
    }
    if (!at.empty()) lines.push_back(at);
    return lines;
}

void dx_button(const Dx& d, const std::string& s, int x, int y, int w, int h, bool cursor, Argb fill) {
    if (d.p.own_parts()) { if (cursor) d.c.mark_focus(x, y, w, h); return d.p.button(d.c, d.l, dx_fit(d, s, w - 8), x, y, w, h, cursor, 0); }
    if (cursor) d.c.fill_rect(x, y, w, h, fill), d.c.mark_cursor(x, y, w, h);
    else d.c.stroke_rect(x, y, w, h, d.l.label_ink());
    dx_label(d, s, x + 4, y, w - 8, h, cursor ? d.l.ink_on(fill) : d.ink(), 1);
}

int dx_tabs(const Dx& d, const std::vector<std::string>& names, int open, int x, int y, int w, Argb mark) {
    if (const int own = d.p.page_tabs(d.c, d.l, names, open, x, y, w, mark)) return own;
    if (d.p.own_parts()) {
        int track = 0;
        for (int t = 0; t < 8; ++t) if (d.l.track(t) == mark) { track = t; break; }
        d.p.tabs(d.c, d.l, names, open, x, y - 4, w, false, track);
        return 18;
    }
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

void dx_value(const Dx& d, const std::string& s, int x, int y, int w, bool cursor, Argb ink, int track) {
    const std::string t = dx_fit(d, s, w - 6);
    if (cursor && d.p.own_parts()) { d.c.mark_focus(x - 6, y + 1, d.width(t) + 12, 20); return d.p.button(d.c, d.l, t, x - 6, y + 1, d.width(t) + 12, 20, true, track); }
    if (cursor) {
        d.c.fill_rect(x - 6, y + 1, d.width(t) + 12, 20, d.l.track(track));
        d.c.mark_cursor(x - 6, y + 1, d.width(t) + 12, 20);   // it glides, and the First Beat card keeps clear of it
    }
    d.text(t, x, y + 6, cursor ? d.l.ink_on(d.l.track(track)) : ink);
}

Rect dx_card(const Dx& d, int w, int h, const std::string& title) {
    draw_modal_backdrop(d.c);
    const Rect r{(DESIGN_W - w) / 2, (DESIGN_H - h) / 2, w, h};
    d.p.dialog(d.c, d.l, r, dx_fit(d, title, w - 32, 18));
    return {r.x + 16, r.y + 42, w - 32, h - 58};
}

void dx_key(const Dx& d, const std::string& s, int x, int y, int w, int h, bool cursor, int size, int track) {
    if (d.p.own_parts() && size < 15) return d.p.button(d.c, d.l, dx_fit(d, s, w - 8), x, y, w, h, cursor, track);
    const Argb fill = cursor ? d.l.track(track) : d.l.pal.ground;
    if (d.l.lit || d.l.kind == ThemeKind::TRANSIT) d.p.box(d.c, d.l, x, y, w, h, fill);
    else d.c.fill_rect(x, y, w, h, fill);
    dx_label(d, s, x + 4, y, w - 8, h, cursor ? d.l.ink_on(fill) : d.ink(), 1, size);
}

void dx_question(const Dx& d, const std::string& question, const std::vector<std::string>& answers, int on) {
    int answersW = -10;
    for (const std::string& a : answers) answersW += d.width(a) + 34;
    const Rect r = dx_card(d, std::clamp(std::max(d.width(question), answersW) + 32, std::min(300, d.c.page_w() - 20), d.c.page_w() - 20), 132, "CONFIRM");
    dx_label(d, question, r.x, r.y, r.w, 24, d.l.pal.text);
    int x = r.x;
    for (size_t i = 0; i < answers.size(); ++i) {
        const int w = d.width(answers[i]) + 24;
        dx_key(d, answers[i], x, r.y + 44, w, 28, static_cast<int>(i) == on);
        x += w + 10;
    }
}

std::string dx_keys(std::string s) {
    for (const auto& [arrow, word] : {std::pair<const char*, const char*>{"\xE2\x86\x90", "LEFT"}, {"\xE2\x86\x92", "RIGHT"},
                                      {"\xE2\x86\x91", "UP"}, {"\xE2\x86\x93", "DOWN"}})
        for (size_t at; (at = s.find(arrow)) != std::string::npos;) s.replace(at, 3, word);
    return s;
}

}  // namespace pt::ui
