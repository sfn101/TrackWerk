// The Studio's SOURCES page in the new look: the controls at the left, what was found at the right over the
// file or the radio's rewind buffer; and the picker of shelves and stations. Keys are those of source_sampler.cpp.
#include "ui/studio_pages_dx.h"

#include <algorithm>

#include "ui/source_sampler.h"

namespace pt::ui {

namespace {

struct Page {
    const StudioPage& v;
    const SourceSamplerState& s;
    const SourceSamplerView& view;
    const DxLook& l;
};

// A name over its value; `note` stands at the right of the second line.
void pair_row(const Page& p, const std::string& name, const std::string& value, const std::string& note, int x, int y, int w, bool cursor, bool current, bool loud) {
    const DxLook& l = p.l;
    const int h = l.px(32), pad = l.px(10), nw = note.empty() ? 0 : p.v.p.text_width(l, note, 12) + l.px(12);
    const Argb bar = l.track(p.v.tint), first = cursor ? l.ink_on(bar) : loud ? p.v.ink() : l.label_ink(), second = cursor ? first : loud ? l.label_ink() : p.v.ink();
    if (cursor) {
        p.v.c.fill_rect(x, y, w, h, bar);
        p.v.c.mark_focus(x, y, w, h);
    } else if (current) p.v.c.fill_rect(x, y + l.px(3), l.px(3), h - l.px(6), bar);
    p.v.p.text(p.v.c, l, p.v.cut(caps(name), w - 2 * pad), x + pad, y + l.px(4), first, 12);
    p.v.p.text(p.v.c, l, p.v.cut(caps(value), w - 2 * pad - nw), x + pad, y + l.px(18), second, 12);
    if (nw) p.v.right_text(note, x + w - pad, y + l.px(18), second);
}

int first_of(int cursor, int shown, int count) { return std::clamp(cursor - shown / 2, 0, std::max(0, count - shown)); }

// Rows between y and bottom, with how many more there are above and below on the lines of the heading.
void results(const Page& p, int x, int y, int w) {
    const DxLook& l = p.l;
    constexpr int SHOWN = 5;
    const auto& items = p.view.items;
    const int count = int(items.size()), first = first_of(std::max(0, p.view.item), SHOWN, count);
    p.v.p.text(p.v.c, l, p.view.tracks ? "TITLES" : "RESULTS", x + l.px(10), y, p.v.ink(), 12);
    const std::string total = count == p.view.total ? std::to_string(count) : std::to_string(count) + " / " + std::to_string(p.view.total);
    p.v.right_text(total + (p.s.sortTitle ? "  A-Z" : ""), x + w - l.px(10), y, l.label_ink());
    if (!count) {
        const std::string text = p.s.busy ? "SEARCHING" : p.view.total ? "NOTHING PASSES THE LICENSE FILTER. CHANGE THE FILTER OR SEARCH AGAIN."
                                                                      : "OPEN BROWSE SOURCES, OR SEARCH. WHAT IS FOUND STANDS HERE.";
        p.v.lines(text, x + l.px(10), y + l.px(28), w - l.px(20), 4, l.label_ink());
        return;
    }
    for (int i = first; i < std::min(count, first + SHOWN); ++i) {
        const auto& at = items[size_t(i)];
        pair_row(p, at.title, at.detail, at.note, x, y + l.px(16 + (i - first) * 32), w, i == p.view.item && p.s.listFocused, at.current || i == p.view.item, true);
    }
    if (count > SHOWN) p.v.p.text(p.v.c, l, std::to_string(std::max(0, p.view.item) + 1), x + w / 2, y, l.label_ink(), 12);
}

// One line of time: the part that is marked filled, the playhead a post.
void rail(const Page& p, int x, int y, int w, int64_t first, int64_t last, int64_t nearFirst, int64_t nearLast) {
    const DxLook& l = p.l;
    const auto at = [&](int64_t ms) { return x + int((std::clamp(ms, first, last) - first) * (w - 1) / (last - first)); };
    p.v.c.fill_rect(x, y + l.px(6), w, l.px(2), l.pal.label);
    if (nearLast > nearFirst) p.v.c.fill_rect(at(nearFirst), y + l.px(12), at(nearLast) - at(nearFirst), l.px(2), l.pal.text);
    const Argb ink = l.track(p.v.tint);
    if (p.view.marked) p.v.c.fill_rect(at(p.s.inMs), y + l.px(3), std::max(l.px(2), at(p.s.outMs) - at(p.s.inMs)), l.px(8), ink);
    const auto post = [&](int64_t ms, Argb colour) { if (ms >= first && ms <= last) p.v.c.fill_rect(at(ms), y, l.px(2), l.px(14), colour); };
    if (!p.view.in.empty()) post(p.s.inMs, ink);
    if (!p.view.out.empty()) post(p.s.outMs, ink);
    post(p.view.position, l.pal.text);
}

void timeline(const Page& p, int x, int y, int w, int h) {
    const DxLook& l = p.l;
    const auto& s = p.s;
    const auto& view = p.view;
    p.v.p.picture_box(p.v.c, l, x, y, w, h, s.recording ? "RECORDING" : view.history ? "LAST MINUTES" : s.live ? "LIVE" : "FILE");
    const int left = x + l.px(12), wide = w - l.px(24), line = y + h - l.px(18);
    if (s.recording || s.rendering) {
        const double part = s.progress >= 0. && s.progress <= 1. ? s.progress : 0.;
        p.v.p.value_bar(p.v.c, l, left, y + l.px(46), wide, float(part), p.v.tint);
        p.v.p.text(p.v.c, l, (s.recording ? "RECORDING " : "RENDERING ") + std::to_string(int(part * 100)) + "%", left, line, l.pal.text, 12);
        return;
    }
    if (view.last <= view.first) {
        p.v.lines(s.live ? (view.history ? "FILLS WHILE THE STATION PLAYS." : "RECORD LIVE TAKES WHAT PLAYS FROM NOW ON.") : "LISTEN TO A TITLE, THEN MARK THE PART TO KEEP.",
                  left, y + l.px(40), wide, 3, l.pal.label);
        return;
    }
    const std::string at = view.at + (view.history ? "" : " / " + std::to_string(view.last / 60000) + ":" + (view.last / 1000 % 60 < 10 ? "0" : "") + std::to_string(view.last / 1000 % 60));
    p.v.right_text(at, x + w - l.px(10), y + l.px(6), l.pal.text);
    const bool closer = !view.history && (view.nearFirst > view.first || view.nearLast < view.last);
    rail(p, left, y + l.px(closer ? 26 : 38), wide, view.first, view.last, closer ? view.nearFirst : 0, closer ? view.nearLast : 0);
    if (closer) rail(p, left, y + l.px(54), wide, view.nearFirst, view.nearLast, 0, 0);
    const std::string note = !view.loaded.empty() ? view.loaded : s.clipReady ? "TAKE READY" : view.length.empty() ? "" : "LENGTH " + view.length;
    p.v.p.text(p.v.c, l, "IN " + (view.in.empty() ? "-" : view.in), left, line - l.px(16), l.pal.text, 12);
    p.v.right_text("OUT " + (view.out.empty() ? "-" : view.out), left + wide, line - l.px(16), l.pal.text);
    p.v.p.text(p.v.c, l, p.v.cut(note, wide), left, line, l.pal.text, 12);
}

void collection(const StudioPage& v, const SourceSamplerView& view) {
    const DxLook& l = v.l;
    const int top = l.px(116), left = v.w * 36 / 100, rx = v.x + left + l.px(16), rw = v.w - left - l.px(16);
    v.p.text(v.c, l, view.stations ? "GENRE" : "GROUP", v.x + l.px(8), l.px(98), l.label_ink(), 12);
    v.p.text(v.c, l, view.stations ? "STATIONS" : "SHELF", rx + l.px(8), l.px(98), l.label_ink(), 12);
    const int shown = 12, groups = int(view.groups.size()), items = int(view.items.size());
    const int gf = first_of(view.group, shown, groups), itf = first_of(std::max(0, view.item), shown, items);
    // The cursor is on the genres of the radio, on the shelves of an archive.
    for (int i = gf; i < std::min(groups, gf + shown); ++i)
        v.row(caps(view.groups[size_t(i)].title), view.groups[size_t(i)].detail, v.x, top + (i - gf) * l.px(24), left, view.stations && i == view.group, i == view.group);
    for (int i = itf; i < std::min(items, itf + shown); ++i)
        v.row(caps(view.items[size_t(i)].title), v.cut(caps(view.items[size_t(i)].detail), rw * 2 / 5), rx, top + (i - itf) * l.px(24), rw, !view.stations && i == view.item);
    v.more(gf, shown, groups, v.x + left, l.px(92), l.px(112));
    v.more(itf, shown, items, v.x + v.w, l.px(92), l.px(112));
    if (!view.about.empty()) v.lines(caps(view.about), v.x, l.px(414), v.w, 2, l.label_ink());
}

}  // namespace

void draw_sources_dx(Canvas& c, const AppState& s) {
    const auto& src = s.sourceSampler;
    const SourceSamplerView view = source_sampler_view(src, *s.project);
    const std::string state = !src.backend ? "OFFLINE" : src.recording ? "RECORDING" : src.rendering ? "RENDERING" : src.busy ? "LOADING"
                            : src.playing ? (src.live ? (src.liveRewound ? "REWOUND" : "LIVE") : "PLAYING") : src.durationMs > 0 ? "PAUSED" : "";
    const StudioPage v(c, s, "SOURCES", view.collection ? view.provider : state, view.collection || src.showHelp ? "" : view.phase);
    const DxLook& l = v.l;
    if (view.collection) {
        collection(v, view);
        v.foot("", view.stations ? "UP/DOWN: GENRE  A: OPEN  L/R: PROVIDER" : "ARROWS: SHELF  A: OPEN  L/R: PROVIDER");
        return;
    }
    if (src.showHelp) {
        int y = l.px(98);
        for (const char* text : source_sampler_help_lines(src)) y = v.lines(text, v.x, y, v.w, 2, v.ink()) + l.px(2);
        v.foot("", "SELECT OR B: CLOSE");
        return;
    }
    const Page p{v, src, view, l};
    const int top = l.px(98), left = v.w * 41 / 100, rx = v.x + left + l.px(14), rw = v.w - left - l.px(14);
    constexpr int ROWS = 9;
    const int count = int(view.rows.size()), first = first_of(view.row, ROWS, count);
    for (int i = first; i < std::min(count, first + ROWS); ++i)
        pair_row(p, view.rows[size_t(i)].name, view.rows[size_t(i)].value, "", v.x, top + (i - first) * l.px(34), left, i == view.row && !src.listFocused, i == view.row, false);
    v.more(first, ROWS, count, v.x + left, l.px(410), l.px(430));

    std::string keys = view.keys;
    if (src.choiceList) {
        constexpr int SHOWN = 11;
        const int n = int(view.items.size()), from = first_of(view.item, SHOWN, n);
        v.p.text(c, l, src.choiceList == 1 ? "PROVIDER" : "GENRE", rx + l.px(8), top, v.ink(), 12);
        for (int i = from; i < std::min(n, from + SHOWN); ++i) {
            const auto& at = view.items[size_t(i)];
            v.row(caps(at.title), at.current ? "NOW" : at.usable ? "" : "NOT HERE", rx, top + l.px(20 + (i - from) * 25), rw, i == view.item, at.current);
        }
        v.more(from, SHOWN, n, v.x + v.w, l.px(410), l.px(430));
        keys = "A: USE  B: KEEP THE OLD ONE";
    } else if (src.linkOpen) {
        const bool usable = source_sampler_youtube_link(src.link);
        v.p.text(c, l, "YOUTUBE LINK", rx + l.px(8), top, v.ink(), 12);
        std::string link = src.link.empty() ? "THE CLIPBOARD IS EMPTY." : src.link;
        int y = top + l.px(28);
        const int room = rw - l.px(16);
        for (int line = 0; line < 4 && !link.empty(); ++line, y += l.px(16)) {
            size_t n = link.size();
            while (n > 1 && v.p.text_width(l, link.substr(0, n), 12) > room) --n;
            v.p.text(c, l, link.substr(0, n), rx + l.px(8), y, usable ? v.ink() : l.label_ink(), 12);
            link.erase(0, n);
        }
        y = v.lines(usable ? "A OPENS THIS VIDEO." : "THIS IS NOT A YOUTUBE LINK.", rx + l.px(8), y + l.px(12), room, 2, v.ink());
        v.lines("COPY A LINK IN A BROWSER OR THE YOUTUBE APP, THEN PRESS A HERE. UP TO 15 MINUTES, NO LIVE STREAMS.", rx + l.px(8), y + l.px(12), room, 5, l.label_ink());
        keys = "A: PASTE / OPEN  B: BACK";
    } else {
        results(p, rx, top, rw);
        timeline(p, rx, l.px(286), rw, l.px(116));
        if (src.listFocused) keys = "A: OPEN / LISTEN  B: CONTROLS  L: ORDER";
    }
    const std::string say = !src.error.empty() || src.busy || view.about.empty() ? src.status : view.about;
    v.lines(caps(say), v.x, l.px(432), v.w, 1, l.label_ink());
    v.foot("", keys);
}

}  // namespace pt::ui
