#include "ui/demo_fx.h"
#include "ui/perform.h"
#include "ui/layout.h"
#include "ui/screens_dx.h"
#include "ui/look_dx.h"
#include "ui/key_bar.h"
#include "ui/studio.h"
#include "ui/studio_pages_dx.h"
#include "ui/scene_picker.h"
#include "ui/scene_layout.h"
#include "ui/scene_animation.h"
#include "ui/live_resample.h"
#include "ui/extreme_splash.h"
#include "ui/brand_graphics.h"

#include <algorithm>
#include <string>

#include "songcore/chords.h"
#include "songcore/scales.h"
#include "ui/clipboard.h"
#include "ui/helpers.h"
#include "ui/style.h"
#include "ui/modules/fx_helper_overlay.h"
#include "ui/modules/instrument_picker_overlay.h"
#include "ui/modules/map_picker_overlay.h"
#include "ui/modules/render_dialog.h"
#include "ui/song_pointer.h"

namespace pt::ui {

namespace {


// Is an overlay drawn in the editor's place? ⚠️ Mirrors `draw_editor`'s ifs: a new overlay there goes
// here too, or `has_falling_meters` holds the redraw open for ever.
bool editor_overlay_up(const AppState& s) {
    return s.eq.isOpen || theme_editor_up(s);
}

bool phrase_overview_visible(const AppState& s) {
    return s.project && s.currentScreen == ScreenType::PHRASE && !editor_overlay_up(s) &&
           s.phraseOverview != PhraseOverview::AUDIO && s.currentPhrase >= 0 &&
           static_cast<size_t>(s.currentPhrase) < s.project->phrases.size();
}

// Is the strip showing the screen's own view instead of the oscilloscope?
bool own_strip_view(const AppState& s) {
    return phrase_overview_visible(s) || (s.project && strip_view_on(s) && !editor_overlay_up(s));
}
}  // namespace

void TrackerLayout::draw(Canvas& c, const AppState& s) {
    c.set_appearance(s.theme, s.settings.fontStyle);
    c.clear_cursor_mark();
    const int page = s.scenePicker >= 0 ? 3000 : s.studioOpen ? 1000 + s.studioTab : static_cast<int>(s.currentScreen);
    c.set_clock(s.animationMs, s.settings.motion != MOTION_OFF, page);
    // Motion switched off (or no clock): effects already under way end at once, not when they run out.
    if (s.animationMs == 0 || !s.settings.motion) {
        statusUntil_ = railUntil_ = selectorUntil_ = 0;
        std::fill(std::begin(railStart_), std::end(railStart_), uint64_t{0});
    }
    const bool dx = s.settings.look != LOOK_OLD;
    big_.skip();
    if(s.splashProgress>=0){if(dx)draw_splash_dx(c,s);else if(s.settings.motion==MOTION_SHOW)draw_extreme_splash(c,s.theme,s.splashProgress);else draw_mark_splash(c,s.theme);return;}
    if(s.attractActive){if(dx)draw_attract_dx(c,s,s.animationMs-s.attractStarted);else demo_fx::draw_attract(c,s,s.animationMs-s.attractStarted);return;}
    if(s.showActive){if(s.settings.look==LOOK_OLD)demo_fx::draw_show(c,s,&showPeaks_);else demo_fx::draw_show_dx(c,s,&showPeaks_);return;}
    const bool big = dx && s.settings.lookSize > 1;
    if(s.localSampleRange.isOpen&&!big){
        // A 640-wide screen, centred on a wide canvas; it paints the whole background itself.
        if(dx)draw_sample_range_dx(c,s);
        else{const Canvas::OriginScope inMiddle(c, wide_dx());draw_local_sample_range(c,s.localSampleRange,s.theme);}
        if(dx)draw_loading_dx(c,s);else draw_loading_strip(c,s.loading,s.theme);return;}
    // The bigger sizes draw the same page on a sheet and show the part round the cursor (ui/big_view.h).
    // shortcut: the Studio's own reading pages have no cursor to scroll by, so they stay whole at X1; give them a scroll
    // of their own when they are to grow.
    const bool reading = s.studioOpen && (s.studioHelp || (s.studioTab == 5 && s.drumLab.showHelp) || (s.studioTab == 7 && s.sourceSampler.showHelp));
    if (big && !reading && s.scenePicker < 0 && (s.studioOpen || s.currentScreen != ScreenType::VISUALIZER)) {
        Canvas& sheet = big_.begin(c, s, s.settings.lookSize + 1, page);
        sheet.set_appearance(s.theme, s.settings.fontStyle);
        sheet.clear_cursor_mark();
        sheet.set_clock(s.animationMs, s.settings.motion != MOTION_OFF, page);
        paint(sheet, s);
        big_.end();
        bigUntil_ = sheet.tweening(s.animationMs) ? s.animationMs + 1 : 0;
        return;
    }
    paint(c, s);
}

void TrackerLayout::paint(Canvas& c, const AppState& s) {
    const bool dx = s.settings.look != LOOK_OLD;
    if (s.localSampleRange.isOpen) {   // at the bigger sizes
        draw_sample_range_dx(c, s);
    } else if (s.scenePicker >= 0) {
        // A 640-wide screen, centred like the Studio.
        const Canvas::OriginScope inMiddle(c, wide_dx());
        draw_scene_picker(c, s.scenePicker, s.theme, s.settings.motion == MOTION_SHOW ? s.animationMs : 0);
    } else if (draw_sounds_dx(c, s)) {
    } else if (draw_studio_dx(c, s)) {   // every page of the Studio in the new look
        if (!draw_dialogs_dx(c, s) && s.qwerty.isOpen) qwerty_.draw(c, s.qwerty, s.theme);
    } else if (s.studioOpen) {
        // As the sample range: centred, painting the whole background itself.
        const Canvas::OriginScope inMiddle(c, wide_dx());
        draw_studio(c, s);
        if (!draw_dialogs_dx(c, s) && s.qwerty.isOpen) qwerty_.draw(c, s.qwerty, s.theme);
    } else {
        draw_frame(c, s);
    }
    if (!c.hints || !c.hints->box) {   // a glide from the page to a box would widen the box's shape
        apply_glide(c, s);
        apply_selector_glide(c, s);
    }
    if (!dx) draw_first_beat(c, s);   // the tutorial card, under help
    else if (s.firstBeat.active) draw_first_beat_dx(c, s);

    if (s.project) {
        if (s.helpFull && dx) draw_help_full_dx(c, s);
        else if (s.helpFull) {
            std::string moreTitle;
            const HelpEntry* more = help_more_entry(s, moreTitle);
            helpOverlay_.draw(c, help_topic(s), s.theme, s.helpScroll, more, moreTitle.c_str());
        }
        else if (s.helpOpen && s.settings.look != LOOK_OLD) draw_help_panel_dx(c, s, help_topic(s));
        else if (s.helpOpen) helpPanel_.draw(c, help_topic(s), s.theme);
        if ((s.helpFull || s.helpOpen) && s.settings.look != LOOK_OLD) draw_help_strip_dx(c, s);
        else if (s.helpFull || s.helpOpen) draw_first_beat_help_strip(c, s);   // START: First beat
    }
    if (s.settings.look != LOOK_OLD) draw_loading_dx(c, s);
    else draw_loading_strip(c, s.loading, s.theme);
    if(dx)draw_resample_mark_dx(c,s);else draw_live_resample_indicator(c,s);
    // Last: it is reachable from Studio too, which does not draw the editor's overlays.
    if (draw_lists_dx(c, s)) return;
    draw_extra_synths(c, s.extraSynths, s.settings.extraSynths, s.theme);
    draw_audio_drivers(c, s.audioDrivers, s.theme);
    draw_trash_box(c, s.trashBox, s.theme);
}

// The cursor's highlight glides from its last cell to the new one: 120 ms, ease-out, a translucent bar
// with a bright edge over the content, while the real cursor already shows the destination. Nothing
// without a running clock (tests, stills), with Motion off, on a page change (the push covers that)
// or under a help panel.
void TrackerLayout::apply_glide(Canvas& c, const AppState& s) {
    constexpr uint64_t kGlideMs = style::FAST_MS;
    const auto mark = c.cursor_mark();
    const uint64_t now = s.animationMs;
    const int page = s.scenePicker >= 0 ? 3000 : s.studioOpen ? 1000 + s.studioTab : static_cast<int>(s.currentScreen);
    if (now == 0 || !s.settings.motion || mark.w <= 0 || s.helpOpen || s.helpFull) {
        glideHave_ = false;
        glideUntil_ = flashUntil_ = 0;
        flashVersion_ = s.projectVersion;
        return;
    }
    // An edit landed (the project changed) while the cursor stayed: its cell flashes for 150 ms.
    constexpr uint64_t kFlashMs = style::FLASH_MS;
    if (flashVersion_ >= 0 && s.projectVersion != flashVersion_ && glideHave_ && page == glidePage_) {
        flashStart_ = now;
        flashUntil_ = now + kFlashMs;
    }
    flashVersion_ = s.projectVersion;
    if (flashUntil_ > now) {
        const float p = float(now - flashStart_) / float(kFlashMs);
        const float a = .38f * (1.f - p) * (1.f - p);
        const DxLook l = make_look(s.settings);
        if (s.settings.look == LOOK_OLD || !theme_parts(l.kind).edit_flash(c, l, mark.x, mark.y, mark.w, mark.h, a))
            c.fill_rect(mark.x, mark.y, mark.w, mark.h, with_alpha(s.theme.textValue, a));
    }
    const auto same = [](const Canvas::Rect& a, const Canvas::Rect& b) {
        return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
    };
    const auto at = [&](float t) {
        const auto lerp = [t](int a, int b) { return a + static_cast<int>(std::lround((b - a) * t)); };
        return Canvas::Rect{lerp(glideFrom_.x, glideTarget_.x), lerp(glideFrom_.y, glideTarget_.y),
                            lerp(glideFrom_.w, glideTarget_.w), lerp(glideFrom_.h, glideTarget_.h)};
    };
    const auto eased = [&](uint64_t time) {
        const float p = std::min(1.f, float(time - glideStart_) / float(kGlideMs));
        return 1.f - (1.f - p) * (1.f - p) * (1.f - p);
    };
    if (!glideHave_ || page != glidePage_) {
        glideHave_ = true;
        glidePage_ = page;
        glideTarget_ = glideFrom_ = mark;
        glideUntil_ = 0;
        return;
    }
    if (!same(mark, glideTarget_)) {
        glideFrom_ = glideUntil_ > now ? at(eased(now)) : glideTarget_;   // from wherever it is now
        glideTarget_ = mark;
        glideStart_ = now;
        glideUntil_ = now + kGlideMs;
    }
    if (glideUntil_ <= now) return;
    const float e = eased(now);
    const auto r = at(e);
    if (same(r, glideTarget_)) return;
    const Argb ink = s.theme.rowCursor;
    const float fade = 1.f - e * .7f;
    if (s.settings.look != LOOK_OLD) {
        const DxLook l = make_look(s.settings);
        if (theme_parts(l.kind).cursor_trail(c, l, r.x, r.y, r.w, r.h, fade)) return;
    }
    c.fill_rect(r.x, r.y, r.w, r.h, with_alpha(ink, .30f * fade));
    c.fill_rect(r.x, r.y, r.w, 1, with_alpha(ink, .85f * fade));
    c.fill_rect(r.x, r.y + r.h - 1, r.w, 1, with_alpha(ink, .85f * fade));
}

// A selector's highlight (Studio tabs, the screen map) glides 120 ms, ease-out, from the entry it
// left to the new one, while the page behind it changes. Like the cursor glide: a translucent bar
// over the content, the real highlight already at the destination; nothing without a clock, with
// Motion off, or between two different selectors.
void TrackerLayout::apply_selector_glide(Canvas& c, const AppState& s) {
    constexpr uint64_t kSelectorMs = style::FAST_MS;
    const auto mark = c.selector_mark();
    const uint64_t now = s.animationMs;
    if (now == 0 || !s.settings.motion || mark.id < 0 || mark.at.w <= 0 || mark.id != selectorId_) {
        selectorId_ = now == 0 || !s.settings.motion ? -1 : mark.id;
        selectorFrom_ = selectorTarget_ = mark.at;
        selectorUntil_ = 0;
        return;
    }
    const auto same = [](const Canvas::Rect& a, const Canvas::Rect& b) {
        return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
    };
    const auto at = [&](float t) {
        const auto lerp = [t](int a, int b) { return a + static_cast<int>(std::lround((b - a) * t)); };
        return Canvas::Rect{lerp(selectorFrom_.x, selectorTarget_.x), lerp(selectorFrom_.y, selectorTarget_.y),
                            lerp(selectorFrom_.w, selectorTarget_.w), lerp(selectorFrom_.h, selectorTarget_.h)};
    };
    const auto eased = [&](uint64_t time) {
        const float p = std::min(1.f, float(time - selectorStart_) / float(kSelectorMs));
        return 1.f - (1.f - p) * (1.f - p) * (1.f - p);
    };
    if (!same(mark.at, selectorTarget_)) {
        selectorFrom_ = selectorUntil_ > now ? at(eased(now)) : selectorTarget_;   // from wherever it is now
        selectorTarget_ = mark.at;
        selectorStart_ = now;
        selectorUntil_ = now + kSelectorMs;
    }
    if (selectorUntil_ <= now) return;
    const float e = eased(now);
    const auto r = at(e);
    if (same(r, selectorTarget_)) return;
    const Argb ink = s.theme.rowCursor;
    const float fade = 1.f - e * .6f;
    c.fill_rect(r.x, r.y, r.w, r.h, with_alpha(ink, .32f * fade));
    c.fill_rect(r.x, r.y + r.h - 2, r.w, 2, with_alpha(ink, .9f * fade));
}

namespace {

// The phrase, if any, track `track` plays at `songRow` / `chainRow`: −1 when there is none.
int phrase_at(const songcore::Project& p, int track, int songRow, int chainRow) {
    if (track < 0 || track >= static_cast<int>(p.tracks.size())) return -1;
    const auto& refs = p.tracks[static_cast<size_t>(track)].chainRefs;
    if (songRow < 0 || songRow >= static_cast<int>(refs.size())) return -1;
    const int chain = refs[static_cast<size_t>(songRow)];
    if (chain < 0 || chain >= static_cast<int>(p.chains.size())) return -1;
    const int phrase = songcore::chain_phrase_ref(p.chains[static_cast<size_t>(chain)], chainRow);
    return phrase < static_cast<int>(p.phrases.size()) ? phrase : -1;
}

// Wide mode's PHRASE side view (specs/wide-mode.md): the note each other track plays on the same
// step, greyed, row by row beside the phrase, in `x`..`x + w`. View only: the cursor never enters.
// Without a song cell (NAV = POOL) there is nothing to line up with, so every row shows `---`.
void draw_phrase_side_view(Canvas& c, const AppState& s, int x, int w, int y) {
    const Theme& t = s.theme;
    const songcore::Project& p = *s.project;
    const songcore::Phrase& phrase = p.phrases[static_cast<size_t>(s.currentPhrase)];
    const bool songCell = s.settings.navSongRelative;
    const int mine = songCell ? pointer_track(s) : -1;
    const int songRow = songCell ? pointer_song_row(s) : -1;
    const int chainRow = songCell ? pointer_chain_row(s) : -1;

    int tracks[7];
    int count = 0;
    for (int track = 0; track < 8 && count < 7; ++track)
        if (track != mine) tracks[count++] = track;
    const int stride = w / 7;
    const int headerY = style::row_y(y, 1) + 6;   // the phrase's own header row
    const int firstRowY = y + style::BODY_TOP + ROW_HEIGHT;
    const Argb ink = with_alpha(t.textValue, .55f);
    style::title_ground(c, x, y, w, t);
    style::label(c, "OTHER TRACKS", x + 4, y, t.textParam);

    for (int k = 0; k < count; ++k) {
        const int colX = x + k * stride;
        style::small(c, std::to_string(tracks[k] + 1), colX + 4, headerY, t.textParam);
        const int other = phrase_at(p, tracks[k], songRow, chainRow);
        for (int i = 0; i < static_cast<int>(phrase.steps.size()); ++i) {
            const int rowY = firstRowY + i * ROW_HEIGHT;
            if (k == 0) c.fill_rect(x, rowY, w, ROW_HEIGHT, row_bg_color(i, t));
            const songcore::Phrase* op = other >= 0 ? &p.phrases[static_cast<size_t>(other)] : nullptr;
            const bool plays = op && i < static_cast<int>(op->steps.size()) &&
                               op->steps[static_cast<size_t>(i)].note.pitch != -1;
            c.draw_label(plays ? note_name(op->steps[static_cast<size_t>(i)].note) : std::string("---"),
                         colX + 4, rowY + 6, plays ? ink : t.textEmpty, style::SMALL);
        }
    }
}

// Wide mode's peek (specs/wide-mode.md): on SONG the chain under the cursor (PH, TSP), on CHAIN the
// phrase under the cursor (NOTE, VOL, INST), row by row beside the editor. View only.
void draw_peek(Canvas& c, const AppState& s, int x, int w, int y) {
    const Theme& t = s.theme;
    const songcore::Project& p = *s.project;
    const bool song = s.currentScreen == ScreenType::SONG;
    const int track = s.cursorColumn - 1;

    int id = -1;   // the chain (SONG) or phrase (CHAIN) under the cursor; range-checked
    if (song) {
        if (track >= 0 && track < static_cast<int>(p.tracks.size())) {
            const auto& refs = p.tracks[static_cast<size_t>(track)].chainRefs;
            if (s.cursorRow >= 0 && s.cursorRow < static_cast<int>(refs.size())) id = refs[static_cast<size_t>(s.cursorRow)];
        }
        if (id >= static_cast<int>(p.chains.size())) id = -1;
    } else if (s.currentChain >= 0 && s.currentChain < static_cast<int>(p.chains.size())) {
        id = songcore::chain_phrase_ref(p.chains[static_cast<size_t>(s.currentChain)], s.cursorRow);
        if (id >= static_cast<int>(p.phrases.size())) id = -1;
    }

    const int headerY = style::row_y(y, 1);
    style::title_ground(c, x, y, w, t);
    const int firstRowY = y + style::BODY_TOP + ROW_HEIGHT;
    style::label(c, std::string(song ? "CHAIN " : "PHRASE ") + (id >= 0 ? hex2(id) : "--"), x + 4, y,
                 id >= 0 ? ref_color(t, id) : t.textEmpty);
    if (song) {
        style::label(c, "PH", x + 34, headerY, t.textParam);
        style::label(c, "TSP", x + 70, headerY, t.textParam);
    } else {
        style::label(c, "NOTE", x + 34, headerY, t.textParam);
        style::label(c, "VOL", x + 82, headerY, t.textParam);
        style::label(c, "INST", x + 118, headerY, t.textParam);
    }

    const Argb ink = with_alpha(t.textValue, .7f);
    for (int i = 0; i < 16; ++i) {
        const int rowY = firstRowY + i * ROW_HEIGHT;
        c.fill_rect(x, rowY, w, ROW_HEIGHT, row_bg_color(i, t));
        style::label(c, hex2(i), x + 4, rowY, i % 4 == 0 ? t.textParam : t.textEmpty);
        if (id < 0) continue;
        if (song) {
            const auto& chain = p.chains[static_cast<size_t>(id)];
            const int phrase = songcore::chain_phrase_ref(chain, i);
            style::label(c, phrase >= 0 ? hex2(phrase) : std::string("--"), x + 34, rowY,
                         phrase >= 0 ? ref_color(t, phrase) : t.textEmpty);
            if (phrase >= 0 && i < static_cast<int>(chain.transposeValues.size()))
                style::label(c, hex2(chain.transposeValues[static_cast<size_t>(i)] & 0xFF), x + 70, rowY, ink);
        } else {
            const auto& steps = p.phrases[static_cast<size_t>(id)].steps;
            if (i >= static_cast<int>(steps.size())) continue;
            const auto& st = steps[static_cast<size_t>(i)];
            const bool plays = songcore::step_has_note(st);
            style::label(c, st.note.pitch != -1 ? note_name(st.note) : std::string("---"), x + 34, rowY,
                         st.note.pitch != -1 ? ink : t.textEmpty);
            if (plays) {
                style::label(c, hex2(st.volume & 0xFF), x + 82, rowY, ink);
                style::label(c, hex2(st.instrument & 0xFF), x + 118, rowY, inst_color(t, st.instrument));
            }
        }
    }
}

ProjectState project_state(const AppState& s);
SettingsState settings_state(const AppState& s);

MidiState    midi_state(const AppState& s);
MidiMapState midi_map_state(const AppState& s);

}  // namespace

static bool chord_hint(const AppState& s, std::string& head, std::string& notes);

void TrackerLayout::draw_frame(Canvas& c, const AppState& s) {
    set_look_track(s.project ? pointer_track(s) : 0);
    if (s.settings.look == LOOK_OLD) c.surface_rect(0, 0, DESIGN_W, DESIGN_H, s.theme.background);
    else c.fill_rect(0, 0, DESIGN_W, DESIGN_H, make_look(s.settings).backdrop());

    if (!s.project) return;

    if (s.themePicker.isOpen && theme_editor_up(s)) {
        draw_theme_picker(c, s);
        draw_overlays(c, s);
        return;
    }
    // The new look draws its screens itself (ui/screens_dx.cpp, ui/screens_dx_settings.cpp).
    stripDrawn_ = false;
    bool drawn = draw_screen_dx(c, s);
    if (drawn) {
        // The strip stands in the title line, in the colour of the track the screen belongs to.
        const Rect at = c.strip_mark();
        // At rest the title line is empty; it holds the strip while something sounds.
        const bool sounds = s.isPlaying || s.previewLaneActive || s.currentScreen == ScreenType::VISUALIZER ||
                            (s.waveform && std::any_of(s.waveform, s.waveform + WAVEFORM_SIZE, [](float v) { return std::fabs(v) > .0005f; }));
        if (at.w >= 96 && !s.eq.isOpen && sounds) {
            const DxLook look = make_look(s.settings);
            DxLook worn = look;
            worn.lit = false;   // the colours the screen wears, not the palette's
            Theme t = look.lit ? theme_from_look(worn, s.theme.visualizerType) : s.theme;
            t.vizWave = look.track(std::max(0, pointer_track(s)));
            t.rowCursor = t.textTitle;
            if (s.currentScreen == ScreenType::VISUALIZER) draw_visualizer_screen(c, s, at, t);
            else if (s.theme.visualizerType != VisualizerType::SCOPE || phrase_overview_visible(s) ||
                     !theme_parts(look.kind).scope(c, look, at, s.waveform, WAVEFORM_SIZE, t.vizWave))
                draw_scope_strip(c, s, {at.x, at.y, at.w, at.h, true}, t);
            stripDrawn_ = true;
        }
        std::string head, notes;
        const std::string chord = s.fillHeld && s.isPlaying ? "FILL" : chord_hint(s, head, notes) ? head + "  " + notes : "";
        draw_status_dx(c, s, chord, chord.empty() ? status_motion(s) : StatusMotion{});
    }
    if (!drawn && s.settings.look != LOOK_OLD && !s.eq.isOpen && !theme_editor_up(s)) {
        drawn = true;
        if (s.currentScreen == ScreenType::SETTINGS) draw_settings_dx(c, s, settings_state(s));
        else if (s.currentScreen == ScreenType::PROJECT) draw_project_dx(c, s, project_state(s));
        else if (s.currentScreen == ScreenType::FILE_BROWSER) draw_files_dx(c, s);
        else if (s.currentScreen == ScreenType::MIDI) draw_midi_dx(c, s, midi_state(s));
        else if (s.currentScreen == ScreenType::MIDI_MAP) draw_midi_map_dx(c, s, midi_map_state(s));
        else if (s.currentScreen == ScreenType::SAMPLE_EDITOR) draw_sampler_dx(c, s);
        else drawn = false;
    }
    if (drawn) {
        draw_overlays(c, s);
        return;
    }

    if (full_screen_module(s)) {
        draw_full_screen(c, s);
        return;
    }

    const auto scene = scene_layout(s.theme);
    // VI fills the whole main area beside the rail (in 4:3 that is the editors' own width). Wide mode's only
    // link to the VI screen (roadmap 3): without VI, `vi` is false and the rest stands as it is.
    const bool vi = s.currentScreen == ScreenType::VISUALIZER && !s.eq.isOpen && !theme_editor_up(s);
    const int editorWidth = vi ? main_area_width() : EDITOR_CLIP_RIGHT - SIDE_SPACER;
    // The editor sits right beside the rail; wide mode's spare space is always on its right.
    const int editorX = scene.railLeft ? (vi ? DESIGN_W : DESIGN_W_4_3) - SIDE_SPACER - editorWidth : SIDE_SPACER;
    // The key bar takes its height from the top strip, so every screen keeps all its rows (phase B2).
    const int barH    = key_bar_shown(s) ? KEY_BAR_H : 0;
    const int scopeH  = OscilloscopeModule::HEIGHT - barH;
    const int editorY = scene.scopeBottom ? SCREEN_SPACER : EDITOR_Y - barH;
    const int scopeY = scene.scopeBottom ? DESIGN_H - barH - SCREEN_SPACER - scopeH : SCREEN_SPACER;

    draw_scope_strip(c, s, {SIDE_SPACER, scopeY, scope_width(), scopeH}, s.theme);
    draw_editor(c, s, editorX, editorY, editorWidth);
    // Wide mode's side views (PHRASE: the other tracks; SONG / CHAIN: a peek one level down), in the
    // spare space right of the editor, whichever side the rail is on.
    if (DESIGN_W > DESIGN_W_4_3 && !s.eq.isOpen && !theme_editor_up(s)) {
        constexpr int gap = 6;
        const int sideX = editorX + editorWidth + gap;
        const int sideW = (scene.railLeft ? DESIGN_W - SIDE_SPACER : right_bar_x()) - gap - sideX;
        if (s.currentScreen == ScreenType::PHRASE) draw_phrase_side_view(c, s, sideX, sideW, editorY);
        if (s.currentScreen == ScreenType::SONG || s.currentScreen == ScreenType::CHAIN)
            draw_peek(c, s, sideX, sideW, editorY);
    }

    c.stroke_rect(SIDE_SPACER, scopeY, scope_width(), scopeH, s.theme.textEmpty);

    if (s.theme.sceneChrome) {
        const Argb frame = with_alpha(s.theme.textTitle, .44f);
        c.scene_edge(SIDE_SPACER, scopeY, scope_width(), scopeH, frame);
        c.scene_edge(editorX - 3, editorY - 2, editorWidth + 6, DESIGN_H - EDITOR_Y - 4, frame);
    }
    draw_track_rail(c, s, scene.railLeft ? SIDE_SPACER : right_bar_x(), editorY, scene.railLeft);

    const int statusY = editorY + style::STATUS_TOP;
    const int infoW = draw_selection_clipboard(c, s, editorX + editorWidth - 4, statusY);
    draw_status_line(c, s, editorX + SIDE_SPACER, statusY, editorWidth - SIDE_SPACER - 4 - infoW);
    // The editor is the page; title, scope and track rail stay while it changes (shell/app.cpp).
    c.mark_stage(editorX - 3, editorY - 2, editorWidth + 6, DESIGN_H - EDITOR_Y - 4);

    if (key_bar_shown(s)) draw_key_bar(c, s, 0, DESIGN_W);
    draw_overlays(c, s);
}

// ─── The file browser and sample editor: full screen, no furniture ───────────────────────────────
void TrackerLayout::draw_full_screen(Canvas& c, const AppState& s) {
    const Theme& t = s.theme;
    if (s.currentScreen == ScreenType::FILE_BROWSER) {
        fileBrowser_.draw(c, 0, 0, s.fileBrowser, t);
    } else {
        sampleEditor_.draw(c, 0, 0, s.sampleEditor, t);
        if (s.project) draw_stretch_editor(c, s.sampleEditor, s.project->tempo, t);
    }
    if (draw_dialogs_dx(c, s)) return;
    if (s.qwerty.isOpen) qwerty_.draw(c, s.qwerty, t);
    // A question asked from the browser (REPAIR_SONG, M8_IMPORT) is drawn over it, or it would be
    // answered blind.
    draw_confirm_dialog(c, s.confirm, t);
}

namespace {
const songcore::Instrument& current_instrument(const AppState& s);
TableState table_state(const AppState& s);
ScaleState scale_state(const AppState& s);
}  // namespace

// ─── The oscilloscope or the screen's own view ──────────────────────────────────────────────────────────
void TrackerLayout::draw_scope_strip(Canvas& c, const AppState& s, const StripFrame& f, const Theme& t) {
    if (phrase_overview_visible(s)) {
        PhraseOverviewState view{s.project->phrases[static_cast<size_t>(s.currentPhrase)],
                                 s.playheads, t, s.phraseOverview, s.cursorRow};
        view.height  = f.height;
        view.width   = f.width;
        view.project = s.project;
        view.plain   = f.plain;
        if (s.selection.active) {
            const auto bounds = s.selection.bounds();
            view.selectedFirst = bounds.topLeftRow;
            view.selectedLast = bounds.bottomRightRow;
        }
        phraseEditor_.draw_overview(c, f.x, f.y, view);
        return;
    }
    if (own_strip_view(s)) {
        const int modSlot = s.modCursorPair * 2 + s.modCursorSide;
        switch (s.currentScreen) {
            case ScreenType::SONG:
                draw_song_strip(c, f, t, *s.project, s.songScrollPosition + s.cursorRow, s.cursorColumn, s.playheads);
                return;
            case ScreenType::CHAIN:
                if (f.plain) {   // the phrase under the cursor, as PHRASE draws it, moved by its TSP
                    const auto& chains = s.project->chains;
                    if (s.currentChain < 0 || static_cast<size_t>(s.currentChain) >= chains.size()) return;
                    const songcore::Phrase row = chain_row_phrase(*s.project, chains[static_cast<size_t>(s.currentChain)], s.cursorRow);
                    if (row.steps.empty()) return;
                    TrackPlayhead heads[8];
                    for (int i = 0; i < 8; ++i)   // only what plays this row of the chain
                        if (s.playheads[i].chainId == s.currentChain && s.playheads[i].chainRow == s.cursorRow) heads[i] = s.playheads[i];
                    PhraseOverviewState view{row, heads, t, PhraseOverview::NOTES};
                    view.height = f.height, view.width = f.width, view.project = s.project, view.plain = true, view.cursor = false;
                    phraseEditor_.draw_overview(c, f.x, f.y, view);
                    return;
                }
                draw_chain_strip(c, f, t, *s.project, s.currentChain, s.cursorRow, s.playheads);
                return;
            case ScreenType::INSTRUMENT:
                draw_sample_strip(c, f, t, {current_instrument(s), s.stripWave, s.stripFrames, s.stripPosition});
                return;
            case ScreenType::MODS:
                draw_mod_strip(c, f, t, current_instrument(s).modSlots[static_cast<size_t>(modSlot)], modSlot, s.stripMod);
                return;
            case ScreenType::TABLE: draw_table_strip(c, f, table_state(s), t); return;
            case ScreenType::SCALE: draw_scale_strip(c, f, scale_state(s), t); return;
            default: break;
        }
    }

    OscilloscopeState scope = scope_state(s);
    scope.theme = t;
    oscilloscope_.draw_sized(c, f.x, f.y, f.width, f.height, scope);
}

// What the visualizer is handed, the strip's and VI's alike.
OscilloscopeState TrackerLayout::scope_state(const AppState& s) {
    const Theme& t = s.theme;
    OscilloscopeState os;
    os.waveform = s.waveform;
    os.theme    = t;
    os.playing     = s.isPlaying && s.settings.motion;
    os.scenes      = s.settings.motion == MOTION_SHOW;
    os.animationMs = s.animationMs;
    os.bpm         = s.project ? songcore::tempo_in_force(*s.project) : 120;

    const bool isOctaFull = (t.visualizerType == VisualizerType::OCTA_FULL);
    const bool isOcta     = (t.visualizerType == VisualizerType::OCTA);
    if (isOcta || isOctaFull || t.visualizerType == VisualizerType::COPPER) {
        os.trackWaveforms = s.trackWaveforms;
        if (t.visualizerType == VisualizerType::COPPER) os.activeTrackMask = s.trackMask & 0xFF;
    }

    // OCTA_FULL shows all eight lanes; OCTA the tracks that have played, plus the preview lane when stopped.
    if (isOctaFull) {
        os.activeTrackMask = 0xFF;
    } else if (isOcta) {
        os.activeTrackMask = s.trackMask & 0xFF;
        if (!s.isPlaying && s.previewLaneActive) os.activeTrackMask |= (1 << PREVIEW_LANE);
    }

    if (t.visualizerType == VisualizerType::SPECTRUM ||
        t.visualizerType == VisualizerType::SPECTRUM_PEAKS) {
        os.spectrum = s.spectrum;
    }
    return os;
}

// VI: the visualizer across the main area, redrawn for its size; the style's name fades in after a change.
void TrackerLayout::draw_visualizer_screen(Canvas& c, const AppState& s, const Canvas::Rect& r, const Theme& t) {
    const int x = r.x, y = r.y, w = r.w;
    OscilloscopeState scope = scope_state(s);
    scope.theme = t;
    const DxLook look = make_look(s.settings);
    if (s.settings.look != LOOK_OLD) scope.look = &look;
    visualizer_.draw_sized(c, x, y, w, r.h, scope);
    if (s.vizNameUntilMs <= s.animationMs) return;
    const float a = std::min(1.f, float(s.vizNameUntilMs - s.animationMs) / float(style::FADE_MS));   // fades at the end
    const auto& names = SettingsModule::visualizer_names();
    const int i = std::clamp(static_cast<int>(s.theme.visualizerType), 0, static_cast<int>(names.size()) - 1);
    const std::string& name = names[static_cast<size_t>(i)];
    if (s.settings.look != LOOK_OLD) {
        const DxLook l = make_look(s.settings);
        const ThemeParts& p = theme_parts(l.kind);
        const int wide = p.text_width(l, name, 18);
        c.fill_rect(x + (w - wide) / 2 - 12, y + 12, wide + 24, 31, with_alpha(l.pal.panel, a));
        p.text(c, l, name, x + (w - wide) / 2, y + 20, with_alpha(l.pal.text, a), 18);
        return;
    }
    const int tw = Canvas::text_width(name, 2, 3);
    c.fill_rect(x + (w - tw) / 2 - 10, y + 12, tw + 20, 27, with_alpha(s.theme.background, .85f * a));
    c.draw_text(name, x + (w - tw) / 2, y + 18, with_alpha(s.theme.textTitle, a), 2, 3);
}

// ─── What each screen's module is handed ─────────────────────────────────────────────────────────

namespace {

const songcore::Instrument& current_instrument(const AppState& s) {
    return s.project->instruments[static_cast<size_t>(s.currentInstrument)];
}

PhraseEditorState phrase_state(const AppState& s) {
    const songcore::Project& p = *s.project;
    PhraseEditorState ps{p.phrases[static_cast<size_t>(s.currentPhrase)]};
    ps.cursorRow      = s.cursorRow;
    ps.cursorColumn   = s.cursorColumn;
    std::copy(std::begin(s.playheads), std::end(s.playheads), std::begin(ps.playheads));
    ps.selectionMode  = s.selection_mode();
    ps.isCellSelected = [&s](int row, int col) { return s.is_cell_selected(row, col); };
    ps.theme          = s.theme;
    ps.project        = &p;   // whether an AUS/AUF cell is live depends on every walk
    // Under NAV = SONG, the chain row and song cell the phrase is seen through; −1 under POOL.
    if (s.settings.navSongRelative) {
        ps.viaChain    = s.currentChain;
        ps.viaChainRow = pointer_chain_row(s);
        ps.songRow     = pointer_song_row(s);
        ps.songTrack   = pointer_track(s);
    }
    return ps;
}

ChainEditorState chain_state(const AppState& s) {
    ChainEditorState cs{s.project->chains[static_cast<size_t>(s.currentChain)]};
    cs.cursorRow      = s.cursorRow;
    cs.cursorColumn   = s.cursorColumn;
    std::copy(std::begin(s.playheads), std::end(s.playheads), std::begin(cs.playheads));
    cs.selectionMode  = s.selection_mode();
    cs.isCellSelected = [&s](int row, int col) { return s.is_cell_selected(row, col); };
    cs.theme          = s.theme;
    if (s.settings.navSongRelative) {
        cs.songRow   = pointer_song_row(s);
        cs.songTrack = pointer_track(s);
    }
    return cs;
}

SongEditorState song_state(const AppState& s) {
    SongEditorState ss{*s.project};
    ss.cursorRow      = s.cursorRow;
    ss.cursorTrack    = s.cursorColumn;
    ss.scrollPosition = s.songScrollPosition;
    std::copy(std::begin(s.playheads), std::end(s.playheads), std::begin(ss.playheads));
    ss.liveMode       = s.liveMode;
    std::copy(std::begin(s.liveQueue), std::end(s.liveQueue), std::begin(ss.liveQueue));
    ss.blinkPhaseMs   = s.blinkPhaseMs;
    ss.selectionMode  = s.selection_mode();
    ss.isCellSelected = [&s](int row, int col) { return s.is_cell_selected(row, col); };
    ss.theme          = s.theme;
    return ss;
}

TableState table_state(const AppState& s) {
    TableState ts{s.project->tables[static_cast<size_t>(s.currentTable)]};
    ts.cursorRow    = s.tableCursorRow;
    ts.cursorColumn = s.tableCursorColumn;
    for (int l = 0; l < TABLE_LANES; ++l) ts.playbackRows[l] = s.tablePlaybackRows[l];
    // The instrument's tic rate: one table can run at two speeds under two instruments.
    ts.ticRate        = current_instrument(s).tableTicRate;
    ts.selectionMode  = s.selection_mode();
    ts.isCellSelected = [&s](int row, int col) { return s.is_cell_selected(row, col); };
    ts.theme          = s.theme;
    return ts;
}

GrooveState groove_state(const AppState& s) {
    GrooveState gs{s.project->grooves[static_cast<size_t>(s.currentGroove)]};
    gs.cursorRow    = s.grooveCursorRow;
    gs.cursorColumn = s.grooveCursorColumn;
    gs.panelRow     = s.groovePanelRow;
    gs.panelColumn  = s.groovePanelColumn;
    gs.quantize     = s.grooveQuantize;
    gs.theme        = s.theme;
    return gs;
}

ChordState chord_state(const AppState& s) {
    ChordState cs{s.project->chords[static_cast<size_t>(s.currentChord)]};
    cs.slot         = s.currentChord;
    cs.voicing      = s.chordVoicing;
    cs.sound        = s.chordSound;
    cs.usedOn       = chord_usage(*s.project, s.currentChord);
    cs.keyCursor    = s.chordKeyCursor;
    cs.scaleMask    = chord_scale_mask(*s.project);
    cs.cursorRow    = s.chordCursorRow;
    cs.cursorColumn = s.chordCursorColumn;
    cs.theme        = s.theme;
    return cs;
}

ScaleState scale_state(const AppState& s) {
    ScaleState cs{s.project->scales[static_cast<size_t>(s.currentScale)]};
    cs.key          = s.project->scaleKey;
    cs.cursorRow    = s.scaleCursorRow;
    cs.cursorColumn = s.scaleCursorColumn;
    // The pitch classes sounding now, from the voices (the sequencer runs ahead), all tracks in one mask.
    for (int i = 0; i < 8; ++i) {
        const songcore::Note n = s.trackNotes[i];
        if (n == songcore::Note::EMPTY()) continue;
        const int midi = songcore::note_to_midi(n);
        if (midi >= 0) cs.soundingMask |= 1u << songcore::scale_mod12(midi);
    }
    cs.theme = s.theme;
    return cs;
}

InstrumentEditorState instrument_state(const AppState& s) {
    InstrumentEditorState is{current_instrument(s)};
    is.cursorRow     = s.instrumentCursorRow;
    is.cursorColumn  = s.instrumentCursorColumn;
    is.sfPresetName  = s.sfPresetName;
    is.sfPresetCount = s.sfPresetCount;
    is.sfPresetIndex = s.sfPresetIndex;
    is.theme         = s.theme;
    return is;
}

InstrumentPoolState pool_state(const AppState& s) {
    InstrumentPoolState ps{*s.project};
    ps.selectedInstrument = s.currentInstrument;   // its cursor ROW is the selected instrument itself
    ps.cursorColumn       = s.poolCursorColumn;
    ps.sampleRamBytes     = s.sampleRamBytes;
    ps.caps               = s.caps;
    ps.theme              = s.theme;
    return ps;
}

ModulationState mods_state(const AppState& s) {
    ModulationState ms{current_instrument(s)};
    ms.cursorRow  = s.modCursorRow;
    ms.cursorPair = s.modCursorPair;
    ms.cursorSide = s.modCursorSide;
    ms.theme      = s.theme;
    return ms;
}

MixerState mixer_state(const AppState& s) {
    MixerState xs{*s.project};
    xs.cursorColumn   = s.mixerCursorColumn;
    xs.mixerMasterRow = s.mixerMasterRow;
    xs.trackPeaks     = s.trackPeaks;
    xs.masterPeaks    = s.masterPeaks;
    xs.masterMaximum  = s.masterMaximum;
    xs.limiterInputMaximum = s.limiterInputMaximum;
    xs.reverbPeaks    = &s.sendPeaks[0];
    xs.delayPeaks     = &s.sendPeaks[2];
    xs.peaksVersion   = s.peaksVersion;
    xs.theme          = s.theme;
    return xs;
}

EffectState effects_state(const AppState& s) {
    EffectState es{*s.project};
    es.cursorRow = s.effectsCursorRow;
    es.theme     = s.theme;
    return es;
}

ProjectState project_state(const AppState& s) {
    ProjectState prs{*s.project};
    prs.cursorRow      = s.projectCursorRow;
    prs.cursorColumn   = s.projectCursorColumn;
    prs.isRendering    = s.isRendering;
    prs.renderProgress = s.renderProgress;
    prs.isCollecting    = s.isCollecting;
    prs.collectProgress = s.collectProgress;
    prs.sampleRamBytes = s.sampleRamBytes;
    prs.freeRamBytes   = s.freeRamBytes;
    prs.caps           = s.caps;
    prs.theme          = s.theme;
    return prs;
}

SettingsState settings_state(const AppState& s) {
    SettingsState ss{s.settings};
    ss.cursorRow    = s.settingsCursorRow;
    ss.cursorColumn = s.settingsCursorColumn;
    ss.layoutText   = s.layoutText;
    ss.skinText     = s.skinText;
    ss.overlayText  = s.overlayText;
    ss.audioOutText = s.audioOutText;
    ss.latencyText  = s.latencyText;
    ss.appVersion   = s.appVersion;
    ss.scalingFallback = s.scalingFallback;
    ss.themeName    = s.theme.name;
    ss.caps         = s.caps;
    ss.theme        = s.theme;
    return ss;
}

MidiState midi_state(const AppState& s) {
    MidiState ms{*s.project, s.settings, s.midiDeviceNames, s.midiInDeviceNames};
    ms.lastCcChannel = s.midiInCcChannel;
    ms.clockBpm      = s.midiClockBpm;
    ms.cursorRow     = s.midiCursorRow;
    ms.cursorColumn  = s.midiCursorColumn;
    ms.deviceIndex   = s.midiDeviceIndex;
    ms.inDeviceIndex = s.midiInDeviceIndex;
    ms.outOpenName   = s.midiOutOpenName;
    ms.inOpenName    = s.midiInOpenName;
    ms.autoOffsetMs  = s.midiAutoOffsetMs;
    ms.audioLoad     = s.audioLoad;
    ms.statusText    = s.midiStatusText;
    ms.caps          = s.caps;
    ms.theme         = s.theme;
    return ms;
}

MidiMapState midi_map_state(const AppState& s) {
    MidiMapState mm{*s.project};
    mm.cursorRow    = s.midiMapCursorRow;
    mm.cursorColumn = s.midiMapCursorColumn;
    mm.theme        = s.theme;
    return mm;
}

EqState eq_state(const AppState& s) {
    EqState es{*s.project};
    es.slotIndex     = s.eq.slotIndex;
    es.cursorRow     = s.eq.cursorRow;
    es.caller        = s.eq.caller;
    es.spectrum      = s.eqSpectrum;
    es.spectrumCount = s.eqSpectrumCount;
    es.sampleRate    = static_cast<float>(s.eqSampleRate);
    es.theme         = s.theme;
    return es;
}

ThemeState theme_state(const AppState& s) {
    ThemeState ts;
    ts.theme  = s.theme;
    ts.editor = s.themeEditor;
    return ts;
}

}  // namespace

// ─── The editor, left of the right bar ───────────────────────────────────────────────────────────
// The EQ and theme editors replace the module but leave the furniture: the scope keeps moving under them.
void TrackerLayout::draw_editor(Canvas& c, const AppState& s, int x, int y, int editorWidth) {
    Canvas::ClipScope clip(c, x - SIDE_SPACER, 0, editorWidth + SIDE_SPACER, DESIGN_H);

    if (s.eq.isOpen) {
        eq_.draw(c, x, y, eq_state(s));
        return;
    }
    if (theme_editor_up(s)) {
        themeEditor_.draw(c, x, y, theme_state(s));
        return;
    }

    switch (s.currentScreen) {
        case ScreenType::PHRASE:     phraseEditor_.draw(c, x, y, phrase_state(s)); break;
        case ScreenType::CHAIN:      chainEditor_.draw(c, x, y, chain_state(s)); break;
        case ScreenType::SONG:       songEditor_.draw(c, x, y, song_state(s)); break;
        case ScreenType::TABLE:      tableModule_.draw(c, x, y, table_state(s)); break;
        case ScreenType::GROOVE:     grooveModule_.draw(c, x, y, groove_state(s)); break;
        case ScreenType::SCALE:      scaleModule_.draw(c, x, y, scale_state(s)); break;
        case ScreenType::CHORD:      chordModule_.draw(c, x, y, chord_state(s)); break;
        case ScreenType::INSTRUMENT: instrumentEditor_.draw(c, x, y, instrument_state(s)); break;
        case ScreenType::INST_POOL:  instrumentPool_.draw(c, x, y, pool_state(s)); break;
        case ScreenType::MODS:       modulation_.draw(c, x, y, mods_state(s)); break;
        case ScreenType::MIXER:      mixer_.draw(c, x, y, mixer_state(s)); break;
        case ScreenType::PERFORM:    draw_perform(c, x, y, s); break;
        case ScreenType::VISUALIZER: draw_visualizer_screen(c, s, {x, y, editorWidth, DESIGN_H - EDITOR_Y - SCREEN_SPACER}, s.theme); break;
        case ScreenType::EFFECTS:    effects_.draw(c, x, y, effects_state(s)); break;
        case ScreenType::PROJECT:    project_.draw(c, x, y, project_state(s)); break;
        case ScreenType::SETTINGS:   settings_.draw(c, x, y, settings_state(s)); break;
        case ScreenType::MIDI:       midi_.draw(c, x, y, midi_state(s)); break;
        case ScreenType::MIDI_MAP:   midiMap_.draw(c, x, y, midi_map_state(s)); break;
        default:                     draw_placeholder(c, x, y, s.currentScreen, s.theme); break;
    }
}

// Last, over everything — a modal's backdrop dims the whole frame.
void TrackerLayout::draw_overlays(Canvas& c, const AppState& s) {
    const Theme& t = s.theme;
    if (s.settings.look != LOOK_OLD) draw_pickers_dx(c, s);
    else {
        draw_fx_helper(c, s.fxHelper, t);
        draw_map_picker(c, s.mapPicker, t);
        if (s.project) draw_instrument_picker(c, s.instrumentPicker, s.project->instruments, t);
    }
    if (send_editor_drawn(s) && !draw_send_editor_dx(c, s)) draw_send_editor(c, s.sendEditor, *s.project, t);
    if (s.trackRack.isOpen && s.project && s.settings.look != LOOK_OLD) draw_track_rack_dx(c, s);
    if (draw_dialogs_dx(c, s)) return;
    draw_render_dialog(c, s.renderDialog, *s.project, s.isRendering, s.renderProgress, t);
    if (s.qwerty.isOpen) qwerty_.draw(c, s.qwerty, t);
    draw_confirm_dialog(c, s.confirm, t);
}

bool TrackerLayout::has_falling_meters(const AppState& s) const {
    if (!s.project) return false;

    // ⚠️ Same early-outs as `draw()`: these screens hide the scope, MIXER and EQ, so nothing of
    // theirs can fall to rest, and the loop would pin at 60 Hz (SPECTRUM bars frozen by START).
    if (s.splashProgress >= 0 || s.localSampleRange.isOpen || s.scenePicker >= 0) return false;

    // Momentary performance animation continues even for silence-producing gestures such as
    // DROP OUT. Releasing A (or opening help/leaving Punch) immediately restores idle skipping.
    if (s.studioOpen) return s.studioTab == 3 && s.studioAUsed && !s.studioHelp;

    // The EQ editor's panel, asked what it last drew.
    if (s.eq.isOpen) {
        // The new look draws the levels as they come: nothing falls after them.
        if (s.settings.look == LOOK_OLD ? !eq_.spectrum_at_rest()
                                        : s.eqSpectrum && std::any_of(s.eqSpectrum, s.eqSpectrum + std::max(0, s.eqSpectrumCount), [](float v) { return v > 0.f; }))
            return true;
    }

    // ⚠️ Only when the mixer is drawn: under an overlay a falling marker never ages and the loop pins
    // at 60 Hz.
    if (s.currentScreen == ScreenType::MIXER && !editor_overlay_up(s) && !mixer_.peaks_at_rest())
        return true;

    // The SPECTRUM bars, likewise only while drawn.
    const VisualizerType vt = s.theme.visualizerType;
    if (vt != VisualizerType::SPECTRUM && vt != VisualizerType::SPECTRUM_PEAKS) return false;
    if (full_screen_module(s) || s.helpOpen || s.helpFull) return false;
    if (s.currentScreen == ScreenType::VISUALIZER && !editor_overlay_up(s) && !visualizer_.bars_at_rest()) return true;
    return (s.settings.look == LOOK_OLD || stripDrawn_) && !own_strip_view(s) && !oscilloscope_.bars_at_rest();
}

// ─── The status line, under the editor's last row ────────────────────────────────────────────────
// A new message slides in from the left and fades up over 120 ms, a fine line running out under it; an
// error shakes instead. Only with a running clock and Motion on; a still draws it in place.
StatusMotion TrackerLayout::status_motion(const AppState& s) const {
    if (s.statusMessage.empty()) return statusShown_.clear(), StatusMotion{};   // the same message later enters again
    constexpr uint64_t kEnterMs = style::FAST_MS;
    const uint64_t now = s.animationMs;
    const std::string key = (s.statusSuccess ? "+" : "-") + s.statusMessage;
    if (key != statusShown_) {
        statusShown_ = key;
        statusStart_ = now;
        statusUntil_ = now && s.settings.motion ? now + kEnterMs : 0;
    }
    if (statusUntil_ <= now || now < statusStart_) return {};
    const float p = float(now - statusStart_) / float(kEnterMs), e = 1.f - (1.f - p) * (1.f - p) * (1.f - p);
    return {s.statusSuccess ? static_cast<int>((1.f - e) * -26.f) : static_cast<int>(std::sin(p * 18.f) * 5.f * (1.f - p)), e, 1.f - p};
}

void TrackerLayout::draw_status_line(Canvas& c, const AppState& s, int x, int y, int w) const {
    const int textY = y + 3;
    const auto say = [&](const std::string& text, int atX, Argb ink) {
        shaded_label(c, Canvas::clip_label(text, w - (atX - x), style::SMALL), atX, textY, ink, s.theme.background, style::SMALL);
    };
    if (s.fillHeld && s.isPlaying) return say("FILL", x, s.theme.textValue);
    if (draw_chord_hint(c, s, x, textY, w)) return;
    const StatusMotion motion = status_motion(s);
    if (s.statusMessage.empty()) {
        if (s.settings.helpMode == static_cast<int>(HelpMode::OFF)) return;
        int at = x;
        if (!key_bar_shown(s)) {   // the key bar says it too
            say("SELECT HELP", at, s.theme.textParam);
            at += style::small_w("SELECT HELP") + 18;
        }
        // A newcomer on an empty song learns that a guided start exists, until it was finished
        // once (firstBeatDone). Never while it runs, never with help switched OFF.
        if (first_beat_invite(s)) say("NEW HERE?  SELECT, THEN START: FIRST BEAT", at, s.theme.rowCursor);
        return;
    }

    const std::string text = Canvas::clip_label(style::caps(s.statusMessage), w, style::SMALL);
    const Argb        color = s.statusSuccess ? s.theme.vizWave : error_ink(s.theme);
    if (motion.line > 0.f) {
        shaded_label(c, text, x + motion.dx, textY, with_alpha(color, .25f + .75f * motion.in), s.theme.background, style::SMALL);
        c.fill_rect(x, y + style::STATUS_H - 2, static_cast<int>(style::small_w(text) * motion.in), 1,
                    with_alpha(color, .7f * motion.line));
        return;
    }
    say(text, x, color);
}

// A held on a CHD value: the chord's name and its notes. In a PHRASE, made of this row's note in the
// track's scale as far as this phrase shows it; in a TABLE, on C-4 moved by the row's transpose, as the
// table plays it — unsnapped, and named as the note it lands on.
// False when the cursor is elsewhere.
static bool chord_hint(const AppState& s, std::string& head, std::string& notes) {
    if (!s.aHeld || s.selection.active) return false;
    const songcore::Project& p = *s.project;
    int value = -1, root = 60;
    std::string where;   // the root's name, or why there is none
    if (s.currentScreen == ScreenType::PHRASE) {
        const int col = s.cursorColumn;
        if (col != 5 && col != 7 && col != 9) return false;
        const songcore::Phrase&     ph   = p.phrases[static_cast<size_t>(s.currentPhrase)];
        const songcore::PhraseStep& step = ph.steps[static_cast<size_t>(s.cursorRow)];
        const int                   slot = (col - 3) / 2;
        const int type = songcore::step_fx_type(step, slot);
        if (!songcore::is_chord_fx(type)) return false;
        value = songcore::chord_ref(type, songcore::step_fx_value(step, slot));
        if (!songcore::note_is_pitch(step.note)) {
            where = "NEEDS A NOTE ON THIS ROW";
        } else {
            const songcore::NoteScale ns = songcore::phrase_note_scale(p, ph, s.cursorRow, step.instrument);
            root  = ns.snap(songcore::note_to_midi(step.note));
        }
    } else if (s.currentScreen == ScreenType::TABLE) {
        const int col = s.tableCursorColumn;
        if (col != 4 && col != 6 && col != 8) return false;
        const songcore::TableRow& r =
            p.tables[static_cast<size_t>(s.currentTable)].rows[static_cast<size_t>(s.tableCursorRow)];
        const int slot = (col - 4) / 2;
        const int type = slot == 0 ? r.fx1Type : slot == 1 ? r.fx2Type : r.fx3Type;
        if (!songcore::is_chord_fx(type)) return false;
        value = songcore::chord_ref(type, slot == 0 ? r.fx1Value : slot == 1 ? r.fx2Value : r.fx3Value);
        // The row's transpose moves the note the chord is built on: 00-7F up, 80-FF down.
        const int tsp = r.transpose < 0x80 ? r.transpose : r.transpose - 256;
        root = std::max(0, std::min(127, 60 + tsp));
    } else {
        return false;
    }

    head = songcore::chord_name(p, value) + "  " + songcore::chord_layout_name(value);
    notes = where;
    if (where.empty()) {
        if (s.currentScreen == ScreenType::PHRASE) {
            const char* name = songcore::NOTE_NAMES[songcore::scale_mod12(root)];
            head = std::string(name, name[1] == '-' ? 1 : 2) + " " + head;
        } else {
            notes = "ON " + songcore::note_name(songcore::note_from_midi(root)) + ":";
        }
        int semis[songcore::CHORD_MAX_NOTES];
        const int n = songcore::chord_notes(songcore::song_chord_shape(p, value), value, semis);
        for (int i = 0; i < n; ++i) {
            if (!notes.empty()) notes += ' ';
            notes += songcore::note_name(songcore::note_from_midi(root + semis[i]));
        }
    }
    return true;
}

bool TrackerLayout::draw_chord_hint(Canvas& c, const AppState& s, int x, int y, int w) const {
    std::string head, notes;
    if (!chord_hint(s, head, notes)) return false;
    shaded_label(c, Canvas::clip_label(head, w, style::SMALL), x, y, s.theme.vizWave, s.theme.background, style::SMALL);
    const int used = style::small_w(head) + 18;
    if (used < w)
        shaded_label(c, Canvas::clip_label(notes, w - used, style::SMALL), x + used, y, s.theme.textTitle,
                     s.theme.background, style::SMALL);
    return true;
}

// ─── The selection scope ("SEL:ROW") and the clipboard ("PHR:2x3"), at the status line's right end.
//     Returns the width they take. ─────────────────────────────────────────────────────────────────
int TrackerLayout::draw_selection_clipboard(Canvas& c, const AppState& s, int right, int y) const {
    int at = right;
    const auto say = [&](const std::string& text, Argb ink) {
        if (text.empty()) return;
        at -= style::small_w(text);
        shaded_label(c, text, at, y + 3, ink, s.theme.background, style::SMALL);
        at -= 14;
    };
    say(s.clipboard ? s.clipboard->info() : std::string(), s.theme.textTitle);
    say(s.selection.info(), s.theme.vizWave);
    return right - at;
}

void TrackerLayout::draw_track_rail(Canvas& c, const AppState& s, int x, int y, bool left) const {
    const Theme&             t = s.theme;
    const songcore::Project& p = *s.project;

    constexpr int height = DESIGN_H - EDITOR_Y - SCREEN_SPACER;
    constexpr int width = NavigationMapModule::WIDTH;
    const bool mixed = t.sceneChrome || light_ground(t.background);
    const Argb panel = mixed ? mix_rgb(t.rowEvery4th, t.background, 42) : darken(t.rowEvery4th, .72f);
    c.panel_rect(x, y, width, height, panel, with_alpha(t.textParam, .2f), 5);
    c.fill_rect(left ? x + width + 3 : x - 4, y, 1, height, with_alpha(t.textParam, .2f));

    const int statusY = y + (left ? 128 : 5);
    c.fill_rect(x + 8, statusY + 3, 5, 5, s.isPlaying ? t.vizWave : t.textEmpty);
    c.draw_text(s.isPlaying ? "PLAYING" : "READY", x + 22, statusY, t.textParam, 1, 2);

    const int bpmRowY = y + (left ? 149 : style::BODY_TOP);
    const int bpmTextY = bpmRowY + TEXT_PADDING;
    c.draw_text("T>", x + 2, bpmTextY, t.textEmpty, CHAR_SPACING, FONT_SCALE);
    c.draw_text(std::to_string(songcore::tempo_in_force(p)), x + 36, bpmTextY, t.textValue,
                CHAR_SPACING, FONT_SCALE);
    if (p.commandTempo > 0 && p.clockTempo <= 0)   // a TPO set it
        c.draw_text("~", x + 26, bpmTextY, t.textParam, CHAR_SPACING, FONT_SCALE);

    const int trackRowsStartY = bpmRowY + (left ? 29 : ROW_HEIGHT * 2);
    for (int i = 0; i < 8; ++i) {
        const int textY = trackRowsStartY + (i * ROW_HEIGHT) + TEXT_PADDING;
        const auto note = s.trackNotes[i];
        const bool empty = note == songcore::Note::EMPTY();
        const Argb row = empty ? (mixed ? panel : darken(t.rowEvery4th, .8f)) : t.rowEvery4th;

        c.fill_rect(x + 4, textY - 2, width - 8, ROW_HEIGHT - 2, row);
        if (!empty) {
            // While playing, the edge wears the colour of the instrument the track is playing.
            Argb edge = t.vizWave;
            const TrackPlayhead& now = s.playheads[i];
            if (s.isPlaying && now.phraseId >= 0 && now.phraseId < static_cast<int>(p.phrases.size()) && now.step >= 0 &&
                now.step < static_cast<int>(p.phrases[static_cast<size_t>(now.phraseId)].steps.size())) {
                const auto& st = p.phrases[static_cast<size_t>(now.phraseId)].steps[static_cast<size_t>(now.step)];
                if (songcore::step_has_note(st) && st.instrument >= 0) edge = inst_color(t, st.instrument);
            }
            c.fill_rect(x + 4, textY - 2, 2, ROW_HEIGHT - 2, edge);   // 2 px, clear of the track number
        }
        // A trigger LED: each step that plays a note on this track flashes its row for 150 ms.
        {
            constexpr uint64_t kPulseMs = style::FLASH_MS;
            const TrackPlayhead& ph = s.playheads[i];
            int key = -1;
            if (s.isPlaying && ph.phraseId >= 0 && ph.phraseId < static_cast<int>(p.phrases.size()) && ph.step >= 0 &&
                ph.step < static_cast<int>(p.phrases[static_cast<size_t>(ph.phraseId)].steps.size())) {
                const auto n = p.phrases[static_cast<size_t>(ph.phraseId)].steps[static_cast<size_t>(ph.step)].note;
                if (n != songcore::Note::EMPTY() && n != songcore::Note::OFF()) key = ph.phraseId * 256 + ph.step;
            }
            const uint64_t now = s.animationMs;
            if (key != railStep_[i]) {
                railStep_[i] = key;
                if (key >= 0 && now && s.settings.motion) {
                    railStart_[i] = now;
                    railUntil_ = std::max(railUntil_, now + kPulseMs);
                }
            }
            if (now && railStart_[i] && now < railStart_[i] + kPulseMs) {
                const float q = 1.f - float(now - railStart_[i]) / float(kPulseMs);
                c.fill_rect(x + 4, textY - 2, width - 8, ROW_HEIGHT - 2, with_alpha(t.vizWave, .30f * q * q));
                c.fill_rect(x + 4, textY - 2, 4, ROW_HEIGHT - 2, with_alpha(t.textValue, .8f * q));
            }
        }

        c.draw_text(std::to_string(i + 1), x + (t.sceneChrome ? 8 : 2), textY, t.textParam, CHAR_SPACING, FONT_SCALE);
        c.draw_text(note_name(note), x + 36, textY, empty ? t.textEmpty : t.textValue,
                    CHAR_SPACING, FONT_SCALE);
    }

    const int markY = y + (left ? 356 : 255);
    if (t.sceneChrome) {
        brand::mark(c, x + 10, markY, 20, t.rowCursor, with_alpha(t.textTitle, .35f));
        const int family = static_cast<int>(scene_look(t.sceneChrome - 1).family);
        const Argb ink = with_alpha(t.rowCursor, .55f);
        const int markX = x + 42;
        // While playing every family animates its own pattern (ui/scene_animation.h).
        const int bpm = songcore::tempo_in_force(p);
        int playStep = -1;
        for (const auto& head : s.playheads) if (head.step >= 0) { playStep = head.step; break; }
        namespace sa = scene_animation;
        const bool animate = s.isPlaying && s.settings.motion == MOTION_SHOW;
        if (animate && (family == 0 || family == 4)) { sa::dot_matrix(c, markX, markY, t, s.animationMs, bpm, family == 4); }
        else if (animate && family == 1) { sa::ascii_meter(c, markX, markY, t, s.animationMs, bpm); }
        else if (animate && family == 2) { sa::dos_progress(c, markX + 2, markY + 3, t, playStep, 16); }
        else if (animate && family == 3) { sa::terminal_prompt(c, markX, markY, t, s.animationMs, bpm); }
        else switch (family % 4) {
            case 0:
                for (int i = 0; i < 11; ++i)
                    for (int row = 0; row < 3; ++row)
                        if ((i * i + row * 7 + family) % 5 < 3)
                            c.fill_rect(markX + i * 5, markY + 2 + row * 5, 3, 3, ink);
                break;
            case 1:
                for (int i = 0; i < 6; ++i)
                    c.fill_rect(markX, markY + i * 3, 38 - ((i * 19) % 28), 1, ink);
                break;
            case 2:
                for (int i = 0; i < 7; ++i)
                    c.fill_rect(markX + i * 7, markY + 2 + i % 2 * 7, 5, 7, ink);
                break;
            case 3:
                // VECTOR while playing: a turning wireframe cube; otherwise the static zigzag.
                if (family == scene_animation::VECTOR && animate) {
                    scene_animation::wire_cube(c, markX + 28, markY + 10, 8.f, with_alpha(t.rowCursor, .85f),
                                               s.animationMs, songcore::tempo_in_force(p));
                    break;
                }
                for (int i = 0; i < 4; ++i) {
                    c.line(markX + i * 11, markY + 17, markX + i * 11 + 11, markY + 2, ink);
                    c.line(markX + i * 11 + 11, markY + 2, markX + i * 11 + 21, markY + 17, ink);
                }
                break;
        }
    } else if (brand::expressive_material(t)) {
        brand::mark(c, x + 12, markY, 21, t.rowCursor, with_alpha(t.textTitle, .35f));
        c.draw_label("DX", x + 41, markY + 4, t.textParam, 10);
    }

    NavigationMapState ns;
    ns.currentScreen      = s.currentScreen;
    ns.sourceColumn       = s.previousColumn;
    ns.instrumentFromPool = s.instrumentFromPool;
    ns.theme              = t;
    if (s.navBannerUntilMs > s.animationMs) {
        // 900 ms in all: full for 650, then a 250 ms fade.
        const float remainingMs = float(s.navBannerUntilMs - s.animationMs);
        ns.bannerLevel = std::min(1.f, remainingMs / float(style::FADE_MS));
    }
    navigationMap_.draw(c, x, y + (left ? 10 : height - NavigationMapModule::HEIGHT), ns);
}

void TrackerLayout::draw_placeholder(Canvas& c, int x, int y, ScreenType screen,
                                     const Theme& t) const {
    c.fill_rect(x, y, OscilloscopeModule::WIDTH, 392, t.background);

    c.draw_text(screen_label(screen), x + 20, y + TEXT_PADDING, t.textTitle, CHAR_SPACING,
                FONT_SCALE);

    const std::string message = "COMING SOON";
    const int         msgW    = Canvas::text_width(message, CHAR_SPACING, FONT_SCALE);
    c.draw_text(message, x + (OscilloscopeModule::WIDTH - msgW) / 2, y + 180, t.textEmpty,
                CHAR_SPACING, FONT_SCALE);
}

}  // namespace pt::ui
