#include "ui/big_view.h"

#include <algorithm>

#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/parts_dx.h"
#include "ui/screens_dx_parts.h"

namespace pt::ui {

namespace {
constexpr int TAB_H = 20;

// The window [cam, cam + win) moved no further than it must to hold [a, b) with some room round it.
int follow(int cam, int win, int a, int b, int lo, int hi, int room) {
    if (b > a) {
        room = std::clamp((win - (b - a)) / 2, 0, room);
        if (b - a >= win) cam = a;
        else cam = std::max(std::min(cam, a - room), b + room - win);
    }
    return std::clamp(cam, lo, std::max(lo, hi - win));
}
bool meets(const Canvas::Rect& a, const Canvas::Rect& b) {
    return a.w > 0 && b.w > 0 && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}
}  // namespace

Canvas& BigView::begin(Canvas& out, const AppState& s, int zoom, int page) {
    if (!sheet_ || sheet_->zoom() != zoom || sheet_->device_w() != DESIGN_W * zoom / 2) {
        sheet_ = std::make_unique<Canvas>(zoom);
        cameras_.clear();
    }
    out_ = &out, s_ = &s, page_ = page, layer_ = 0;
    pane_ = cursor_ = {};
    beyond_.clear();
    out.set_zoom(zoom);
    hints_ = {};
    hints_.w = out.page_w(), hints_.h = out.page_h();
    log_.clear();
    sheet_->reset_clip();
    sheet_->hints = &hints_;
    sheet_->layer = [this](bool dim, Canvas::Place next) { flush(dim, next); };
    sheet_->log_text(&log_);
    return *sheet_;
}

void BigView::end() {
    flush(false, Canvas::Place::CENTRE);
    cameras_.resize(std::min(cameras_.size(), layer_));
    sheet_->layer = nullptr;
    out_->set_zoom(2);
}

void BigView::flush(bool dim, Canvas::Place next) {
    Canvas& out = *out_;
    if (cameras_.size() <= layer_) cameras_.resize(layer_ + 1);
    out.reset_clip();
    if (layer_ == 0) show_page();
    else show_box();
    out.reset_clip();
    if (dim) {
        out.set_zoom(2);
        out.fill_rect(0, 0, DESIGN_W, DESIGN_H, MODAL_BACKDROP);
        out.set_zoom(sheet_->zoom());
    }
    ++layer_;
    sheet_->reset_clip();
    sheet_->clear(0);   // see-through: what the next box paints is its shape
    sheet_->clear_cursor_mark();
    log_.clear();
    const int w = hints_.w, h = hints_.h;
    hints_ = {};
    hints_.w = w, hints_.h = h, hints_.place = next, hints_.box = true;
}

BigView::Rect BigView::texts(const Rect& in) const {
    int x0 = in.x + in.w, y0 = in.y + in.h, x1 = in.x, y1 = in.y;
    for (const Canvas::TextMark& m : log_) {
        if (m.text.empty() || !meets(m.at, in) || !meets(m.at, m.clip)) continue;
        x0 = std::min(x0, std::max(m.at.x, m.clip.x)), y0 = std::min(y0, std::max(m.at.y, m.clip.y));
        x1 = std::max(x1, std::min(m.at.x + m.at.w, m.clip.x + m.clip.w)), y1 = std::max(y1, std::min(m.at.y + m.at.h, m.clip.y + m.clip.h));
    }
    return x1 > x0 ? Rect{x0, y0, x1 - x0, y1 - y0} : in;
}

// What the body stands on: the colour met most down its left edge.
Argb BigView::body_ground() const {
    Argb seen[9];
    for (int i = 0; i < 9; ++i) seen[i] = sheet_->pixel(hints_.body.x + 2, hints_.body.y + hints_.body.h * (i + 1) / 10);
    return *std::max_element(seen, seen + 9, [&](Argb a, Argb b) { return std::count(seen, seen + 9, a) < std::count(seen, seen + 9, b); });
}

// A tab with its right end at `right`; how much of the line it took.
int BigView::tab(const std::string& name, char dir, int right, int y) {
    const Dx d = dx_begin(*out_, *s_);
    DxLook l = d.p.body_look(d.l);
    l.tint = std::max(0, s_->project ? sidebar_info(*s_, -1).currentTrack : 0);
    const int w = d.width(name) + 28;
    d.p.scroll_tab(*out_, l, name, dir, right - w, y);
    return w + 4;
}

void BigView::sidebar(int x, int top, int SIDE) {
    Canvas& out = *out_;
    const Dx d = dx_begin(out, *s_);
    const DxLook l = d.p.body_look(d.l);
    const SidebarInfo si = sidebar_info(*s_, -1);
    const int current = std::max(0, si.currentTrack), first = std::clamp(current - 3, 0, std::max(0, si.tracks - 8));
    const Argb ground = l.desk ? l.desk : l.backdrop(), on_ground = l.ink_on(ground);
    for (int i = 0; i < 8 && first + i < si.tracks; ++i) {
        const int t = first + i, y = top + i * 23;
        const bool here = t == si.currentTrack;
        const Argb fill = here ? l.track(t) : l.pal.panel, ink = here ? l.ink_on(fill) : si.audible[t] ? l.pal.text : l.kind == ThemeKind::POCKET ? l.pal.label : l.pal.empty;
        d.p.box(out, l, x, y, SIDE - 4, 21, fill);
        d.p.text(out, l, std::to_string(t + 1), x + 5, y + 6, ink, 12);
        if (!si.note[t].empty()) d.p.text(out, l, si.note[t], x + SIDE - 8 - d.width(si.note[t]), y + 6, ink, 12);
    }
    const int y = top + 8 * 23 + 4, step = (SIDE - 4) / ScreenMap::COLS;
    for (int i = 0; i < ScreenMap::COLS; ++i) {
        const std::string& name = si.map.label[ScreenMap::MAIN][i];
        if (name.empty()) continue;
        const bool here = si.map.litRow == ScreenMap::MAIN && si.map.litCol == i;
        if (here) d.p.box(out, l, x + i * step, y, step, 18, on_ground);
        d.p.text(out, l, name, x + i * step + (step - d.width(name)) / 2, y + 5, here ? ground : on_ground, 12);
    }
    std::string bpm = std::to_string(si.tempo) + " BPM";
    if (d.width(bpm) > SIDE - 6) bpm = std::to_string(si.tempo);
    d.p.text(out, l, bpm, x + (SIDE - 4 - d.width(bpm)) / 2, y + 24, on_ground, 12);
}

void BigView::show_page() {
    Canvas& out = *out_;
    const Canvas::PageHints& h = hints_;
    const Dx d = dx_begin(out, *s_);
    const DxLook l = d.p.body_look(d.l);
    const Argb ground = l.desk ? l.desk : l.backdrop(), ink = l.ink_on(ground);
    out.clear(0xFF000000u | ground);
    const int W = out.page_w(), H = out.page_h();
    const bool roomy = sheet_->zoom() == 3;
    if (h.body.w <= 0) {   // a page that says nothing of itself
        pane_ = {0, 0, W, H};
        window({0, 0, DESIGN_W, DESIGN_H}, pane_, cameras_[0], 0x7100u, ground);
        return;
    }
    const bool side = h.side && s_->project;
    const int SIDE = std::clamp(5 * (d.width("M") + 3) + 4, 66, 84);   // the five screen letters
    const int left = side && l.sideLeft ? SIDE + 8 : 6, right = side && !l.sideLeft ? W - SIDE - 8 : W - 6;
    const int head = roomy ? 32 : 26, foot = H - TAB_H - (roomy ? 4 : 2);
    pane_ = {left, head, right - left, foot - head};
    if (side) sidebar(l.sideLeft ? 4 : W - SIDE, roomy ? 12 : 4, SIDE);

    if (!h.held.empty() || !h.cols.empty()) grid(pane_);
    else {
        // Only as far as the content goes: its texts and the cursor, with a little room.
        Rect all = texts(h.body);
        const Rect at = sheet_->focus_mark();
        int x0 = all.x, y0 = all.y, x1 = all.x + all.w, y1 = all.y + all.h;
        int l0 = h.body.x, t0 = h.body.y, l1 = l0 + h.body.w, t1 = t0 + h.body.h;
        if (at.w > 0) {   // the cursor's box may stand a few pixels over the edge of the body
            x0 = std::min(x0, at.x), y0 = std::min(y0, at.y), x1 = std::max(x1, at.x + at.w), y1 = std::max(y1, at.y + at.h);
            l0 = std::min(l0, at.x - 3), t0 = std::min(t0, at.y - 3), l1 = std::max(l1, at.x + at.w + 3), t1 = std::max(t1, at.y + at.h + 3);
        }
        x0 = std::max(l0, x0 - 8), y0 = std::max(t0, y0 - 8), x1 = std::min(l1, x1 + 8), y1 = std::min(t1, y1 + 8);
        window({x0, y0, x1 - x0, y1 - y0}, pane_, cameras_[0], 0x7100u, body_ground());
    }
    // The title takes what the tabs and the tempo leave of its line.
    const int ty = roomy ? 9 : 5;
    int end = pane_.x + pane_.w;
    if (hints_.more[1]) end -= tab(h.moreName[1], '>', end, ty - 2);
    if (hints_.more[0]) end -= tab(h.moreName[0], '<', end, ty - 2);
    if (hints_.more[2]) end -= tab(h.moreName[2], '^', end, ty - 2);
    if (!side) {
        std::string says = h.page;
        if (h.tempo > 0) says += (says.empty() ? "" : "   ") + std::to_string(h.tempo) + " BPM";
        const int w = d.width(says);
        if (w && end - w - 12 > left + d.width(h.title, 18)) d.p.text(out, l, says, end - w, ty + 3, ink, 12), end -= w + 12;
    }
    int x = left + 2;
    if (h.track >= 0) {
        d.p.box(out, l, x, ty - 2, 18, 18, l.track(h.track));
        const std::string n = std::to_string(h.track + 1);
        d.p.text(out, l, n, x + (18 - d.width(n)) / 2, ty + 2, l.ink_on(l.track(h.track)), 12);
        x += 24;
    }
    const bool small = d.width(h.title, 18) > end - x;
    std::string title = h.title;
    // PHRASE 00 in a narrow line: PHR 00, the number stays.
    if (const size_t gap = title.rfind(' '); gap != std::string::npos && title.size() - gap <= 3)
        for (size_t at = gap; at > 3 && d.width(title) > end - x; --at) title.erase(at - 1, 1);
    x += d.p.text(out, l, small ? dx_fit(d, title, end - x) : title, x, small ? ty + 4 : ty, ink, small ? 12 : 18) + 10;
    if (!h.subtitle.empty() && end - x > 40) d.p.text(out, l, dx_fit(d, h.subtitle, end - x), x, ty + 4, ink, 12);
    // The foot: what is said now, or the keys where there is room, and the tab for what lies under.
    end = pane_.x + pane_.w;
    if (hints_.more[3]) end -= tab(h.moreName[3], 'v', end, foot + 1);
    if (const std::string& says = h.status.empty() ? beyond_ : h.status; !says.empty()) d.p.text(out, l, dx_fit(d, says, end - left - 2), left + 2, foot + 7, ink, 12);
    else if (roomy) d.p.text(out, l, dx_fit(d, h.hints.empty() ? "SELECT HELP" : h.hints, end - left - 2), left + 2, foot + 7, l.desk ? ink : l.label_ink(), 12);
    // The page's own part, for the shell's page changes (canvas pixels).
    out.mark_stage(out.dev(pane_.x), out.dev(pane_.y), out.dev(pane_.w), out.dev(pane_.h));
}

void BigView::window(const Rect& part, const Rect& at, Camera& cam, uint32_t key, Argb ground) {
    Canvas& out = *out_;
    const Rect cur = sheet_->focus_mark();
    const int id = layer_ == 0 ? page_ : part.w * 1000 + part.h;
    if (cam.page != id) cam = {id, part.x, part.y};
    const bool on = meets(cur, part);
    // The cursor often marks a value alone: its row's name, left of it, shows with it where both fit.
    int from = cur.x;
    const int mid = cur.y + cur.h / 2;
    for (const Canvas::TextMark& m : log_)
        if (!m.text.empty() && m.at.y <= mid && m.at.y + m.at.h > mid && m.at.x >= part.x && cur.x + cur.w - m.at.x + 8 <= at.w) from = std::min(from, m.at.x - 4);
    cam.x = follow(cam.x, at.w, on ? from : 0, on ? cur.x + cur.w : 0, part.x, part.x + part.w, 24);
    cam.y = follow(cam.y, at.h, on ? cur.y : 0, on ? cur.y + cur.h : 0, part.y, part.y + part.h, at.h / 5);
    // Home, with the page's first column and line, whenever the cursor shows from there.
    if (on && (cur.x + cur.w + 2 <= part.x + at.w || (cur.w >= at.w && cur.x <= part.x + 24))) cam.x = part.x;
    if (on && cur.y + cur.h + 4 <= part.y + at.h) cam.y = part.y;
    const int x = out.tween(key, cam.x), y = out.tween(key + 1, cam.y);
    out.set_clip(at.x, at.y, at.w, at.h);
    out.place(*sheet_, {x, y, std::min(at.w, part.x + part.w - x), std::min(at.h, part.y + part.h - y)}, at.x, at.y);
    if (x == cam.x && y == cam.y) {   // at rest: no line of text cut through by the upper or lower edge
        int up = 0, low = 0;
        for (const Canvas::TextMark& m : log_) {
            const int a = std::max(m.at.y, m.clip.y) - y, b = std::min(m.at.y + m.at.h, m.clip.y + m.clip.h) - y;
            if (m.text.empty() || m.at.x >= x + at.w || m.at.x + m.at.w <= x || m.at.h > 40) continue;
            if (a < 0 && b > 0) up = std::max(up, b);
            if (a < at.h && b > at.h) low = std::max(low, at.h - a);
        }
        if (on) up = std::min(up, std::max(0, cur.y - y - 2)), low = std::min(low, std::max(0, y + at.h - cur.y - cur.h - 2));
        if (up > 0) out.fill_rect(at.x, at.y, at.w, up, ground);
        if (low > 0) out.fill_rect(at.x, at.y + at.h - low, at.w, low, ground);
    }
    out.reset_clip();
    if (cam.x > part.x) hints_.more[0] = true;
    if (cam.x + at.w < part.x + part.w) hints_.more[1] = true;
    if (cam.y > part.y) hints_.more[2] = true;
    if (cam.y + at.h < part.y + part.h) hints_.more[3] = true;
    if (on) cursor_ = {cur.x - cam.x + at.x, cur.y - cam.y + at.y, cur.w, cur.h};
    if (on) out.mark_focus(cursor_.x, cursor_.y, cursor_.w, cursor_.h);
    // A row wider than the view: what it says further right goes to the foot line.
    beyond_.clear();
    if (on && cur.w > at.w)
        for (const Canvas::TextMark& m : log_)
            if (!m.text.empty() && m.at.y + m.at.h / 2 >= cur.y && m.at.y + m.at.h / 2 < cur.y + cur.h && m.at.x + m.at.w > cam.x + at.w && m.at.x >= cur.x)
                beyond_ += (beyond_.empty() ? "" : "  ") + m.text;
}

void BigView::grid(const Rect& at) {
    Canvas& out = *out_;
    const Canvas::PageHints& h = hints_;
    Camera& cam = cameras_[0];
    if (cam.page != page_) cam = {page_, 0, 0};
    const Rect cur = sheet_->focus_mark();
    using Column = Canvas::PageHints::Column;
    std::vector<Column> all = h.held;
    all.insert(all.end(), h.cols.begin(), h.cols.end());
    const int held = int(h.held.size()), cols = int(h.cols.size());

    // As many whole columns as fit with their gaps drawn together, then the gaps as wide as there is room for.
    int fixed = 0, shown = 0, used = 0;
    for (const Column& c : h.held) fixed += c.w;
    for (used = fixed; shown < cols && used + h.cols[size_t(shown)].w + 2 * (held + shown + 1) <= at.w; ++shown) used += h.cols[size_t(shown)].w;
    const int gap = held + shown ? std::max(2, (at.w - used) / (held + shown)) : 2;
    const auto pitch = [&](int i) {
        const int own = i + 1 < int(all.size()) ? all[size_t(i + 1)].x - all[size_t(i)].x - all[size_t(i)].w : 2;   // after the last one stands what is not a column
        return all[size_t(i)].w + std::min(gap, std::max(0, own));
    };
    for (int i = 0; cur.w > 0 && i < cols; ++i) {
        const Column& c = h.cols[size_t(i)];
        if (const int mid = cur.x + cur.w / 2; mid >= c.x - 4 && mid < c.x + c.w + 4) cam.x = std::max(std::min(cam.x, i), i - shown + 1);
    }
    cam.x = std::clamp(cam.x, 0, std::max(0, cols - shown));
    const int headH = h.rowY - h.headY, rows = std::clamp((at.h - headH) / std::max(1, h.rowH), 1, h.rows);
    if (cur.w > 0) {
        const int r = std::clamp((cur.y + cur.h / 2 - h.rowY) / h.rowH, 0, h.rows - 1);
        cam.y = std::max(std::min(cam.y, r), r - rows + 1);
    }
    cam.y = std::clamp(cam.y, 0, h.rows - rows);

    int hidden = 0;
    for (int i = 0; i < cam.x; ++i) hidden += pitch(held + i);
    const int offX = out.tween(0x7200u, hidden), offY = out.tween(0x7201u, cam.y * h.rowH);
    const Argb ground = sheet_->pixel(h.body.x + 2, h.rowY + h.rowH - 1);
    out.fill_rect(at.x, at.y, at.w, at.h, ground);
    const Argb veil = with_alpha(ground, .6f);
    int x = at.x + 1;
    const int right = at.x + at.w, top = at.y + headH;
    const auto column = [&](int i, int px, int clipL) {
        const Column& c = all[size_t(i)];
        const int p = pitch(i), before = std::min(2, p - c.w), w = p;
        if (px + w <= clipL || px >= right) return;
        const Rect strip{c.x - before, 0, w, 0};
        out.set_clip(clipL, at.y, right - clipL, headH);
        const bool whole = px >= clipL - 1 && px - before + c.w <= right + 1;
        if (whole) out.place(*sheet_, {strip.x, h.headY, w, headH}, px - before, at.y);
        out.set_clip(clipL, top, right - clipL, at.h - headH);
        out.place(*sheet_, {strip.x, h.rowY, w, h.rows * h.rowH}, px - before, top - offY);
        if (!whole && i >= held) out.fill_rect(std::max(px, clipL), top, w, at.h, veil);
    };
    x += 2;
    for (int i = 0; i < held; ++i) column(i, x, at.x), x += pitch(i);
    const int from = x - 2;
    x -= offX;
    for (int i = 0; i < cols; ++i) column(held + i, x, from), x += pitch(held + i);
    // The next row shows faintly: there is more under it.
    out.set_clip(at.x, top, at.w, at.h - headH);
    if (cam.y + rows < h.rows) out.fill_rect(at.x, top + rows * h.rowH, at.w, at.h, veil);
    out.reset_clip();
    if (cam.x > 0) hints_.tab('<', h.cols[size_t(cam.x - 1)].name);
    if (cam.x + shown < cols) hints_.tab('>', h.cols[size_t(cam.x + shown)].name);
    const auto row = [&](int r) { return h.digits == 1 ? hex1(r) : hex2(h.firstRow + r); };
    if (cam.y > 0) hints_.tab('^', row(cam.y - 1));
    if (cam.y + rows < h.rows) hints_.tab('v', row(cam.y + rows));
    if (cur.w > 0) {
        const int mid = cur.x + cur.w / 2;
        int px = at.x + 3;
        for (int i = 0; i < held + cols; ++i) {
            if (i >= held && i < held + cam.x) continue;
            const Column& c = all[size_t(i)];
            if (mid >= c.x - 4 && mid < c.x + c.w + 4) { cursor_ = {px + cur.x - c.x, top + cur.y - h.rowY - cam.y * h.rowH, cur.w, cur.h}; break; }
            px += pitch(i);
        }
        if (cursor_.w > 0) out.mark_focus(cursor_.x, cursor_.y, cursor_.w, cursor_.h);
    }
}

// The box painted since begin_layer: whole where it fits, else its title and a window under it.
void BigView::show_box() {
    Canvas& out = *out_;
    Rect box = sheet_->painted();
    if (box.w <= 0) return;
    const int W = out.page_w(), H = out.page_h();
    const Rect under = out.focus_mark();
    cursor_ = {};
    beyond_.clear();
    if (box.w <= W + 2 && box.h <= H) {
        int x = std::max(0, (W - box.w) / 2), y = (H - box.h) / 2;
        if (hints_.place == Canvas::Place::TOP) y = 0;
        else if (hints_.place == Canvas::Place::BOTTOM) y = H - box.h;
        else if (hints_.place == Canvas::Place::CLEAR) y = under.y + under.h / 2 > H / 2 ? 2 : H - box.h - 2;
        out.place(*sheet_, box, x, y);
        pane_ = {x, y, box.w, box.h};
        const Rect cur = sheet_->focus_mark();
        cursor_ = cur.w > 0 ? Rect{cur.x - box.x + x, cur.y - box.y + y, cur.w, cur.h} : Rect{};
        return;
    }
    // The first line of the box is its title: it stays.
    int head = box.y + box.h;
    for (const Canvas::TextMark& m : log_) if (!m.text.empty() && meets(m.at, box)) head = std::min(head, m.at.y);
    const int first = head;
    for (const Canvas::TextMark& m : log_) if (!m.text.empty() && meets(m.at, box) && m.at.y < first + 6) head = std::max(head, m.at.y + m.at.h);
    head = std::min(head + 6 - box.y, 48);
    const int w = std::min(box.w, W - 4), h = std::min(box.h, H - 2 - TAB_H), x = (W - w) / 2, y = std::max(1, (H - TAB_H - h) / 2);
    const Dx d = dx_begin(out, *s_);
    const DxLook l = d.p.body_look(d.l);
    const Argb inside = sheet_->pixel(box.x + 4, box.y + box.h / 2);
    out.fill_rect(x, y, w, h, inside);
    out.place(*sheet_, {box.x, box.y, w, head}, x, y);
    std::fill(std::begin(hints_.more), std::end(hints_.more), false);
    pane_ = {x, y + head, w, h - head};
    window({box.x, box.y + head, box.w, box.h - head}, pane_, cameras_[layer_], 0x7300u + uint32_t(layer_) * 4, inside);
    int end = x + w;
    const char dirs[4] = {'<', '>', '^', 'v'};
    for (int i = 3; i >= 0; --i) if (hints_.more[i]) end -= tab("", dirs[i], end, y + h);
    if (beyond_.empty()) return;
    out.fill_rect(x, y + h, end - x, TAB_H, inside);
    d.p.text(out, l, dx_fit(d, beyond_, end - x - 12), x + 6, y + h + 5, l.ink_on(inside), 12);
}

}  // namespace pt::ui
