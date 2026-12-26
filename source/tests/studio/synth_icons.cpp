// ptsynth-icons-check: the synths' pictures (specs/themes.md, "Synth icons").
//  1. every synth the Studio offers, every engine of a multi-engine synth and the family icons have a drawing
//  2. each drawing fills its box (no gaps) at three sizes, in the same measure, and paints nothing outside it
//  3. the icon panel and the list never overlap in the square and the wide canvas (cut names: ptui-style-check)
//  4. a drawing is recoloured by the palette: changing the palette changes the pixels
// usage: ptsynth-icons-check
#include "studio/synth_groups.h"
#include "ui/studio_synth_picker.h"
#include "ui/synth_icons.h"
#include "ui/look_dx.h"

#include <cassert>
#include <cstdio>
#include <set>
#include <string>

using namespace pt::ui;

namespace {

std::set<int> offered_models() {
    std::set<int> ids;
    const auto& groups = studio_synth_model_groups();
    for (int g = 0; g < studio_synth_model_group_count(); ++g)
        for (int i = 0; i < groups[size_t(g)].count; ++i) ids.insert(studio_synth_group_model(groups[size_t(g)], i));
    for (const auto& m : studio::kMultiEngineSynths) {
        ids.insert(m.home);
        for (int e : studio_synth_engines(m.home)) ids.insert(e);
    }
    return ids;
}

int ink_pixels(Canvas& c, int x, int y, int n, Argb ground) {
    int k = 0;
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) k += c.pixels()[(y + j) * 640 + x + i] != ground;
    return k;
}

}  // namespace

int main() {
    DxLook l = default_look();
    const ThemeParts& p = theme_parts(l.kind);
    int failures = 0, checked = 0;
    constexpr Argb kSentinel = 0xFF010203u;
    for (int id : offered_models()) {
        if (id < 0 || !studio_synth_offered(id)) continue;
        ++checked;
        if (!synth_icon_exists(id)) { std::printf("no drawing: %d\n", id); ++failures; continue; }
        double share[3] = {};
        int s = 0;
        for (int n : {48, 96, 192}) {
            Canvas c;
            c.fill_rect(0, 0, 640, 480, kSentinel);
            const int x = 20, y = 20;
            const Argb ground = p.icon_frame(c, l, {x, y, n, n}, "ICON");
            assert(draw_synth_icon(c, p, l, id, {x, y, n, n}, ground));
            share[s] = double(ink_pixels(c, x, y, n, ground)) / (n * n);
            // nothing outside the box
            for (int j = 0; j < 480; ++j)
                for (int i = 0; i < 640; ++i)
                    if ((i < x || i >= x + n || j < y || j >= y + n) && c.pixels()[j * 640 + i] != kSentinel) { ++failures; std::printf("%d paints outside at %d\n", id, n); j = 480; break; }
            if (share[s] < .03) { std::printf("%d: empty at %d (%.3f)\n", id, n, share[s]); ++failures; }
            ++s;
        }
        if (share[0] > 0 && (share[2] / share[0] > 2.0 || share[2] / share[0] < .4)) { std::printf("%d: fill differs by size (%.3f %.3f)\n", id, share[0], share[2]); ++failures; }
    }
    // palette: a different palette gives different pixels
    {
        Canvas a, b;
        DxLook m = l;
        m.pal = kPalettesDx[1];
        const int id = *offered_models().begin();
        draw_synth_icon(a, p, l, id, {0, 0, 96, 96}, p.icon_frame(a, l, {0, 0, 96, 96}, ""));
        draw_synth_icon(b, p, m, id, {0, 0, 96, 96}, p.icon_frame(b, m, {0, 0, 96, 96}, ""));
        bool same = true;
        for (int i = 0; i < 96 * 96; ++i) same &= a.pixels()[i] == b.pixels()[i];
        if (same) { std::puts("palette does not recolour"); ++failures; }
    }
    // layout
    for (bool wide : {false, true}) {
        DxLook w = l;
        w.wide = wide;
        const int area = (wide ? 854 : 640) - w.px(48);
        const auto box = icon_panel_layout(w, area - w.px(204), w.px(280));
        if (box.listW + box.panelW > area - w.px(204) || box.panelX < box.listW) { std::puts("panel overlaps the list"); ++failures; }
        int widest = 0;
        std::string widestName;
        for (int id : offered_models()) {
            if (id < 0 || !studio_synth_offered(id)) continue;
            const std::string n = studio::multi_engine_of(id) ? studio::multi_engine_of(id)->name : std::string(studio::model_name(id)) + studio::extra_mark(id);
            const int nw = p.text_width(w, n, 12);
            if (nw > widest) widest = nw, widestName = n;
        }
        if (widest + p.text_width(w, "CURRENT", 12) + w.px(32) > box.listW) { std::printf("name cut in the synth list: %s (%d + CURRENT %d + 32 > %d)\n", widestName.c_str(), widest, p.text_width(w, "CURRENT", 12), box.listW); ++failures; }
        std::printf("%s: model list %d px, panel %d px\n", wide ? "wide" : "square", box.listW, box.panelW);
    }
    std::printf("%d models checked, %d failures\n", checked, failures);
    return failures ? 1 : 0;
}
