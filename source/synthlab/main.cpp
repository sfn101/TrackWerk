// synthlab.exe: plays and compares TrackWerk's synths exactly as the app does (specs/synth-lab.md).
// Everything that makes sound is the app's own code: AudioEngine, SongcoreHost (its MIDI-in path
// plays the piano, as a MIDI keyboard plays in TrackWerk), the instrument, and .pti load and save.
// This file is only the window around it.

#define SDL_MAIN_HANDLED
#include <cmath>
#include <SDL.h>

#include <algorithm>
#include <chrono>
#include <unordered_map>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <set>
#include <array>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"

#include "audio-engine.h"
#include "builtin_sounds.h"
#include "songcore/media_path.h"
#include "songcore/wav_writer.h"
#include "accordion.h"
#include "lab_settings.h"
#include "roms.h"
#include "roms_import.h"
#include "midi_file.h"
#include "showroom.h"
#include "vendor/tsf/tsf.h"
#include "sdl/sdl-audio-engine.h"
#include "skin/assets.h"
#include "songcore/chords.h"
#include "songcore/host.h"
#include "studio/synth.h"
#include "studio/synth_groups.h"
#include "stmlib/utils/random.h"
#include "helper_pool.h"
#include <thread>
#include "studio/synth_controls.h"
#include "studio/synth_help.h"
#include "studio/folder_synth.h"
#include "studio/synths/clavinet/synth.h"
#include "ui/app_state.h"
#include "ui/fm_library.h"
#include "ui/canvas.h"
#include "ui/layout.h"
#include "ui/studio.h"
#include "ui/studio_synth_picker.h"
#include "ui/help_text.h"
#include "ui/modules/modulation.h"
#include "songcore/effects.h"
#include "ui/synth_visuals.h"
#include "ui/project_actions.h"
#include "ui/settings_store.h"
#include "ui/std_filesystem.h"

// Last: <windows.h> macros (DELETE and friends) break the UI headers above.
#include "windows/midi-in-winmm.h"
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#undef small   // rpcndr.h defines it as char; the Lab names a variable small
#include <psapi.h>
#include <dbghelp.h>
#include <thread>
#pragma comment(lib, "dbghelp.lib")
#pragma comment(lib, "shell32.lib")   // SHFileOperationW: a deleted chord set goes to the recycle bin

using songcore::Instrument;
using songcore::SongcoreHost;

namespace {

// ── small helpers ────────────────────────────────────────────────────────────────────────────
std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    w.resize(static_cast<size_t>(n > 0 ? n - 1 : 0));
    return w;
}
std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
    s.resize(static_cast<size_t>(n > 0 ? n - 1 : 0));
    return s;
}
// A Windows file box for .pti (or .mid) files; empty when cancelled.
std::string file_dialog(bool save, const std::string& dir, const std::string& suggested, int kind = 0) {   // 0 .pti, 1 MIDI, 2 SoundFont
    wchar_t file[MAX_PATH] = {};
    const std::wstring name = widen(suggested);
    wcsncpy_s(file, name.c_str(), _TRUNCATE);
    const std::wstring wdir = widen(dir);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = kind == 1 ? L"MIDI file (*.mid)\0*.mid;*.midi\0All files\0*.*\0"
                    : kind == 2 ? L"SoundFont (*.sf2, *.sf3)\0*.sf2;*.sf3\0All files\0*.*\0"
                                : L"TrackWerk instrument (*.pti)\0*.pti\0All files\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrInitialDir = wdir.c_str();
    ofn.lpstrDefExt = kind == 1 ? L"mid" : kind == 2 ? L"sf2" : L"pti";
    ofn.Flags = OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    const BOOL ok = save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    return ok ? narrow(file) : std::string();
}
std::string fmt(const char* f, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, f);
    std::vsnprintf(buf, sizeof buf, f, ap);
    va_end(ap);
    return buf;
}
// ImGui formats with printf: a literal '%' in a value must be doubled.
std::string printf_safe(std::string s) {
    for (size_t i = 0; (i = s.find('%', i)) != std::string::npos; i += 2) s.insert(i, "%");
    return s;
}
void help_tooltip(pt::ui::HelpTopic topic) {
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort) || topic == pt::ui::HelpTopic::NONE) return;
    const pt::ui::HelpEntry& e = pt::ui::help_entry(topic);
    ImGui::BeginTooltip();
    ImGui::TextUnformatted(e.line1);
    if (e.body[0]) {
        for (const char* l : e.body) if (l) ImGui::TextUnformatted(l);
    } else {
        if (e.line2) ImGui::TextUnformatted(e.line2);
        if (e.line3) ImGui::TextUnformatted(e.line3);
    }
    ImGui::EndTooltip();
}
void text_tooltip(const std::string& text) {
    if (text.empty() || !ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled)) return;
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.f);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
}
// A control's tooltip: what it does to the sound first, then how to use it.
std::string control_tip(const std::string& what, const std::string& how) {
    return what.empty() ? how : what + "\n\n" + how;
}

// Where TrackWerk's Studio has a synth's control: every one is in ADVANCED, the first ones (and the macros) in SIMPLE too.
std::string app_place(int model, bool simple) {
    if (studio::folder_is_candidate(model)) return "\n\nNot in the app: this synth is LAB ONLY.";
    return std::string("\n\nIn the app") + (studio::synth_is_extra(model) ? ", once this extra synth is added" : "") +
           (simple ? ": Studio, SIMPLE and ADVANCED." : ": Studio, ADVANCED only.");
}

// A drawn knob: drag up/down (Shift = fine), mouse wheel, double-click resets; on a gamepad, hold A
// on it and press the D-pad (fine steps), or hold A and B (coarse steps).
// Settings > "Mouse wheel changes values": off, the wheel only scrolls the page, even over a control.
bool gWheelEdits = false;

// The wheel's steps for the control under the mouse, when wheel edits are on and `over` (the mouse is on the
// part that takes it); the control then keeps the wheel so the page doesn't scroll as well.
int wheel_steps(bool over) {
    if (!gWheelEdits || !over || ImGui::GetIO().MouseWheel == 0.f) return 0;
    ImGui::SetKeyOwner(ImGuiKey_MouseWheelY, ImGui::GetItemID());
    return static_cast<int>(ImGui::GetIO().MouseWheel);
}
// After a slider: the wheel over its line (the whole bar, not only the grab) steps it by one.
bool slider_wheel(int* v, int lo, int hi) {
    const int steps = wheel_steps(ImGui::IsItemHovered());
    if (!steps) return false;
    const int before = *v;
    *v = std::clamp(*v + steps, lo, hi);
    return *v != before;
}

// notched: draw a tick at every whole value (a dial that turns in clicks, lo..hi one click each).
bool knob(const char* label, int* v, int lo, int hi, int resetTo, const std::string& valueText, bool notched = false) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::PushID(label);
    const float r = 24.f, w = std::max(92.f, ImGui::CalcTextSize(label).x + 8.f);   // a long name widens the knob, never overlaps
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("knob", ImVec2(w, r * 2.f + 40.f));
    const ImGuiID id = ImGui::GetItemID();
    int value = *v;
    const float range = static_cast<float>(hi - lo);
    if (ImGui::IsItemActive() && io.MouseDelta.y != 0.f) {
        ImGuiStorage* st = ImGui::GetStateStorage();
        float acc = st->GetFloat(id, 0.f) - io.MouseDelta.y * range / (io.KeyShift ? 800.f : 160.f);
        const int whole = static_cast<int>(acc);
        st->SetFloat(id, acc - static_cast<float>(whole));
        value += whole;
    }
    {   // the wheel only at the dial's centre (a circle half its size), so passing over a knob never turns it
        const ImVec2 m = io.MousePos, mid(p.x + w * .5f, p.y + 18.f + r);
        const bool centre = ImGui::IsItemHovered() && (m.x - mid.x) * (m.x - mid.x) + (m.y - mid.y) * (m.y - mid.y) < r * r * .25f;
        value += wheel_steps(centre) * (io.KeyShift ? 1 : std::max(1, (hi - lo) / 32));
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) value = resetTo;
    if (ImGui::IsItemFocused() && ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown)) {
        const int step = ImGui::IsKeyDown(ImGuiKey_GamepadFaceRight) ? std::max(1, (hi - lo) / 16) : 1;
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp)) value += step;
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown)) value -= step;
    }
    value = std::clamp(value, lo, hi);
    const bool changed = value != *v;
    *v = value;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 c(p.x + w * .5f, p.y + 18.f + r);
    const float a0 = 0.75f * IM_PI, a1 = 2.25f * IM_PI;
    const float t = range > 0 ? static_cast<float>(value - lo) / range : 0.f;
    const bool hot = ImGui::IsItemHovered() || ImGui::IsItemActive() || ImGui::IsItemFocused();
    ImU32 label_col = ImGui::GetColorU32(ImGuiCol_Text);
    const ImVec2 ls = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(c.x - std::min(ls.x, w) * .5f, p.y), label_col, label);
    dl->AddCircleFilled(c, r, ImGui::GetColorU32(hot ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg), 32);
    dl->PathArcTo(c, r - 4.f, a0, a1, 32);
    dl->PathStroke(IM_COL32(70, 70, 80, 255), 0, 4.f);
    dl->PathArcTo(c, r - 4.f, a0, a0 + (a1 - a0) * t, 32);
    dl->PathStroke(ImGui::GetColorU32(ImGuiCol_SliderGrabActive), 0, 4.f);
    if (notched && range > 0)
        for (int k = lo; k <= hi; ++k) {
            const float ak = a0 + (a1 - a0) * static_cast<float>(k - lo) / range;
            dl->AddLine(ImVec2(c.x + std::cos(ak) * (r + 1.f), c.y + std::sin(ak) * (r + 1.f)),
                        ImVec2(c.x + std::cos(ak) * (r + 5.f), c.y + std::sin(ak) * (r + 5.f)), ImGui::GetColorU32(ImGuiCol_TextDisabled), 1.5f);
        }
    const float a = a0 + (a1 - a0) * t;
    dl->AddLine(c, ImVec2(c.x + std::cos(a) * (r - 6.f), c.y + std::sin(a) * (r - 6.f)), label_col, 3.f);
    const ImVec2 vs = ImGui::CalcTextSize(valueText.c_str());
    dl->AddText(ImVec2(c.x - vs.x * .5f, c.y + r + 4.f), ImGui::GetColorU32(ImGuiCol_TextDisabled), valueText.c_str());
    ImGui::PopID();
    return changed;
}
// Knobs flow left to right and wrap at the window's edge.
// A list (or, with two names, a switch) in a knob's footprint. Mouse: click the left or right third to step,
// the middle to pick from the whole list; the wheel steps. Gamepad: hold A and press Left / Right to step,
// Up / Down to jump eight. Returns true when the choice changed.
bool chooser(const char* label, int* index, const std::vector<std::string>& names, int resetTo, float width = 92.f,
             const std::vector<std::string>* groups = nullptr, const std::vector<std::string>* right = nullptr) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::PushID(label);
    const int n = static_cast<int>(names.size());
    const float w = std::max(width, ImGui::CalcTextSize(label).x + 8.f), h = 88.f;   // a long name widens it, never overlaps
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("choose", ImVec2(w, h));
    int value = std::clamp(*index, 0, std::max(0, n - 1));
    const bool sw = n == 2;
    {   // the wheel only over the value box (or the pills of a switch)
        const ImVec2 m = io.MousePos;
        value -= wheel_steps(ImGui::IsItemHovered() && m.y >= p.y + 24 && m.y <= p.y + 54);
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) value = resetTo;
    else if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        const float x = (io.MousePos.x - p.x) / w;
        if (sw) value = 1 - value;
        else if (x < .33f) value -= 1;
        else if (x > .67f) value += 1;
        else ImGui::OpenPopup("list");
    }
    if (ImGui::IsItemFocused() && ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown)) {
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight)) value += 1;
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft)) value -= 1;
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp)) value += sw ? 1 : 8;
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown)) value -= sw ? 1 : 8;
    }
    if (ImGui::BeginPopup("list")) {
        const float rightW = right ? 70.f : 0.f;
        for (int k = 0; k < n; ++k) {
            const size_t i = static_cast<size_t>(k);
            if (groups && (k == 0 || (*groups)[i] != (*groups)[i - 1]))
                ImGui::TextColored(ImVec4(.55f, .75f, 1.f, 1.f), "%s", (*groups)[i].c_str());
            if (groups) ImGui::Indent(10.f);
            if (ImGui::Selectable(fmt("%s##%d", names[i].c_str(), k).c_str(), k == value, 0, ImVec2(std::max(w, 220.f) + rightW, 0))) value = k;
            if (right) {
                ImGui::SameLine(ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x - ImGui::CalcTextSize((*right)[i].c_str()).x);
                ImGui::TextDisabled("%s", (*right)[i].c_str());
            }
            if (groups) ImGui::Unindent(10.f);
        }
        ImGui::EndPopup();
    }
    value = std::clamp(value, 0, std::max(0, n - 1));
    const bool changed = value != *index;
    *index = value;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool hot = ImGui::IsItemHovered() || ImGui::IsItemActive() || ImGui::IsItemFocused();
    const ImU32 text = ImGui::GetColorU32(ImGuiCol_Text), dim = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    const ImU32 lit = ImGui::GetColorU32(ImGuiCol_SliderGrabActive), frame = ImGui::GetColorU32(hot ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg);
    const ImVec2 ls = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(p.x + (w - std::min(ls.x, w)) * .5f, p.y), text, label);
    auto centred = [&](const std::string& t, float x0, float x1, float y, ImU32 col) {
        const ImVec2 ts = ImGui::CalcTextSize(t.c_str());
        dl->PushClipRect(ImVec2(x0, y), ImVec2(x1, y + ts.y), true);
        dl->AddText(ImVec2(x0 + std::max(0.f, (x1 - x0 - ts.x) * .5f), y), col, t.c_str());
        dl->PopClipRect();
    };
    if (sw) {   // two pills, the chosen one lit
        for (int k = 0; k < 2; ++k) {
            const float half = (w - 4.f) * .5f;
            const ImVec2 a(p.x + 2 + k * half, p.y + 24), b(a.x + half - 2, a.y + 30);
            dl->AddRectFilled(a, b, k == value ? lit : frame, 6.f);
            centred(names[static_cast<size_t>(k)], a.x + 2, b.x - 2, a.y + 8, k == value ? IM_COL32(20, 20, 24, 255) : text);
        }
    } else {    // the name between arrows, and where it sits in the list
        const ImVec2 a(p.x + 2, p.y + 24), b(p.x + w - 2, p.y + 54);
        dl->AddRectFilled(a, b, frame, 6.f);
        dl->AddRect(a, b, lit, 6.f, 0, hot ? 2.f : 1.f);
        dl->AddText(ImVec2(a.x + 4, a.y + 8), dim, "<");
        dl->AddText(ImVec2(b.x - 11, a.y + 8), dim, ">");
        if (n > 0) centred(names[static_cast<size_t>(value)], a.x + 13, b.x - 13, a.y + 8, text);
        if (n <= 16) {
            const float step = (w - 8) / std::max(1, n);
            for (int k = 0; k < n; ++k)
                dl->AddRectFilled(ImVec2(p.x + 4 + k * step, p.y + 62), ImVec2(p.x + 4 + (k + 1) * step - 2, p.y + 66), k == value ? lit : frame);
        } else {
            centred(fmt("%d / %d", value + 1, n), p.x, p.x + w, p.y + 60, dim);
        }
    }
    ImGui::PopID();
    return changed;
}

void knob_next() {
    const float right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
    if (ImGui::GetItemRectMax().x + 100.f < right) ImGui::SameLine();
}

const char* kNoteNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

// The model families as synth.h numbers them.
const char* family_of(int model) {
    if (model >= studio::kFirstFolderModel) return studio::folder_is_candidate(model) ? "Candidates" : "Added synths";
    if (model < 94) return "Mutable";
    if (model < 102) return "Granular osc";
    if (model < studio::kGravityFirstModel) return "Studio";
    if (studio::is_gravity_model(model)) return "Gravity";
    if (studio::is_spectral_model(model)) return "Spectral";
    if (studio::is_voice_model(model)) return "Voice";
    if (studio::is_vintage_model(model)) return "Vintage";
    return "Other";
}

// The type of synth inside its family (specs/synth-lab.md, "Synth list"): the families' subgroups, in the
// order they are listed. A model missing here falls in its family's last subgroup.
const char* subgroup_of(int model) {
    if (model >= studio::kFirstFolderModel) return "Folder synths";
    if (model < 78) {   // Plaits 0-23, Braids 24-71, Rings 72-77
        static const unsigned char kType[78] = {
            0, 1, 2, 2, 2, 3, 4, 1, 0, 1, 2, 5, 4, 3, 4, 5, 0, 6, 6, 7, 7, 8, 8, 8,   // Plaits
            0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 0, 0, 0, 0, 5, 5, 5,   // Braids 24-47
            4, 2, 2, 2, 7, 7, 7, 7, 7, 8, 8, 8, 8, 3, 3, 3, 3, 6, 6, 6, 6, 6, 1, 1,   // Braids 48-71
            7, 7, 7, 7, 7, 7};                                                      // Rings
        static const char* const kNames[] = {"Virtual analog", "Waveshaping and digital", "FM", "Wavetable",
                                             "Additive and chords", "Formant and speech", "Noise and particles",
                                             "Physical models", "Drums"};
        return kNames[kType[model]];
    }
    if (model < 94) {   // Elements
        if (model == 81) return "Drones";
        if (model == 78 || (model >= 82 && model <= 85)) return "Plates and modal";
        if (model == 79 || (model >= 86 && model <= 89)) return "Strings";
        return "Chords";
    }
    if (model < 102) return (model == 97 || model == 98 || model == 100) ? "Pitched grains" : "Clouds";
    if (model < studio::kGravityFirstModel) {   // Studio
        if (model == 104) return "FM";
        if (model == 105 || model == 106) return "Additive";
        if (model == 107 || model == 108) return "Physical models";
        if (model == 109) return "Formant";
        return "Virtual analog";
    }
    if (studio::is_gravity_model(model)) return "Physics";
    if (studio::is_spectral_model(model)) return "Spectral (FFT)";
    if (studio::is_voice_model(model)) return "Formant";
    switch (model) {   // Vintage
        case studio::kSidChipModel: return "Chip";
        case studio::kDcoPolyModel: return "Virtual analog";
        case studio::kFmSysexModel: return "FM";
        case studio::kAcidBoxModel: case studio::kReeseBassModel: return "Bass";
        default: return "Novelty and voice";
    }
}
// PLAITS, BRAIDS and the other multi-engine synths are one synth each in the list, with an engine picker
// (specs/plaits-braids.md). Their table is shared with the app: studio/synth_groups.h.
using Merged = studio::MultiEngineSynth;
const Merged* merged_of(int model) { return studio::multi_engine_of(model); }
bool is_plaits(int model) { return model >= 0 && model < 24; }
const char* merged_name(int model) { const Merged* m = merged_of(model); return m ? m->name : nullptr; }
using studio::engine_name;
// The group a synth shows in in the list: the merged ones are macro oscillators.
const char* list_group(int model) { const Merged* m = merged_of(model); return m ? m->family : subgroup_of(model); }
// One voice's CPU: the best of three quarter seconds of the model's first preset at 220 Hz, as a percentage of one core
// running at 48 kHz. Measured in the Lab, on this computer, one model a frame (synth_list).
float measure_cpu(int model) {
    const int code = studio::preset_code(model, 0);
    if (code < 0) return 0.f;
    studio::Synth synth;
    synth.start(code);
    synth.update(code, studio::default_synth_params());
    volatile float sink = 0.f;
    for (int i = 0; i < 2400; ++i) sink = sink + synth.next(220.f, 48000.f);   // past the first blocks' set-up
    double seconds = 1e9;   // the best of three, so a busy moment on the computer doesn't count
    for (int run = 0; run < 3; ++run) {
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 12000; ++i) sink = sink + synth.next(220.f, 48000.f);
        seconds = std::min(seconds, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    }
    return static_cast<float>(seconds / 0.25 * 100.0);
}

// --cpu-table: the multi-engine synths' tables for studio/synth_groups.h, as C lines on the standard output (or in a
// file): engines by type, lightest first, each with its CPU tier. Tiers are relative to P VIRTUAL ANALOG, so a slower or
// busy computer gives the same ones: every engine is timed once per pass and its best pass counts (about half a minute).
int cpu_table(const char* path) {
    FILE* f = path ? std::fopen(path, "w") : stdout;
    if (!f) return 1;
    std::unordered_map<int, float> cost;
    for (int pass = 0; pass < 50; ++pass)
        for (const Merged& g : studio::kMultiEngineSynths)
            for (const auto& e : g) {
                const float c = measure_cpu(e.model);
                auto it = cost.emplace(e.model, c).first;
                it->second = std::min(it->second, c);
            }
    const float unit = std::max(cost[8], 1e-6f);
    for (const Merged& g : studio::kMultiEngineSynths) {
        std::vector<int> order;
        for (const auto& e : g) order.push_back(e.model);
        std::sort(order.begin(), order.end(), [&](int a, int b) {
            const int ga = studio::synth_group(a), gb = studio::synth_group(b);
            return ga != gb ? ga < gb : cost[a] != cost[b] ? cost[a] < cost[b] : a < b;
        });
        std::string id = g.name;
        std::transform(id.begin() + 1, id.end(), id.begin() + 1, ::tolower);
        std::fprintf(f, "inline constexpr MultiEngineItem k%s[] = {\n", id.c_str());
        for (int m : order) {
            const float x = cost[m] / unit;
            std::fprintf(f, "    {%d, %s},   // %s, %s: %.1f\n", m, x < 2.2f ? "kCpuLight" : x < 3.5f ? "kCpuMid" : "kCpuHeavy",
                         studio::model_name(m), studio::synth_group_name(studio::synth_group(m)), x);
        }
        std::fprintf(f, "};\n");
    }
    if (path) std::fclose(f);
    return 0;
}

// ── the MIDI file player ─────────────────────────────────────────────────────────────────────
// The main part goes through TrackWerk's MIDI input, so it plays the instrument under test; every
// other part plays from a General MIDI SoundFont through TinySoundFont, the library TrackWerk's
// SoundFont engine is built on. All of it runs in the audio callback (SdlAudioEngine's external
// hook): voices and channels are allocated before play, so nothing allocates there.
struct Player {
    tsf*          sf = nullptr;
    std::string   sfPath, sfError;
    lab::MidiFile file;
    std::string   filePath;
    songcore::MidiInQueue* sink = nullptr;
    std::atomic<bool> playing{false}, restart{false}, stop{false}, loop{false};
    std::atomic<int>  mainChannel{-1};
    std::atomic<int>  posFrames{0};   // for the UI's clock
    std::atomic<int>  mainCount{0};   // main-part notes sounding
    std::atomic<int>  voiceLimit{8};
    const std::atomic<int>* pianoSounding = nullptr;
    std::atomic<int>  muteMask{0}, soloMask{0};   // one bit per MIDI channel; any solo wins over mute
    // The MIDI page's two sliders, as linear gains: the main part (all TrackWerk plays, the piano
    // included) and the other parts (the SoundFont).
    std::atomic<float> mainGain{1.f}, otherGain{1.f};
    // The top bar's Output: a boost on the whole sound, last, then held inside full scale.
    std::atomic<float> outGain{1.f};
    std::atomic<bool>  clipped{false};   // a sample was held at full scale (the UI takes it)
    // For the parts table's meters: per channel, the notes sounding now and the last note-on's velocity
    // (the UI takes it and sets 0).
    std::atomic<int>  chanOn[16] = {}, chanHit[16] = {};
    void note_seen(int ch, bool on, int vel) {
        if (on) {
            chanOn[ch].fetch_add(1, std::memory_order_relaxed);
            chanHit[ch].store(std::max(vel, 1), std::memory_order_relaxed);
        } else if (chanOn[ch].load(std::memory_order_relaxed) > 0) {
            chanOn[ch].fetch_sub(1, std::memory_order_relaxed);
        }
    }
    // Audio thread only (or with the hook detached).
    int64_t pos = 0;
    size_t  idx = 0;
    bool    mainOn[128] = {};
    bool    mainPedal = false;       // the main part's sustain pedal (CC64)
    bool    mainHeld[128] = {};      // let go while the pedal is down: ends when it comes up
    int     lastAudible = 0xFFFF;
    float   gMain = 1.f, gOther = 1.f, gOut = 1.f;   // the gains now, gliding to the sliders'
    static constexpr int kChunk = 512;
    float   scratch[2 * kChunk] = {};

    int audible() const {
        const int solo = soloMask.load(std::memory_order_relaxed);
        return solo ? solo : (~muteMask.load(std::memory_order_relaxed) & 0xFFFF);
    }
    void silence_main() {
        for (int n = 0; n < 128; ++n)
            if (mainOn[n]) {
                const uint8_t m[3] = {0x80, static_cast<uint8_t>(n), 0};
                if (sink) sink->on_bytes(m, 3);
                mainOn[n] = false;
                mainCount.fetch_sub(1, std::memory_order_relaxed);
            }
        mainPedal = false;
        for (bool& h : mainHeld) h = false;
        const uint8_t reset[3] = {0xB0, 121, 0};   // the wheels back to rest, as a stopped player leaves them
        if (sink) sink->on_bytes(reset, 3);
    }
    void main_off(int n) {
        const uint8_t m[3] = {0x80, static_cast<uint8_t>(n), 0};
        sink->on_bytes(m, 3);
        mainOn[n] = false;
        mainHeld[n] = false;
        mainCount.fetch_sub(1, std::memory_order_relaxed);
        note_seen(mainChannel.load(std::memory_order_relaxed) & 15, false, 0);
    }

    void silence() {
        if (sf) for (int c = 0; c < 16; ++c) tsf_channel_sounds_off_all(sf, c);
        silence_main();
        for (auto& c : chanOn) c.store(0, std::memory_order_relaxed);
    }
    void dispatch(const lab::MidiEvent& e) {
        const int ch = e.status & 0x0F, hi = e.status & 0xF0;
        // A muted part starts no notes; its note-offs, programs and controllers still pass.
        if (hi == 0x90 && e.d2 > 0 && !(lastAudible & (1 << ch))) return;
        if (ch == mainChannel.load(std::memory_order_relaxed)) {
            // The sustain pedal is played here, as a pianist's recording needs it: notes let go while
            // it is down keep sounding until it comes up. The pitch wheel and the mod wheel (CC 1, CC 121 resets
            // both) go to TrackWerk's MIDI input as a keyboard's would; other controllers and programs are dropped.
            if (hi == 0xB0 && e.d1 == 64) {
                mainPedal = e.d2 >= 64;
                if (!mainPedal)
                    for (int n = 0; n < 128; ++n) if (mainHeld[n] && mainOn[n]) main_off(n);
                return;
            }
            if (hi == 0xE0 || (hi == 0xB0 && (e.d1 == 1 || e.d1 == 121))) {
                const uint8_t m[3] = {static_cast<uint8_t>(hi), e.d1, e.d2};
                sink->on_bytes(m, 3);
                return;
            }
            if (hi != 0x80 && hi != 0x90) return;
            const bool on = hi == 0x90 && e.d2 > 0;
            if (!on && mainOn[e.d1] && mainPedal) { mainHeld[e.d1] = true; return; }
            if (on && mainOn[e.d1] && mainHeld[e.d1]) main_off(e.d1);   // struck again under the pedal
            if (on == mainOn[e.d1]) return;
            // The piano and the main part share TrackWerk's voices; a note past the limit is skipped.
            if (on && mainCount.load(std::memory_order_relaxed) + (pianoSounding ? pianoSounding->load(std::memory_order_relaxed) : 0) >=
                          voiceLimit.load(std::memory_order_relaxed)) return;
            mainOn[e.d1] = on;
            mainHeld[e.d1] = false;
            note_seen(ch, on, e.d2);
            mainCount.fetch_add(on ? 1 : -1, std::memory_order_relaxed);
            // On channel 1, which plays the instrument under test.
            const uint8_t m[3] = {static_cast<uint8_t>(on ? 0x90 : 0x80), e.d1, e.d2};
            sink->on_bytes(m, 3);
            return;
        }
        if (!sf) return;
        switch (hi) {
            case 0x90: if (e.d2) { tsf_channel_note_on(sf, ch, e.d1, e.d2 / 127.f); note_seen(ch, true, e.d2); break; } [[fallthrough]];
            case 0x80: tsf_channel_note_off(sf, ch, e.d1); note_seen(ch, false, 0); break;
            case 0xB0: tsf_channel_midi_control(sf, ch, e.d1, e.d2); break;
            case 0xC0: tsf_channel_set_presetnumber(sf, ch, e.d1, ch == 9); break;
            case 0xE0: tsf_channel_set_pitchwheel(sf, ch, e.d1 | (e.d2 << 7)); break;
            default: break;
        }
    }
    void render(float* out, int frames, int rate) {
        if (restart.exchange(false)) { silence(); pos = 0; idx = 0; }
        if (stop.exchange(false)) { silence(); playing = false; }
        // Parts just muted (or left out by a solo) let go of their notes at once.
        const int aud = audible();
        if (aud != lastAudible) {
            const int gone = lastAudible & ~aud;
            for (int c = 0; c < 16; ++c)
                if (gone & (1 << c)) {
                    if (c == mainChannel.load(std::memory_order_relaxed)) silence_main();
                    else if (sf) tsf_channel_note_off_all(sf, c);
                }
            lastAudible = aud;
        }
        if (playing && file.loopAt > 0) {   // the SEQ tab's loop: round again exactly at its length
            const int64_t loopFrames = std::max<int64_t>(1, static_cast<int64_t>(file.loopAt * rate));
            const double end = std::min(static_cast<double>(pos + frames) / rate, file.loopAt);
            while (idx < file.events.size() && file.events[idx].seconds < end) dispatch(file.events[idx++]);
            pos += frames;
            if (pos >= loopFrames) {
                pos -= loopFrames;
                idx = 0;
                if (!loop) { silence(); pos = 0; playing = false; }
                const double again = static_cast<double>(pos) / rate;
                while (playing && idx < file.events.size() && file.events[idx].seconds < again) dispatch(file.events[idx++]);
            }
            posFrames.store(static_cast<int>(pos), std::memory_order_relaxed);
        } else if (playing) {
            const double end = static_cast<double>(pos + frames) / rate;
            while (idx < file.events.size() && file.events[idx].seconds < end) dispatch(file.events[idx++]);
            pos += frames;
            if (idx >= file.events.size() && pos > (file.length + 2.0) * rate) {   // two seconds of tails
                silence();
                pos = 0;
                idx = 0;
                if (!loop) playing = false;
            }
            posFrames.store(static_cast<int>(pos), std::memory_order_relaxed);
        }
        // The mix: both gains glide over the buffer, so a slider move doesn't click.
        const float tm = mainGain.load(std::memory_order_relaxed), to = otherGain.load(std::memory_order_relaxed);
        const float tOut = outGain.load(std::memory_order_relaxed);
        const float dm = (tm - gMain) / frames, dO = (to - gOther) / frames, dOut = (tOut - gOut) / frames;
        bool clip = false;
        for (int done = 0; done < frames; done += kChunk) {
            const int n = std::min(kChunk, frames - done);
            if (sf) tsf_render_float(sf, scratch, n, 0);
            else std::fill(scratch, scratch + 2 * n, 0.f);
            float* o = out + 2 * done;
            for (int i = 0; i < 2 * n; i += 2) {
                gMain += dm;
                gOther += dO;
                gOut += dOut;
                for (int k = i; k < i + 2; ++k) {
                    const float v = (o[k] * gMain + scratch[k] * gOther) * gOut;
                    clip = clip || v > 1.f || v < -1.f;
                    o[k] = std::clamp(v, -1.f, 1.f);   // a boost never wraps or overloads the sound card
                }
            }
        }
        gMain = tm;
        gOther = to;
        gOut = tOut;
        if (clip) clipped.store(true, std::memory_order_relaxed);
    }
    static void hook(void* self, float* out, int frames, int rate) { static_cast<Player*>(self)->render(out, frames, rate); }
};

// ── the synth visuals (specs/synth-visuals.md) ──────────────────────────────────────────────
// Every picture is drawn by the app's own code (ui/synth_visuals.h) on one 640x480 canvas, packed
// left to right, top to bottom; each is shown as its part of one texture. Redrawn at most 30 times a
// second; frames in between show the last drawing (the packing is the same every frame).
struct Pictures {
    std::unique_ptr<pt::ui::Canvas>   canvas;
    std::unique_ptr<pt::ui::AppState> app;   // FROGGY's frog stage reads its fields
    SDL_Texture* tex = nullptr;
    pt::ui::Theme theme = pt::ui::theme_default();
    pt::ui::visuals::SceneState scene;
    std::array<float, 620> wave{};
    // Each voice's engine values, as last published (AudioEngine::readStudioVisual), and the version seen.
    std::array<studio::SynthVisual, MAX_VOICES> voices{};
    std::array<uint32_t, MAX_VOICES> voicesSeen{};
    bool   draw = false;
    Uint64 lastDraw = 0, now = 0;
    double spent = 0, ms = 0;          // this drawing's time; the smoothed cost, ms
    int    x = 0, y = 0, rowH = 0;     // the packer
    Uint64 noteOn = 0, noteOff = 0;    // the instrument's notes: first one down, last one up
    bool   held = false, played = false;
    // A place for a w x h picture on the canvas, or false when it is full.
    bool alloc(int w, int h, int& ox, int& oy) {
        if (x + w > pt::ui::DESIGN_W) { x = 0; y += rowH + 2; rowH = 0; }
        if (y + h > pt::ui::DESIGN_H) return false;
        ox = x; oy = y;
        x += w + 2;
        rowH = std::max(rowH, h);
        return true;
    }
    // The playing note's place on an envelope, or -1.
    float dot(const pt::ui::visuals::Envelope& e) const {
        if (!played) return -1.f;
        const float on = static_cast<float>((held ? now : noteOff) - noteOn) / 1000.f;
        return pt::ui::visuals::envelope_dot(e, on, held ? -1.f : static_cast<float>(now - noteOff) / 1000.f);
    }
    // Seconds since the first note went down (LFO phases), 0 when none has.
    float since_on() const { return played ? static_cast<float>(now - noteOn) / 1000.f : static_cast<float>(now) / 1000.f; }
};

// ── the Lab ──────────────────────────────────────────────────────────────────────────────────
// What one of the A/B instruments holds as a synth; the instrument itself lives in the project.
struct Slot {
    bool isSynth = false;
    int  model = 0, variation = 0;
    bool custom = false;
    int  macro[3] = {128, 128, 128};
    studio::SynthParams params = studio::default_synth_params();
    int  xy[2] = {-1, -1};   // the XY pad's axes (xy_targets); -1 = the synth's default
    // A built-in sound (specs/built-in-sounds.md): a bank in Sounds/Built-in and its preset, shaped by the macros
    // (A Tone, B Attack, C Release: lab::shape_of). Stored in the instrument as /@sounds/<bank>.
    bool isSound = false;
    std::string bank;
    int  sfBank = 0, sfPreset = 0;
    bool missing = false;    // the bank is not on this computer: MISSING SOUND, and silence
};

struct Lab {
    AudioEngine*        engine = nullptr;
    SdlAudioEngine*     audio = nullptr;
    SongcoreHost*       host = nullptr;
    pt::ui::StdFileSystem* fs = nullptr;
    std::string         settingsPath;
    lab::Settings       set;

    Slot slot[2];
    int  active = 0;   // instrument 0 = A, 1 = B
    char filter[64] = {};

    // The piano: which MIDI notes each source holds (a PC key's scancode, kMouse for the mouse).
    static constexpr int kMouse = 100000, kChordPlay = 100001, kPadKey = 100002, kPadChord = 100003, kTest = 100004;
    static constexpr int kAssignOctaveDown = 1000, kAssignOctaveUp = 1001;
    std::map<int, std::vector<int>> down;
    // A note is its MIDI pitch on channel 1, or kMelody + pitch on channel 2: the accordion's melody plays
    // there, so both hands can sound the same pitch and each copy stops when its own hand lets go (the
    // MIDI-in router keeps a held key per pitch and channel).
    static constexpr int kMelody = 128;
    int  refs[2 * kMelody] = {};
    std::atomic<int> sounding{0};
    bool showMidiTab = false;       // --shot: open the MIDI file tab once
    // The accordion (specs/accessible-accordion.md); its switches are kept in `set` (acc*).
    static constexpr int kLatch = 100005, kSustain = 100006;   // sources holding let-go notes
    static constexpr uint32_t kStrumMs = 30;
    uint32_t now = 0;   // SDL ticks, set every frame (--check sets it): Strum and Arp timing
    bool sustainHeld = false, colourHeld = false, melodyUp = false;   // Shift, Ctrl, Alt held
    // The left hand's chord set ("CHORD SET" on the map): a preset or a user set in place of the in-key grid.
    bool useSet = false;
    lab::ChordSet chordSet;
    std::string setsDir;                    // Documents\TrackWerk\SynthLab\chord-sets
    std::vector<std::string> setProblems;   // the lines the last user set skipped, with their reasons
    struct UserSet { std::string file, name; };
    std::vector<UserSet> userSets;          // what is in setsDir (scan_sets)
    bool showSets = false;                  // the picker
    lab::Chord lastChord;            // the chord last played (the right hand's Follow moves the key to it)
    bool haveChord = false;
    std::vector<int> lastVoicing;    // its notes without the bass, for voice leading
    int chordSource = -1, chordKey = -1;   // who holds the chord last played, and its button (lit)
    struct Pending { uint32_t at; int source, note; };
    std::vector<Pending> pending;    // Strum: notes still to start
    struct Arp { int owner = -1; std::vector<int> notes; size_t step = 0; uint32_t next = 0; int note = -1; } arp;
    int scaleRoot = 0, scale = 0;   // single notes: the key (0 = C) and the scale (kScales)
    std::map<int, int> downKey;     // source -> the piano key / button it holds, to light it   // notes the piano holds now (the MIDI player reads it)
    uint32_t testOffAt = 0;         // when the test note lets go (SDL ticks), 0 = none
    std::vector<int> held;   // notes HOLD keeps
    bool hold = false;
    int  velocity = 100;
    // The SEQ tab (specs/synth-lab-sequencer.md): a loop of notes on a grid of sixteenths, played by the MIDI player.
    struct SeqNote { int step, length, midi; };
    struct Sequencer {
        std::vector<SeqNote> notes;
        int  steps = 32, bpm = 110, low = 48;   // 1, 2 or 4 bars; the grid's lowest note (two octaves shown)
        bool playing = false;                   // the player holds the loop (a MIDI file loaded later replaces it)
    } seq;
    bool seqTab = false;
    int  tab = 0, tabStep = 0;   // the page tab shown; L/R on a gamepad step it
    int  loadCap = lab::kAppVoices;   // past 100% CPU on the chosen device: the voices it could carry
    int  chordSlot = -1;     // -1 = single notes, else CHD's first digit
    int  voicing = 0;
    int  assigning = -1;     // the key map: the piano key (or kAssignOctave*) waiting for a PC key
    bool showKeyMap = false;
    std::array<bool, lab::kPianoKeys> picked{};   // the notes of the user's own chord (right-click)
    int  padKey = 12;        // the gamepad's piano cursor
    bool padPiano = false;   // L2 held: the D-pad and buttons play the piano

    ptshell::WinmmMidiIn midiIn;
    std::string status;
    bool showSettings = false;
    bool showFolders = false;   // the Synth folders window
    songcore::Project newSong;   // a new song's shared effects, for "back to defaults"
    Player player;
    // The instrument effects rack (specs/instrument-effects.md): one per track, as the live notes spread over tracks
    // 0-7 (MIDI KEYS POLY), each set from the active instrument's rack (set.rack[active]).
    std::array<std::unique_ptr<fxrack::Rack>, 8> racks;
    void attach_racks() {
        for (int t = 0; t < 8; ++t) {
            racks[static_cast<size_t>(t)] = std::make_unique<fxrack::Rack>();
            engine->setTrackRack(t, racks[static_cast<size_t>(t)].get());
        }
        push_rack();
    }
    // The active instrument's rack to every track's copy; a slot whose effect changed starts clean.
    void push_rack() {
        for (auto& r : racks)
            if (r) { r->set(set.rack[static_cast<size_t>(active)]); r->set_tempo(static_cast<float>(seq.bpm)); }
    }
    // Slot `pos` swaps with `pos + dir`; each effect keeps its state (and its tail) as it moves.
    void move_rack_slot(int pos, int dir) {
        const int to = pos + dir;
        if (pos < 0 || to < 0 || pos >= fxrack::kSlots || to >= fxrack::kSlots) return;
        fxrack::Settings& r = set.rack[static_cast<size_t>(active)];
        std::swap(r[static_cast<size_t>(pos)], r[static_cast<size_t>(to)]);
        for (auto& k : racks) if (k) k->move(pos, to);
        push_rack();
        save_settings();
    }
    // main() closes the stream before the Lab goes, so no block can still be using a rack here.
    ~Lab() {
        if (engine) for (int t = 0; t < 8; ++t) engine->setTrackRack(t, nullptr);
    }
    Pictures pics;

    // ── the built-in sounds and SoundFont files ──
    lab::SoundCatalog sounds;   // read once at the start (scan_sounds)
    std::string soundsDir;      // <app folder>/Sounds/Built-in
    lab::Roms roms;             // the ROM engines' files (roms.h)
    std::string appRoot;        // <app folder>, for the ROMs' default folder
    std::string romNote;        // the last LOAD ROMS result, shown beside its button
    // The Synth tab: -1 the synth, 0..7 a REAL INSTRUMENTS category's sounds, 8 SOUNDFONT FILE, 9 the categories.
    static constexpr int kSoundFontFile = 8, kCategories = 9;
    int  soundView = -1;
    // A SoundFont instrument's load, off the audio thread (the host's worker): to ask for, then being decoded.
    bool sfAsk[2] = {}, sfWait[2] = {};
    Uint32 sfStart[2] = {};
    std::vector<pt::SfPreset> userPresets;   // SOUNDFONT FILE: the loaded file's PATCH list
    std::string userPath;
    std::string allBank;                     // All patches: the bank whose whole list is open

    bool sound_loading(int id) const { return sfAsk[id] || sfWait[id]; }
    bool bank_present(const std::string& bank) const {
        std::error_code ec;
        return std::filesystem::is_regular_file(std::filesystem::u8path(soundsDir + "/" + bank), ec);
    }
    // The macros onto the instrument: the filter and the ADSR overrides (lab::shape_of).
    static void shape_sound(Instrument& in, const Slot& s) {
        const lab::SoundShape sh = lab::shape_of(s.macro[0], s.macro[1], s.macro[2]);
        in.filterType = sh.filterType;
        in.filterCut = sh.filterCut;
        in.sfOverrides.ampAttack = sh.attack;
        in.sfOverrides.ampRelease = sh.release;
    }
    // Puts the slot's built-in sound on its instrument and asks for its load (poll_sounds). `fresh`: the old load
    // is let go first, so the bank's own envelope comes back (an override, once applied, stays in a loaded sound).
    void apply_sound(int id, bool fresh = false) {
        Slot& s = slot[id];
        Instrument& in = project().instruments[static_cast<size_t>(id)];
        if (fresh) host->set_instrument_type(id, songcore::InstrumentType::SAMPLER);
        host->set_instrument_type(id, songcore::InstrumentType::SOUNDFONT);   // frees a synth or a sample
        in.soundfontPath = std::string(songcore::BUILTIN_SOUNDS_PREFIX) + s.bank;
        in.sfBank = s.sfBank;
        in.sfPreset = s.sfPreset;
        shape_sound(in, s);
        s.missing = !bank_present(s.bank);
        host->push_instrument(id);
        sfAsk[id] = !s.missing;   // a missing bank plays silence
        sfWait[id] = false;
        sfStart[id] = SDL_GetTicks();
    }
    // A built-in sound on the lit instrument: its starting macros, the hidden knobs back to the bank's own.
    void pick_sound(const std::string& bank, int sfBank, int sfPreset, const int macro[3], const std::string& name) {
        Slot& s = slot[active];
        Instrument& in = ins();
        const songcore::SFOverrides none{};
        const bool fresh = in.instrumentType == songcore::InstrumentType::SOUNDFONT && in.sfOverrides != none;
        s.isSynth = false;
        s.isSound = true;
        s.custom = false;
        s.bank = bank;
        s.sfBank = sfBank;
        s.sfPreset = sfPreset;
        for (int i = 0; i < 3; ++i) s.macro[i] = std::clamp(macro[i], 0, 255);
        s.xy[0] = s.xy[1] = -1;
        in.sfOverrides = none;
        in.filterRes = 0;
        in.name = name;
        apply_sound(active, fresh);
    }
    // Your own .sf2 / .sf3, the classic way: the file, on its first preset (PATCH picks another).
    bool load_user_soundfont(const std::string& path) {
        std::vector<pt::SfPreset> list;
        if (!pt::sf_read_preset_list(path.c_str(), list) || list.empty()) { status = "Not a SoundFont this player reads: " + path; return false; }
        userPresets = list;
        userPath = path;
        Slot& s = slot[active];
        s.isSynth = s.isSound = false;
        Instrument& in = ins();
        host->set_instrument_type(active, songcore::InstrumentType::SOUNDFONT);
        in.soundfontPath = path;
        in.sfBank = list[0].bank;
        in.sfPreset = list[0].preset;
        in.name = list[0].name;
        in.filterType = "off";
        in.sfOverrides = songcore::SFOverrides{};
        host->push_instrument(active);
        sfAsk[active] = true;
        sfWait[active] = false;
        sfStart[active] = SDL_GetTicks();
        return true;
    }
    // Once a frame: the host's worker loads the sound, the old one plays until it is ready (the audio thread never waits).
    void poll_sounds() {
        host->poll_sf_load();
        for (int id = 0; id < 2; ++id) {
            if (sfAsk[id] && host->request_sf_preset(id)) { sfAsk[id] = false; sfWait[id] = true; }
            if (sfWait[id] && !engine->soundfontLoadPending()) {
                sfWait[id] = false;
                host->push_instrument(id);   // a note reads its slot when it is scheduled
                status = fmt("%s ready in %u ms", project().instruments[static_cast<size_t>(id)].name.c_str(),
                             static_cast<unsigned>(SDL_GetTicks() - sfStart[id]));
            }
        }
    }
    // A .pti into instrument `id`. One naming a built-in sound whose bank is not here still loads, as a song does:
    // MISSING SOUND, silent until the bank is back.
    bool load_pti(int id, const std::string& path) {
        if (host->load_instrument_preset(id, path)) {
            read_slot(id);
            if (project().instruments[static_cast<size_t>(id)].instrumentType == songcore::InstrumentType::SOUNDFONT) {
                sfAsk[id] = true;
                sfStart[id] = SDL_GetTicks();
            }
            return true;
        }
        std::string blob;
        songcore::InstrumentPreset ip;
        if (!pt_read_file(path.c_str(), blob) || !songcore::parse_instrument_preset_checked(blob, ip) ||
            ip.instrument.instrumentType != songcore::InstrumentType::SOUNDFONT || !ip.instrument.soundfontPath ||
            songcore::builtin_sound_bank(*ip.instrument.soundfontPath).empty())
            return false;
        host->set_instrument_type(id, songcore::InstrumentType::SOUNDFONT);
        Instrument& in = project().instruments[static_cast<size_t>(id)];
        Instrument copy = ip.instrument;
        copy.id = in.id;
        copy.sampleId = in.sampleId;
        copy.sampleFilePath.reset();
        in = copy;
        host->push_instrument(id);
        read_slot(id);
        return true;
    }

    // Changes what the callback reads: detach the hook (it waits for the callback), change, attach.
    template <class F> void with_player_stopped(F&& f) {
        audio->set_external_audio(nullptr, nullptr);
        player.silence();
        f();
        audio->set_external_audio(&Player::hook, &player);
    }
    void load_soundfont() {
        with_player_stopped([&] {
            if (player.sf) { tsf_close(player.sf); player.sf = nullptr; }
            player.sfError.clear();
            std::string path = set.soundfont.empty() ? lab::kDefaultSoundfont : set.soundfont;
            if (GetFileAttributesW(widen(path).c_str()) == INVALID_FILE_ATTRIBUTES && path != lab::kDefaultSoundfont) {
                player.sfError = "Chosen SoundFont is missing, using GeneralUser GS. ";
                path = lab::kDefaultSoundfont;
            }
            player.sf = tsf_load_filename(path.c_str());
            if (!player.sf) { player.sfError += "No SoundFont, the other parts are silent: " + path; return; }
            player.sfPath = path;
            // -12 dB: the GM parts sit at about the level of the instrument under test, which plays
            // through a new song's -9 dB of fader headroom (measured on single notes).
            tsf_set_output(player.sf, TSF_STEREO_INTERLEAVED, audio->sampleRate(), -12.f);
            tsf_set_max_voices(player.sf, 128);
            tsf_channel_set_presetnumber(player.sf, 15, 0, 0);   // allocates all 16 channels now
            for (int c = 0; c < 16; ++c) tsf_channel_set_presetnumber(player.sf, c, 0, c == 9);
        });
    }
    void load_midi(const std::string& path) {
        lab::MidiFile f;
        if (!lab::read_midi_file(path, f)) { status = "Not a MIDI file this player can read: " + path; return; }
        with_player_stopped([&] {
            player.playing = false;
            player.file = std::move(f);
            player.filePath = path;
            player.pos = 0;
            player.idx = 0;
            player.posFrames = 0;
            player.muteMask = 0;   // a new file starts with every part playing
            player.soloMask = 0;
            if (player.sf) for (int c = 0; c < 16; ++c) tsf_channel_set_presetnumber(player.sf, c, 0, c == 9);
            // The busiest part that is not drums starts as the main part.
            int best = -1, notes = 0;
            for (const auto& p : player.file.parts)
                if (p.channel != 9 && p.notes > notes) { best = p.channel; notes = p.notes; }
            player.mainChannel = best;
        });
        seq.playing = false;
    }

    // The loop as a MIDI file on channel 1 (the instrument under test), with the piano's velocity.
    lab::MidiFile seq_file() const {
        lab::MidiFile f;
        const double step = 15.0 / std::clamp(seq.bpm, 40, 240);   // a sixteenth, in seconds
        for (const SeqNote& n : seq.notes) {
            if (n.step < 0 || n.step >= seq.steps || n.midi < 0 || n.midi > 127) continue;
            const int end = std::min(n.step + std::max(1, n.length), seq.steps);
            f.events.push_back({n.step * step, 0x90, static_cast<uint8_t>(n.midi), static_cast<uint8_t>(velocity)});
            f.events.push_back({end * step - 1e-4, 0x80, static_cast<uint8_t>(n.midi), 0});   // before the next note starts
        }
        std::stable_sort(f.events.begin(), f.events.end(),
                         [](const lab::MidiEvent& a, const lab::MidiEvent& b) { return a.seconds < b.seconds; });
        f.parts.push_back({0, -1, static_cast<int>(seq.notes.size())});
        f.length = f.loopAt = seq.steps * step;
        return f;
    }
    // Starts the loop, or swaps in the edited one at the same place in the bar.
    void seq_play() {
        lab::MidiFile f = seq_file();
        const int rate = audio->sampleRate();
        const bool was = seq.playing && player.playing;
        with_player_stopped([&] {
            const int64_t loopFrames = std::max<int64_t>(1, static_cast<int64_t>(f.loopAt * rate));
            player.file = std::move(f);
            player.filePath = "SEQ loop";
            player.mainChannel = 0;
            player.muteMask = 0;
            player.soloMask = 0;
            player.loop = true;
            player.pos = was ? player.pos % loopFrames : 0;
            player.idx = 0;
            const double at = static_cast<double>(player.pos) / rate;
            while (player.idx < player.file.events.size() && player.file.events[player.idx].seconds < at) ++player.idx;
            player.posFrames = static_cast<int>(player.pos);
            player.playing = true;
        });
        seq.playing = true;
    }
    void seq_stop() { player.stop = true; seq.playing = false; }
    // A starter loop, from the grid's lowest C: 0 arpeggio, 1 bass line, 2 chords, 3 melody.
    void seq_starter(int which) {
        seq.notes.clear();
        const int c = seq.low;
        for (int bar = 0; bar * 16 < seq.steps; ++bar) {
            const int at = bar * 16;
            if (which == 0) {
                static const int arp[8] = {0, 4, 7, 12, 16, 12, 7, 4};
                for (int i = 0; i < 16; ++i) seq.notes.push_back({at + i, 1, c + arp[i % 8] + (bar % 2 ? 5 : 0)});
            } else if (which == 1) {
                static const int bass[8] = {0, 0, 12, 0, 3, 0, 10, 7};
                for (int i = 0; i < 8; ++i) seq.notes.push_back({at + 2 * i, i % 4 == 3 ? 1 : 2, c + bass[i]});
            } else if (which == 2) {
                static const int chords[4][3] = {{0, 4, 7}, {9, 12, 16}, {5, 9, 12}, {7, 11, 14}};   // C, Am, F, G
                for (int half = 0; half < 2; ++half)
                    for (int k = 0; k < 3; ++k) seq.notes.push_back({at + 8 * half, 8, c + chords[(bar * 2 + half) % 4][k]});
            } else {
                static const int mel[2][6][3] = {{{0, 2, 12}, {2, 2, 14}, {4, 4, 16}, {8, 2, 19}, {10, 2, 16}, {12, 4, 14}},
                                                 {{0, 2, 12}, {2, 2, 11}, {4, 4, 7}, {8, 8, 12}, {0, 0, -1}, {0, 0, -1}}};
                for (const auto& m : mel[bar % 2]) if (m[2] >= 0) seq.notes.push_back({at + m[0], m[1], c + m[2]});
            }
        }
    }

    songcore::Project& project() { return host->edit_project(); }
    Instrument& ins() { return project().instruments[static_cast<size_t>(active)]; }

    // ── notes, through the MIDI-in path ──
    void send(uint8_t a, uint8_t b, uint8_t c) {
        const uint8_t m[3] = {a, b, c};
        host->midi_in_sink().on_bytes(m, 3);
    }
    void start_note(int n) {
        if (refs[n]++ == 0) { send(static_cast<uint8_t>(0x90 | n / kMelody), static_cast<uint8_t>(n % kMelody), static_cast<uint8_t>(velocity)); ++sounding; }
    }
    void end_note(int n) {
        if (refs[n] > 0 && --refs[n] == 0) { send(static_cast<uint8_t>(0x80 | n / kMelody), static_cast<uint8_t>(n % kMelody), 0); --sounding; }
    }
    // The most notes the instrument under test may sound: TrackWerk's own limit, or the device's.
    int voice_limit() const { return std::min({device_voices(), lab::kAppVoices, loadCap}); }
    std::vector<int> notes_for(int midi) const {
        std::vector<int> out;
        if (chordSlot < 0) { out.push_back(midi); return out; }
        const int value = (chordSlot << 4) | voicing;
        int semis[songcore::CHORD_MAX_NOTES];
        const int n = songcore::chord_notes(songcore::chord_shape(songcore::Chord(chordSlot)), value, semis);
        for (int i = 0; i < n; ++i) if (midi + semis[i] >= 0 && midi + semis[i] < 128) out.push_back(midi + semis[i]);
        return out;
    }
    int midi_of(int pianoKey) const { return 12 * (set.octave + 1) + pianoKey; }
    bool accordion() const { return set.layout == 1; }
    // The accordion's buttons, "in key" as on a pad controller, so nothing sounds wrong.
    // `chords`: the scale the chord grid is built from, when not `steps` itself (lab::chord_scale picks the
    // parent of scales with fewer or more than 7 notes). New scales go at the end: settings keep the index.
    struct Scale { const char* name; std::vector<int> steps; std::vector<int> chords; };
    static const std::vector<Scale>& scales() {
        static const std::vector<int> major = {0, 2, 4, 5, 7, 9, 11}, minor = {0, 2, 3, 5, 7, 8, 10};
        static const std::vector<Scale> k = {
            {"Major", major, {}},                          {"Minor", minor, {}},
            {"Dorian", {0, 2, 3, 5, 7, 9, 10}, {}},        {"Mixolydian", {0, 2, 4, 5, 7, 9, 10}, {}},
            {"Harmonic minor", {0, 2, 3, 5, 7, 8, 11}, {}}, {"Major pentatonic", {0, 2, 4, 7, 9}, {}},
            {"Minor pentatonic", {0, 3, 5, 7, 10}, {}},    {"Blues", {0, 3, 5, 6, 7, 10}, {}},
            {"Chromatic", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, {}},
            // The melody only: the chords come from the major or minor parent, by the scale's third.
            {"Melodic minor", {0, 2, 3, 5, 7, 9, 11}, minor}, {"Phrygian dominant", {0, 1, 4, 5, 7, 8, 10}, major},
            {"Whole tone", {0, 2, 4, 6, 8, 10}, major},    {"Diminished", {0, 2, 3, 5, 6, 8, 9, 11}, minor},
            {"Hirajoshi", {0, 2, 3, 7, 8}, minor},
        };
        return k;
    }
    static const Scale& scale_at(int i) { return scales()[static_cast<size_t>(std::clamp(i, 0, static_cast<int>(scales().size()) - 1))]; }
    static const std::vector<int>& chord_steps_of(int i) { return scale_at(i).chords.empty() ? scale_at(i).steps : scale_at(i).chords; }
    const std::vector<int>& scale_steps() const { return scale_at(scale).steps; }
    const std::vector<int>& chord_steps() const { return chord_steps_of(scale); }
    // A button's note column, 0..8 left to right across both hands (0..3 the left hand, 4..8 the right,
    // its pinky included); -1 for the left pinky column, whose keys are Shift, Ctrl and Alt.
    static int note_col(int key) {
        const int c = key / lab::kAccordionRows - 1;
        return key >= 0 && c >= 0 && c < 9 ? c : -1;
    }
    // The chord a button plays (false: it plays a melody note or nothing). Split: the left hand. Both hands
    // with chords: the left hand, and the same grid an octave up on the right (by finger: c2 is the ring
    // finger; the right pinky plays nothing, so both hands have the same 4 x 3 grid).
    bool button_chord(int key, lab::Chord* c, int* up) const {
        const int col = note_col(key), row = key % lab::kAccordionRows;
        if (col < 0) return false;
        const bool right = col >= 4;
        if (col == 8 || (set.accSplit ? right : !set.accChords)) return false;
        const int gridCol = right ? 7 - col : col;
        const bool colour = set.accColour || colourHeld, page2 = set.accPage == 1;
        if (c) {
            if (useSet) {
                *c = lab::set_chord(chordSet.slots[(page2 ? lab::kPageSlots : 0) + lab::set_slot(row, gridCol)], scaleRoot, chord_steps(), colour);
            } else if (page2) {   // the same places, the opposite quality (Colour on top)
                *c = lab::flip_quality(lab::grid_chord(chord_steps(), scaleRoot, row, gridCol, false));
                if (colour) lab::add_colour(*c);
            } else {
                *c = lab::grid_chord(chord_steps(), scaleRoot, row, gridCol, colour);
            }
        }
        if (up) *up = right ? 12 : 0;
        return true;
    }
    // A melody button's note, or -1. Split: the right hand's 15 buttons (3 rows x 5, the pinky included)
    // climb from the bottom row, index finger to pinky, each row going on where the one below ended, an
    // octave above the chords: the scale, or (Follow) the scale moved to the last chord's root. Both hands: a row of 9 climbs
    // the scale across both hands with the tonic on the right index finger, the row above an octave up. Alt held:
    // an octave up.
    // Octaves. Split: each hand its own (the melody's from C/Space, the chords' low / middle / high from
    // 5); Both hands and the piano: one octave, `set.octave`, moving every button together.
    // The right hand's Follow, once a chord has been played (before that it plays the scale).
    bool following() const { return set.accSplit && set.accRightFollow && haveChord; }
    bool split_octaves() const { return accordion() && set.accSplit; }
    // The map's HANDS button: Split or Both hands.
    void toggle_split() {
        set.accSplit = !set.accSplit;
        save_settings();
    }
    // ── chord sets ──
    // A user set's file name: letters, digits, space, - _ ( ) and a final .txt, nothing that leaves setsDir.
    static bool set_file_ok(const std::string& f) {
        if (f.size() < 5 || f.size() > 80 || f.compare(f.size() - 4, 4, ".txt") != 0 || f.find("..") != std::string::npos) return false;
        for (char ch : f)
            if (!(std::isalnum(static_cast<unsigned char>(ch)) || ch == ' ' || ch == '-' || ch == '_' || ch == '.' || ch == '(' || ch == ')'))
                return false;
        return true;
    }
    std::filesystem::path set_path(const std::string& file) const { return std::filesystem::path(widen(setsDir + "/" + file)); }
    // Picks set `id` ("" In key, "preset:<name>", "user:<file>"); a missing or unreadable one falls back to
    // In key (false). Saved in the settings.
    bool pick_set(const std::string& id) {
        setProblems.clear();
        useSet = false;
        chordSet = lab::ChordSet{};
        bool found = id.empty();
        if (id.rfind("preset:", 0) == 0) {
            for (const lab::ChordSet& p : lab::chord_presets())
                if (!found && p.name == id.substr(7)) { chordSet = p; found = true; }
        } else if (id.rfind("user:", 0) == 0 && set_file_ok(id.substr(5))) {
            std::ifstream f(set_path(id.substr(5)), std::ios::binary);
            std::string text(64 * 1024, '\0');
            if (f) {
                f.read(text.data(), static_cast<std::streamsize>(text.size()));   // a set is a few lines: the rest is ignored
                text.resize(static_cast<size_t>(f.gcount()));
                chordSet = lab::parse_chord_set(text, &setProblems);
                if (chordSet.name.empty()) chordSet.name = id.substr(5, id.size() - 9);
                found = true;
            }
        }
        useSet = found && !id.empty();
        set.accChordSet = found ? id : std::string();
        save_settings();
        return found;
    }
    void scan_sets() {
        userSets.clear();
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(std::filesystem::path(widen(setsDir)), ec)) {
            const std::string file = e.path().filename().u8string();
            if (!e.is_regular_file(ec) || !set_file_ok(file)) continue;
            std::ifstream f(e.path());
            std::string line, name = file.substr(0, file.size() - 4);
            for (int n = 0; n < 50 && std::getline(f, line); ++n)
                if (line.rfind("name ", 0) == 0) {
                    const lab::ChordSet s = lab::parse_chord_set(line, nullptr);
                    if (!s.name.empty()) name = s.name;
                    break;
                }
            userSets.push_back({file, name});
        }
        std::sort(userSets.begin(), userSets.end(), [](const UserSet& a, const UserSet& b) { return a.name < b.name; });
    }
    // Saves `s` as a user set (never over a preset: presets are not files) and picks it; its file name.
    std::string save_set(lab::ChordSet s) {
        std::string file;
        for (char ch : s.name)
            file += std::isalnum(static_cast<unsigned char>(ch)) || ch == ' ' || ch == '-' || ch == '_' || ch == '(' || ch == ')' ? ch : '_';
        while (!file.empty() && file.back() == ' ') file.pop_back();
        if (file.empty()) file = "set";
        file = file.substr(0, 60) + ".txt";
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(widen(setsDir)), ec);
        s.genre.clear();
        s.numerals.clear();
        std::ofstream f(set_path(file), std::ios::binary | std::ios::trunc);
        f << lab::write_chord_set(s);
        if (!f.good()) { status = "Could not save the chord set in " + setsDir; return std::string(); }
        f.close();
        scan_sets();
        pick_set("user:" + file);
        return file;
    }
    // A user set to the recycle bin (never a permanent delete); In key if it was the one in use.
    bool delete_set(const std::string& file) {
        if (!set_file_ok(file)) return false;
        std::wstring from = set_path(file).wstring();
        from.push_back(L'\0');   // SHFileOperation's list ends in two nulls
        SHFILEOPSTRUCTW op{};
        op.wFunc = FO_DELETE;
        op.pFrom = from.c_str();
        op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
        const bool ok = SHFileOperationW(&op) == 0 && !op.fAnyOperationsAborted;
        if (ok && set.accChordSet == "user:" + file) pick_set("");
        scan_sets();
        return ok;
    }
    int melody_c() const { return 12 * (std::clamp(set.accMelodyOct, lab::kMelodyOctMin, lab::kMelodyOctMax) + 1); }
    // The lowest note a chord's voicing may start on. Split: C2, G2 or G3 (the bass, an octave below, never
    // under C1); Both hands: the fifth below the octave's C, as the melody's C sits in the middle.
    int chord_low() const {
        static const int kSplitLow[3] = {36, 43, 55};
        return set.accSplit ? kSplitLow[std::clamp(set.accChordOct, -1, 1) + 1] : 12 * (set.octave + 1) - 5;
    }
    void octave_step(int d) {
        if (split_octaves()) set.accMelodyOct = std::clamp(set.accMelodyOct + d, lab::kMelodyOctMin, lab::kMelodyOctMax);
        else set.octave = std::clamp(set.octave + d, 0, 6);
        save_settings();
    }
    int button_note(int key) const {
        const int col = note_col(key), row = key % lab::kAccordionRows;
        if (col < 0 || button_chord(key, nullptr, nullptr)) return -1;
        if (!set.accSplit && set.accChords) return -1;   // Both hands' chords: the right pinky is silent
        const std::vector<int>& steps = scale_steps();
        const int n = static_cast<int>(steps.size()), up = melodyUp ? 12 : 0;
        int midi;
        if (set.accSplit) {
            const int i = col - 4 + 5 * row, base = melody_c() + up;
            if (following()) {
                // Follow: the chord's own scale (lab::follow_scale). Scale's fill, from the chord's root (nearest
                // the melody's C, -6..+5, lower only to stay within MIDI).
                const std::vector<int> m = lab::follow_scale(steps, scaleRoot, lastChord);
                const int fn = static_cast<int>(m.size());
                int root = base + ((lastChord.root - base) % 12 + 12) % 12;
                if (root - base > 5) root -= 12;
                while (root + 12 * (14 / fn) + m[static_cast<size_t>(14 % fn)] > 127) root -= 12;
                midi = root + 12 * (i / fn) + m[static_cast<size_t>(i % fn)];
            } else {
                midi = base + scaleRoot + 12 * (i / n) + steps[static_cast<size_t>(i % n)];
            }
        } else {
            // Each row's tonic on the right index finger (note column 4): the right hand climbs from it, the
            // left hand's 4 columns are the scale's 4 notes below it (C major: F G A B | C D E F G); each row
            // an octave above the one below.
            const int d = col - 4, q = d >= 0 ? d / n : -((-d + n - 1) / n);   // the octave, rounding down
            midi = 12 * (set.octave + 1 + row + q) + scaleRoot + up + steps[static_cast<size_t>(d - q * n)];
        }
        if (up && midi > 127) midi -= 12;   // Melody up never leaves MIDI's range
        return midi >= 0 && midi < 128 ? midi : -1;
    }
    bool voice_free(int n) const { return refs[n] > 0 || sounding + player.mainCount.load() < voice_limit(); }
    uint32_t arp_ms() const { return 15000u / static_cast<uint32_t>(std::clamp(seq.bpm, 40, 240)); }   // a sixteenth at SEQ's BPM
    void stop_arp() {
        if (arp.note >= 0) end_note(arp.note);
        arp = Arp{};
    }
    // A chord button: voice-led from the last chord, with its bass; together, strummed or arpeggiated.
    void chord_press(int source, int key, const lab::Chord& c, int up) {
        if (down.count(source) || c.iv.empty()) return;   // a chord set's empty button is silent
        key_up(kLatch);   // the next chord ends the latched one
        stop_arp();
        std::vector<int> notes;
        for (int n : lab::voice_chord(c, lastVoicing, chord_low() + up, &lastVoicing))
            if (n >= 0 && n < 128) notes.push_back(n);
        lastChord = c;
        haveChord = true;
        chordSource = source;
        chordKey = key;
        if (notes.empty()) return;
        if (set.accStrum == 2) {
            down[source] = {};
            arp.owner = source;
            arp.notes = notes;
            arp.next = now;
            tick();
        } else if (set.accStrum == 1) {
            press(source, {notes[0]});
            if (down.count(source))
                for (size_t i = 1; i < notes.size(); ++i) pending.push_back({now + kStrumMs * static_cast<uint32_t>(i), source, notes[i]});
        } else {
            press(source, notes);
        }
    }
    // Every frame: Strum's waiting notes, and Arp's next step.
    void tick() {
        for (size_t i = 0; i < pending.size();) {
            const Pending p = pending[i];
            if (static_cast<int32_t>(now - p.at) < 0) { ++i; continue; }
            pending.erase(pending.begin() + static_cast<std::ptrdiff_t>(i));
            auto d = down.find(p.source);
            if (d == down.end() || !voice_free(p.note)) continue;
            start_note(p.note);
            d->second.push_back(p.note);
        }
        if (arp.owner >= 0 && !arp.notes.empty() && static_cast<int32_t>(now - arp.next) >= 0) {
            if (arp.note >= 0) end_note(arp.note);
            const int n = arp.notes[arp.step++ % arp.notes.size()];
            arp.note = -1;
            if (voice_free(n)) { start_note(n); arp.note = n; }
            const int32_t late = static_cast<int32_t>(now - arp.next);
            arp.next = late > static_cast<int32_t>(arp_ms()) ? now + arp_ms() : arp.next + arp_ms();
        }
    }
    // The accordion's function keys and held modifiers (specs/accessible-accordion.md "Function keys").
    // Returns true when the key was one of them. Taps act on key down: the board sends them on release.
    bool accordion_key(int sc, bool isDown) {
        if (!accordion()) return false;
        switch (sc) {
        case SDL_SCANCODE_LSHIFT: sustainHeld = isDown; if (!isDown) key_up(kSustain); return true;
        case SDL_SCANCODE_LCTRL: colourHeld = isDown; return true;
        case SDL_SCANCODE_LALT: melodyUp = isDown; return true;
        case SDL_SCANCODE_RSHIFT: case SDL_SCANCODE_RCTRL: case SDL_SCANCODE_RALT:
        case SDL_SCANCODE_LGUI: case SDL_SCANCODE_RGUI: return true;   // play and trigger nothing
        default: break;
        }
        if (!isDown) return false;
        switch (sc) {
        case SDL_SCANCODE_Z: set.accLatch = !set.accLatch; if (!set.accLatch) key_up(kLatch); break;
        case SDL_SCANCODE_V: set.accStrum = (set.accStrum + 1) % 3; stop_arp(); key_up(kLatch); break;
        case SDL_SCANCODE_5:   // the left pinky's bottom tap: Split, the chords' octave low / middle / high
            if (!set.accSplit) return true;                     // Both hands: one octave, nothing to do
            set.accChordOct = set.accChordOct >= 1 ? -1 : set.accChordOct + 1;
            lastVoicing.clear();   // voice leading would keep the old octave's voicing where the ranges overlap
            break;
        case SDL_SCANCODE_X: if (set.accSplit) set.accRightFollow = !set.accRightFollow; else set.accChords = !set.accChords; break;
        case SDL_SCANCODE_TAB: set.accColour = !set.accColour; break;
        case SDL_SCANCODE_ESCAPE: panic(); return true;   // STOP: every note off, the latch released
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER:   // the right thumb's tap: chord page 1 <-> 2
            set.accPage = set.accPage == 1 ? 0 : 1;
            break;
        default: return false;
        }
        save_settings();
        return true;
    }
    void key_down(int source, int pianoKey) {
        if (accordion()) {
            lab::Chord c;
            int up = 0;
            if (button_chord(pianoKey, &c, &up)) chord_press(source, pianoKey, c, up);
            else if (button_note(pianoKey) >= 0) press(source, {kMelody + button_note(pianoKey)});
        } else {
            const int midi = midi_of(pianoKey);
            if (midi < 0 || midi > 127) return;
            press(source, notes_for(midi));
        }
        if (down.count(source)) downKey[source] = pianoKey;
    }
    // The picked notes together, as one chord.
    void chord_down(int source) {
        std::vector<int> notes;
        for (int k = 0; k < lab::kPianoKeys; ++k)
            if (picked[static_cast<size_t>(k)] && midi_of(k) >= 0 && midi_of(k) < 128) notes.push_back(midi_of(k));
        press(source, notes);
    }
    // C-4 for a second, through the same capped path as the piano.
    void test_note() {
        key_up(kTest);
        press(kTest, {60});
        testOffAt = SDL_GetTicks() + 1000;
    }
    bool any_picked() const { return std::find(picked.begin(), picked.end(), true) != picked.end(); }
    void press(int source, const std::vector<int>& notes) {
        if (down.count(source) || notes.empty()) return;
        if (hold) {
            auto it = std::find(held.begin(), held.end(), notes.front());
            if (it != held.end()) {   // HOLD latches: the same key again lets the held notes go
                for (int n : notes) {
                    auto h = std::find(held.begin(), held.end(), n);
                    if (h != held.end()) { held.erase(h); end_note(n); }
                }
                down[source] = {};
                return;
            }
        }
        // Never more notes than TrackWerk can play: what does not fit is not started (chords too).
        std::vector<int> started;
        int dropped = 0;
        for (int n : notes) {
            if (refs[n] == 0 && sounding + player.mainCount.load() >= voice_limit()) { ++dropped; continue; }
            start_note(n);
            started.push_back(n);
        }
        if (dropped) status = fmt("Voice limit %d: %d note%s not played", voice_limit(), dropped, dropped > 1 ? "s" : "");
        down[source] = started;
    }
    void key_up(int source) {
        auto it = down.find(source);
        if (it == down.end()) return;
        if (accordion()) {
            int to = -1;
            if (source == chordSource && set.accLatch && source != kLatch && source != kSustain) to = kLatch;
            else if (sustainHeld && source != kSustain) to = kSustain;
            if (to >= 0) {   // the notes (and their Strum and Arp) carry on, held by Latch or Sustain
                const std::vector<int> notes = std::move(it->second);
                down.erase(it);
                downKey.erase(source);
                std::vector<int>& dst = down[to];
                dst.insert(dst.end(), notes.begin(), notes.end());
                for (Pending& p : pending) if (p.source == source) p.source = to;
                if (arp.owner == source) arp.owner = to;
                if (chordSource == source) chordSource = to;
                return;
            }
        }
        pending.erase(std::remove_if(pending.begin(), pending.end(), [&](const Pending& p) { return p.source == source; }), pending.end());
        if (arp.owner == source) stop_arp();
        if (chordSource == source) chordSource = chordKey = -1;
        for (int n : it->second) {
            if (hold) held.push_back(n);
            else end_note(n);
        }
        down.erase(it);
        downKey.erase(source);
    }
    void release_held() {
        for (int n : held) end_note(n);
        held.clear();
    }
    void all_off() {
        down.clear();
        downKey.clear();
        held.clear();
        pending.clear();
        arp = Arp{};
        chordSource = chordKey = -1;
        lastVoicing.clear();
        for (int n = 0; n < 2 * kMelody; ++n)
            if (refs[n] > 0) { refs[n] = 0; send(static_cast<uint8_t>(0x80 | n / kMelody), static_cast<uint8_t>(n % kMelody), 0); }
        sounding = 0;
        testOffAt = 0;
        host->stop_preview(true);
    }
    // STOP: every sound ends now, the MIDI file included, whatever is holding it.
    void panic() {
        player.stop = true;
        all_off();
        engine->stopAllRamped();
        status = "Stopped all sound";
    }

    // ── the instrument ──
    std::string uri_of(const Slot& s) const {
        return s.custom ? studio::custom_uri(s.model, s.macro[0], s.macro[1], s.macro[2])
                        : studio::uri(studio::preset_code(s.model, s.variation));
    }
    // Reads the synth the instrument holds into its slot (after a load).
    void read_slot(int id) {
        Slot& s = slot[id];
        const Instrument& in = project().instruments[static_cast<size_t>(id)];
        s.isSynth = false;
        s.isSound = s.missing = false;
        if (in.instrumentType == songcore::InstrumentType::SOUNDFONT && in.soundfontPath) {
            s.bank = songcore::builtin_sound_bank(*in.soundfontPath);
            if (s.bank.empty()) return;   // your own file (SOUNDFONT FILE)
            s.isSound = true;
            s.sfBank = in.sfBank;
            s.sfPreset = in.sfPreset;
            lab::macros_of(in.filterType, in.filterCut, in.sfOverrides.ampAttack, in.sfOverrides.ampRelease, s.macro);
            s.xy[0] = s.xy[1] = -1;
            s.missing = !bank_present(s.bank);
            return;
        }
        if (!in.sampleFilePath) return;
        const int code = studio::uri_code(in.sampleFilePath->c_str());
        if (code < 0) return;
        s.isSynth = true;
        s.model = studio::preset_model(code);
        s.custom = (code & studio::kCustomFlag) != 0;
        if (s.custom) {
            const char* p = std::strrchr(in.sampleFilePath->c_str(), '/');
            int m = 0, a = 128, b = 128, c = 128;
            if (p && std::sscanf(p, "/p%d-%d-%d-%d", &m, &a, &b, &c) == 4) {
                s.macro[0] = a; s.macro[1] = b; s.macro[2] = c;
            }
            s.variation = 0;
        } else {
            s.variation = studio::preset_variation(code);
            const auto m = studio::preset_macros(code);
            for (int i = 0; i < 3; ++i) s.macro[i] = m[static_cast<size_t>(i)];
        }
        s.params = in.studioSynthParams;
    }
    // Puts the slot's synth on its instrument, the way Studio > Synth does.
    bool apply_slot(int id) {
        Slot& s = slot[id];
        Instrument& in = project().instruments[static_cast<size_t>(id)];
        const std::string uri = uri_of(s);
        const bool bound = in.instrumentType == songcore::InstrumentType::SAMPLER && in.sampleFilePath &&
                           studio::uri_code(in.sampleFilePath->c_str()) >= 0;
        if (bound) {
            if (!host->update_studio_synth(id, uri, s.params)) { status = "Synth change refused"; return false; }
        } else {
            if (!host->load_sample(id, uri)) { status = "Synth load failed"; return false; }
            in.sampleFilePath = uri;
            in.soundfontPath.reset();
            in.instrumentType = songcore::InstrumentType::SAMPLER;
            if (!host->update_studio_synth(id, uri, s.params)) status = "Synth parameters refused";
        }
        in.name = s.custom ? std::string(studio::model_name(s.model)) + " / CUSTOM"
                           : studio::preset_name(studio::preset_code(s.model, s.variation));
        host->push_instrument(id);
        s.isSynth = true;
        return true;
    }
    // FM SYSEX and DX7: the .syx banks of the SysEx folder (after the built-in ones), as Studio lists them.
    pt::ui::FmLibrary fmLib;
    // The instrument's own voice (nullptr: none, the built-in bank plays), to the instrument and the engine.
    void set_fm_voice(const studio::fm_sysex::PackedVoice* v) {
        const Slot& s = slot[active];
        const std::optional<std::array<uint8_t, 128>> voice = v ? std::optional<std::array<uint8_t, 128>>(*v) : std::nullopt;
        if (host->update_studio_synth(active, uri_of(s), s.params, &voice)) ins().fmVoice = voice;
    }
    // After Bank or Voice changed: a file bank's voice is copied into the instrument (the song keeps it, as in
    // Studio); a built-in one needs no copy. The edits of the voice editor go with the old voice.
    void load_fm_voice() {
        const Slot& s = slot[active];
        const int m = s.model;
        if (!studio::is_fm_bank_model(m)) return;
        pt::ui::fm_library_scan(fmLib, *fs);
        const int bank = studio::fm_bank_index(s.params[static_cast<size_t>(studio::fm_bank_param(m))]);
        const int voice = studio::fm_voice_index(s.params[static_cast<size_t>(studio::fm_voice_param(m))]);
        studio::fm_sysex::PackedVoice v{};
        const bool file = bank >= studio::fm_factory_banks(m) && pt::ui::fm_library_voice(fmLib, bank, voice, v, m);
        set_fm_voice(file ? &v : nullptr);
    }
    void pick_model(int model, int variation) {
        Slot& s = slot[active];
        soundView = -1;
        if (ins().instrumentType == songcore::InstrumentType::SOUNDFONT) {   // a synth over a SoundFont: let it go
            host->set_instrument_type(active, songcore::InstrumentType::SAMPLER);
            if (s.isSound) { ins().filterType = "off"; ins().filterCut = 0; }   // the filter the Tone macro set
            ins().sfOverrides = songcore::SFOverrides{};
            sfAsk[active] = sfWait[active] = false;
        }
        s.isSound = false;
        s.model = model;
        s.variation = variation;
        s.custom = false;
        const auto m = studio::preset_macros(studio::preset_code(model, variation));
        for (int i = 0; i < 3; ++i) s.macro[i] = m[static_cast<size_t>(i)];
        s.params = studio::default_synth_params();   // each model reads its own parameters
        s.xy[0] = s.xy[1] = -1;                      // a new engine: the pad's own defaults
        apply_slot(active);
        if (studio::is_fm_bank_model(model)) set_fm_voice(nullptr);   // a named sound plays its built-in voice
    }
    // An instrument field changed: the engine and the notes already sounding hear it.
    void push_edit(const Instrument& before) {
        host->push_instrument(active);
        host->update_studio_voice(before, ins());
    }
    void set_active(int id) {
        if (id == active) return;
        all_off();
        active = id;
        push_rack();
    }
    int device_voices() const { return lab::device(set.device).voices; }
    void save_settings() { lab::save_settings(settingsPath, set); }
    // Synth voices on spare cores (specs/synth-cores.md): the setting, held to the chosen device's cores so its
    // CPU estimate stays honest. Auto: one helper per spare core, at most 3 (more cost more hand-offs than they
    // save with 8 tracks).
    int synth_helpers() const {
        const int devCores = lab::device(set.device).cores;
        const int spare = std::max(0, (devCores > 0 ? devCores : pt::HelperPool::cores()) - 1);
        return std::min(set.synthCores < 0 ? 3 : set.synthCores, spare);
    }
    void apply_cores() { engine->setSynthHelpers(synth_helpers()); }
    // The audio output: reopened on the named device ("" = the system's default).
    bool set_audio_out(const std::string& name) {
        all_off();
        audio->closeStream();
        audio->set_device_name(name);
        const bool ok = audio->openStream();
        if (ok) audio->resumeStream();
        set.audioOut = name;
        save_settings();
        return ok;
    }
    void open_midi(const std::string& name) {
        midiIn.close();
        set.midiIn.clear();
        for (int i = 0; i < midiIn.device_count(); ++i)
            if (midiIn.device_name(i) == name && midiIn.open(i)) { set.midiIn = name; break; }
        save_settings();
    }
};

// ── the panels ───────────────────────────────────────────────────────────────────────────────
void top_bar(Lab& lab) {
    const auto timing = lab.engine->getBlockTiming();
    const lab::Device& dev = lab::device(lab.set.device);
    const double pcLoad = timing.meanLoad / 10.0, pcWorst = timing.worstLoad / 10.0;
    const double devLoad = dev.cpuFactor > 0 ? pcLoad * dev.cpuFactor : pcLoad;
    const double devWorst = dev.cpuFactor > 0 ? pcWorst * dev.cpuFactor : pcWorst;
    PROCESS_MEMORY_COUNTERS pmc{};
    GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc);
    const double memMB = static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
    const int voices = lab.engine->getActiveVoiceCount();

    const ImVec4 red(1.f, .35f, .35f, 1.f), ok(.55f, .9f, .55f, 1.f), warn(1.f, .8f, .3f, 1.f);
    auto col = [&](double pct) { return pct >= 100 ? red : pct >= 70 ? warn : ok; };

    ImGui::SetNextItemWidth(260);
    if (ImGui::BeginCombo("Device", dev.name)) {
        for (int i = 0; i < lab::device_count(); ++i) {
            if (ImGui::Selectable(lab::device(i).name, i == lab.set.device)) { lab.set.device = i; lab.save_settings(); lab.apply_cores(); }
            text_tooltip(lab::device(i).basis);
        }
        ImGui::EndCombo();
    }
    text_tooltip(std::string(dev.basis) + "\nAn estimate from published specs, not a measurement.");
    ImGui::SameLine(0, 24);
    {
        // Louder in the headphones only: after the instrument, its effects and the MIDI parts.
        ImGui::SetNextItemWidth(130);
        int& db = lab.set.outputDb;
        if (ImGui::SliderInt("Output", &db, 0, lab::kMaxOutputDb, "+%d dB") | slider_wheel(&db, 0, lab::kMaxOutputDb)) lab.player.outGain = std::pow(10.f, db / 20.f);
        if (ImGui::IsItemDeactivatedAfterEdit()) lab.save_settings();
        text_tooltip("Makes everything you hear louder, to judge sounds in headphones. It changes nothing in the "
                     "instrument or what TrackWerk would play. CLIP lights when the boost pushes past full scale: "
                     "then the peaks are flattened, so turn it down.\nCtrl+click to type a value.");
        static Uint32 clipUntil = 0;
        if (lab.player.clipped.exchange(false)) clipUntil = SDL_GetTicks() + 1000;
        ImGui::SameLine();
        if (!SDL_TICKS_PASSED(SDL_GetTicks(), clipUntil)) ImGui::TextColored(red, "CLIP");
        else ImGui::TextDisabled("CLIP");
    }
    ImGui::SameLine(0, 24);
    ImGui::TextColored(col(devLoad), dev.cpuFactor > 0 ? "CPU %.1f%% (peak %.1f%%) on device" : "CPU %.1f%% (peak %.1f%%)",
                       devLoad, devWorst);
    text_tooltip(fmt("The audio callback's share of its time, last second.\nPC: %.2f%% mean, %.2f%% peak. "
                     "Late blocks since start: %lld.\nOn a device: the PC cost times %.1f (estimate).\n"
                     "Synth cores: %d helper(s) beside the audio thread (Settings).",
                     pcLoad, pcWorst, static_cast<long long>(timing.lateBlocks), dev.cpuFactor, lab.engine->synthHelpers()));
    ImGui::SameLine(0, 24);
    const double memPct = dev.ramMB > 0 ? 100.0 * memMB / dev.ramMB : 0.0;
    if (dev.ramMB > 0) ImGui::TextColored(col(memPct), "RAM %.0f / %d MB", memMB, dev.ramMB);
    else ImGui::Text("RAM %.0f MB", memMB);
    text_tooltip(fmt("The Lab's whole process. Audio buffers: %.1f MB.",
                     static_cast<double>(lab.engine->audio_memory_bytes()) / (1024.0 * 1024.0)));
    ImGui::SameLine(0, 24);
    const int notes = lab.sounding.load() + lab.player.mainCount.load();
    // Past 100% on the chosen device the Lab plays only the voices that device could carry (from the cost per
    // voice now), so new notes stop starting as at the app's voice limit. Back to full once it is light again.
    if (dev.cpuFactor <= 0) lab.loadCap = lab::kAppVoices;
    else if (notes > 0 && devWorst >= 100.0) lab.loadCap = std::clamp(static_cast<int>(100.0 * notes / devWorst), 1, lab::kAppVoices);
    else if (devWorst < 70.0) lab.loadCap = lab::kAppVoices;
    ImGui::TextColored(notes >= lab.voice_limit() ? warn : ok, "Voices %d / %d", notes, lab.voice_limit());
    text_tooltip(fmt("Notes the instrument under test sounds, against TrackWerk's limit (%d).\n"
                     "Engine voices, release tails included: %d.", lab.voice_limit(), voices));
    if (lab.set.visuals) {
        ImGui::SameLine(0, 24);
        ImGui::TextColored(lab.pics.ms > 1.0 ? warn : ok, "Visuals %.2f ms", lab.pics.ms);
        text_tooltip("Time to draw the synth pictures and send them to the screen, per drawing (30 a second). "
                     "The budget is about 1 ms. Turn them off in Settings.");
    }
    if (devWorst >= 100.0) {
        ImGui::SameLine(0, 24);
        ImGui::TextColored(red, "TOO HEAVY: this device would crackle; voices cut to %d", lab.loadCap);
    }
    if (timing.lateBlocks > 0) {
        ImGui::SameLine(0, 24);
        ImGui::TextColored(warn, "Dropouts on this PC: %lld", static_cast<long long>(timing.lateBlocks));
    }
}

// Shows one picture: a place on the canvas, `draw(canvas, x, y)` when this frame redraws, and its part of
// the texture at `scale`. Starts a new row when it would not fit on this one.
template <class F> void picture(Lab& lab, int w, int h, float scale, const std::string& tip, F&& draw) {
    Pictures& p = lab.pics;
    int x = 0, y = 0;
    if (!lab.set.visuals || !p.canvas || !p.tex || !p.alloc(w, h, x, y)) return;
    const ImVec2 size(w * scale, h * scale);
    const float right = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
    if (ImGui::GetCursorScreenPos().x + size.x > right && ImGui::GetCursorScreenPos().x > ImGui::GetWindowPos().x + 30.f)
        ImGui::NewLine();
    if (p.draw) {
        const Uint64 t0 = SDL_GetPerformanceCounter();
        p.canvas->set_clip(x, y, w, h);
        draw(*p.canvas, x, y);
        p.canvas->reset_clip();
        p.spent += 1000.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0) / static_cast<double>(SDL_GetPerformanceFrequency());
    }
    const float W = static_cast<float>(pt::ui::DESIGN_W), H = static_cast<float>(pt::ui::DESIGN_H);
    ImGui::Image(static_cast<ImTextureID>(reinterpret_cast<intptr_t>(p.tex)), size, ImVec2(x / W, y / H), ImVec2((x + w) / W, (y + h) / H));
    text_tooltip(tip);
}
constexpr float kSmallScale = 1.5f;   // a small picture beside 92-pixel knobs: 225 x 90

// What an unset control plays as: a folder synth's named sound carries its own values.
int control_default(const Slot& s, const studio::SynthControl& c) {
    if (const studio::FolderSynthInfo* f = studio::folder_synth(s.model))
        if (!s.custom && s.variation >= 0 && s.variation < f->presetCount && f->presets[s.variation].controls && c.slot >= 0 && c.slot < f->controlCount)
            return f->presets[s.variation].controls[c.slot];
    return c.def;
}
int control_value(const Slot& s, const studio::SynthControl& c) {
    const int v = c.slot >= 0 && c.slot < studio::kSynthParams ? s.params[static_cast<size_t>(c.slot)] : -1;
    return v >= 0 ? v : control_default(s, c);
}

// The pictures a group of controls calls for (envelope, filter, LFO, shaper), from its roles.
void group_pictures(Lab& lab, const Slot& s, const std::string& group) {
    using studio::ControlRole;
    namespace vis = pt::ui::visuals;
    const int model = s.model, cc = studio::synth_control_count(model);
    float val[16] = {};
    bool  has[16] = {};
    int   typeIndex = -1;
    for (int i = 0; i < cc; ++i) {
        const studio::SynthControl c = studio::synth_control(model, i);
        if (group != c.group) continue;
        const int r = static_cast<int>(c.role);
        if (r <= 0 || r >= 16 || has[r]) continue;
        has[r] = true;
        val[r] = control_value(s, c) / 255.f;
        if (c.role == ControlRole::FILTER_TYPE) typeIndex = i;
    }
    auto on = [&](ControlRole r) { return has[static_cast<int>(r)]; };
    auto v = [&](ControlRole r) { return val[static_cast<int>(r)]; };
    const Pictures& p = lab.pics;
    if (on(ControlRole::ENV_ATTACK) || on(ControlRole::ENV_DECAY) || on(ControlRole::ENV_RELEASE) || on(ControlRole::ENV_SUSTAIN)) {
        vis::Envelope e;
        e.attack = v(ControlRole::ENV_ATTACK);
        e.hold = v(ControlRole::ENV_HOLD);
        e.decay = v(ControlRole::ENV_DECAY);
        e.sustains = on(ControlRole::ENV_SUSTAIN) || on(ControlRole::ENV_RELEASE);
        e.sustain = on(ControlRole::ENV_SUSTAIN) ? v(ControlRole::ENV_SUSTAIN) : 0.f;
        e.release = v(ControlRole::ENV_RELEASE);
        const float d = p.dot(e);
        picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, group + ": the envelope its knobs draw; the dot is the playing note.",
                [&](pt::ui::Canvas& c, int x, int y) { vis::draw_envelope(c, x, y, vis::kSmallW, vis::kSmallH, e, d, group, p.theme); });
        knob_next();
    }
    if (on(ControlRole::FILTER_CUTOFF)) {
        int type = 1;
        if (typeIndex >= 0) {
            std::string t = studio::synth_control_value(model, typeIndex, control_value(s, studio::synth_control(model, typeIndex)));
            std::transform(t.begin(), t.end(), t.begin(), ::tolower);
            type = t.find("hp") != std::string::npos || t.find("high") != std::string::npos ? 2
                 : t.find("bp") != std::string::npos || t.find("band") != std::string::npos ? 3 : 1;
        }
        const float cut = v(ControlRole::FILTER_CUTOFF), res = v(ControlRole::FILTER_RES);
        picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, group + ": the filter's response; the line is the cutoff.",
                [&](pt::ui::Canvas& c, int x, int y) { vis::draw_filter(c, x, y, vis::kSmallW, vis::kSmallH, type, cut, res, group, p.theme); });
        knob_next();
    }
    if (on(ControlRole::LFO_RATE) || on(ControlRole::LFO_SHAPE)) {
        const float hz = .1f * std::pow(200.f, v(ControlRole::LFO_RATE));
        const int shape = on(ControlRole::LFO_SHAPE) ? std::min(9, static_cast<int>(v(ControlRole::LFO_SHAPE) * 10.f)) : 1;
        const float phase = std::fmod(p.since_on() * hz, 1.f);
        picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, group + ": the LFO's shape; the dot is where it is now.",
                [&](pt::ui::Canvas& c, int x, int y) { vis::draw_lfo(c, x, y, vis::kSmallW, vis::kSmallH, shape, phase, group, p.theme); });
        knob_next();
    }
    if (on(ControlRole::DRIVE) || on(ControlRole::FOLD)) {
        const bool fold = on(ControlRole::FOLD);
        const float amount = fold ? v(ControlRole::FOLD) : v(ControlRole::DRIVE);
        picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, group + ": what the drive does to the wave (in across, out up).",
                [&](pt::ui::Canvas& c, int x, int y) { vis::draw_shaper(c, x, y, vis::kSmallW, vis::kSmallH, amount, fold, group, p.theme); });
        knob_next();
    }
}

// The note's real volume shape. No synth has an amp envelope of its own: a held note is the gate (flat until
// let go), a struck one rings out by itself; the instrument's first AHD/ADSR MOD sent to VOL shapes it, as in
// TrackWerk. Without one, letting go is a 5 ms fade.
void amp_picture(Lab& lab, const Slot& s) {
    namespace vis = pt::ui::visuals;
    const Pictures& p = lab.pics;
    const bool struck = studio::synth_needs_strike(s.model);
    vis::Envelope e{0.f, 0.f, 0.f, 1.f, 0.f, true};
    std::string title = struck ? "AMP: RINGS OUT" : "AMP: GATE";
    std::string tip = struck ? "Volume: this synth is struck, so each note rings out by itself. A MOD set to AHD or ADSR with DEST VOL shapes it further."
                             : "Volume: this synth has no envelope of its own, so a note holds until let go, then a 5 ms fade. "
                               "Set a MOD on the Instrument tab to AHD or ADSR and DEST VOL to shape it.";
    if (struck) { e.decay = .55f; e.sustains = false; e.sustain = 0.f; }
    for (size_t i = 0; i < lab.ins().modSlots.size(); ++i) {
        const songcore::ModSlot& m = lab.ins().modSlots[i];
        if (m.dest != songcore::ModDest::VOLUME) continue;
        const bool adsr = m.type == songcore::ModType::ADSR || m.type == songcore::ModType::TRIG;
        const bool ahd = m.type == songcore::ModType::AHD || m.type == songcore::ModType::DRUM;
        if (!adsr && !ahd) continue;
        e = vis::Envelope{m.attack / 255.f, ahd ? m.hold / 255.f : 0.f, m.decay / 255.f, adsr ? m.sustain / 255.f : 0.f,
                          adsr ? m.release / 255.f : 0.f, adsr};
        title = fmt("AMP: MOD %d", static_cast<int>(i) + 1);
        tip = fmt("Volume: the instrument's MOD %d (%s to VOL) shapes every note of this synth.", static_cast<int>(i) + 1,
                  songcore::mod_type_display_name(m.type));
        break;
    }
    const float d = p.dot(e);
    picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, tip,
            [&](pt::ui::Canvas& c, int x, int y) { vis::draw_envelope(c, x, y, vis::kSmallW, vis::kSmallH, e, d, title, p.theme); });
}

// REAL INSTRUMENTS' pictures, the synths' own (ui/synth_visuals.h): the live wave (draw_scene's wave design, the
// macros as bars), the volume envelope from Attack, DEC, SUS and Release, and the filter Tone moves.
constexpr int kSoundSceneModel = -1000;   // not a synth: draw_scene's plain live-wave design
struct SoundPictures {
    std::string name;                  // the scene's title
    pt::ui::visuals::Envelope env;
    bool bankTimes = false;            // a part of the envelope is the bank's own (drawn as a typical shape)
    int filterType = 0;                // draw_filter: 0 off, 1 low pass, 2 high pass
    float cut = 1.f, res = 0.f;
};
SoundPictures sound_pictures(const Instrument& in) {
    SoundPictures p;
    p.name = "REAL INSTRUMENTS: " + in.name;
    // An override's time (tsf_ovr_to_secs) as the knob position envelope pictures draw (envelope_dot: .005 + 4 v^2 s).
    auto pos = [&](int v, float bank) {
        if (v < 0) { p.bankTimes = true; return bank; }
        const float secs = 0.001f * std::pow(10000.f, v / 255.f);
        return std::clamp(std::sqrt(std::max(0.f, secs - .005f) / 4.f), 0.f, 1.f);
    };
    // shortcut: the bank's own times are not read from the loaded sound (tsf keeps them private, the audio thread's);
    // a typical shape stands in for them. Read them through an engine call if the picture must match the bank.
    p.env.attack = pos(in.sfOverrides.ampAttack, .05f);
    p.env.decay = pos(in.sfOverrides.ampDecay, .35f);
    p.env.sustain = in.sfOverrides.ampSustain < 0 ? (p.bankTimes = true, .7f) : in.sfOverrides.ampSustain / 255.f;
    p.env.release = pos(in.sfOverrides.ampRelease, .3f);
    p.env.sustains = true;
    p.filterType = in.filterType == "lp" ? 1 : in.filterType == "hp" ? 2 : 0;
    p.cut = in.filterCut / 255.f;
    p.res = in.filterRes / 255.f;
    return p;
}

// The live wave of what plays, full width, as the synths' big picture.
void sound_scene(Lab& lab, const Slot& s) {
    namespace vis = pt::ui::visuals;
    Pictures& p = lab.pics;
    const SoundPictures sp = sound_pictures(lab.ins());
    vis::SceneInput in;
    in.model = kSoundSceneModel;
    in.name = sp.name;
    in.wave = p.wave.data();
    in.waveCount = static_cast<int>(p.wave.size());
    for (int i = 0; i < 3; ++i) in.macro[i] = s.macro[i] / 255.f;
    in.ms = p.now;
    // Beside the list: as wide as the column, at most life size, so the list keeps its height.
    const float scale = std::clamp(ImGui::GetContentRegionAvail().x / vis::kSceneW, .6f, 1.f);
    picture(lab, vis::kSceneW, vis::kSceneH, scale, "The sound, live: the wave you hear (Tone changes its shape), with macros A, B, C.",
            [&](pt::ui::Canvas& c, int x, int y) { vis::draw_scene(c, x, y, vis::kSceneW, vis::kSceneH, in, p.scene, p.theme); });
}

// The envelope and the filter, beside the macros.
void sound_small_pictures(Lab& lab) {
    namespace vis = pt::ui::visuals;
    const Pictures& p = lab.pics;
    const SoundPictures sp = sound_pictures(lab.ins());
    const float d = p.dot(sp.env);
    picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale,
            sp.bankTimes ? "Volume: Attack, DEC, SUS and Release. Parts left at \"bank\" are drawn as a typical shape; "
                           "the dot is the playing note."
                         : "Volume: Attack, DEC, SUS and Release; the dot is the playing note.",
            [&](pt::ui::Canvas& c, int x, int y) { vis::draw_envelope(c, x, y, vis::kSmallW, vis::kSmallH, sp.env, d, "AMP", p.theme); });
    knob_next();
    picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, "Tone's filter: lower is a low-pass (darker), higher a high-pass (thinner); RES is its resonance.",
            [&](pt::ui::Canvas& c, int x, int y) { vis::draw_filter(c, x, y, vis::kSmallW, vis::kSmallH, sp.filterType, sp.cut, sp.res, "TONE", p.theme); });
}

// The XY pad's targets: continuous controls only. 0-2 = macro A-C, 100 + slot = an engine control.
const char* const kSoundMacros[3] = {"TONE", "ATTACK", "RELEASE"};

std::vector<int> xy_targets(const Slot& s) {
    if (s.isSound) return {0, 1, 2};
    std::vector<int> out;
    int values[studio::kMaxChoices];
    for (int i = 0; i < studio::macro_count(s.model); ++i)
        if (studio::synth_macro_choices(s.model, i, values) == 0) out.push_back(i);
    for (int i = 0; i < studio::synth_control_count(s.model); ++i)
        if (studio::synth_control_kind(s.model, i) == studio::ControlKind::CONTINUOUS) out.push_back(100 + studio::synth_control(s.model, i).slot);
    return out;
}
// The pad's default axes: PLAITS timbre and morph (harmonics picks the sound), else the first two continuous macros.
int xy_default(const Slot& s, int axis) {
    if (s.isSound) return axis == 0 ? 0 : 2;
    int values[studio::kMaxChoices];
    std::vector<int> macros;
    for (int i = 0; i < studio::macro_count(s.model); ++i)
        if (studio::synth_macro_choices(s.model, i, values) == 0) macros.push_back(i);
    if (is_plaits(s.model) && macros.size() >= 2 && macros[macros.size() - 2] == 1) return axis == 0 ? 1 : 2;
    return static_cast<int>(macros.size()) > axis ? macros[static_cast<size_t>(axis)] : -1;
}
int xy_axis(const Slot& s, int axis) { return s.xy[axis] >= 0 ? s.xy[axis] : xy_default(s, axis); }
std::string xy_name(const Slot& s, int target) {
    if (target < 0) return "---";
    if (s.isSound) return target < 3 ? fmt("%c %s", 'A' + target, kSoundMacros[target]) : std::string("---");
    if (target < 100) return fmt("%c %s", 'A' + target, studio::macro_name(s.model, target));
    for (int i = 0; i < studio::synth_control_count(s.model); ++i)
        if (studio::synth_control(s.model, i).slot == target - 100) return studio::synth_control(s.model, i).name;
    return "---";
}
int xy_get(const Slot& s, int target) {
    if (target < 100) return s.macro[target];
    for (int i = 0; i < studio::synth_control_count(s.model); ++i) {
        const studio::SynthControl c = studio::synth_control(s.model, i);
        if (c.slot == target - 100) return control_value(s, c);
    }
    return 0;
}
void xy_set(Slot& s, int target, int v) {
    v = std::clamp(v, 0, 255);
    if (target < 100) { s.macro[target] = v; s.custom = true; }
    else s.params[static_cast<size_t>(target - 100)] = v;
}

// The XY pad: two continuous controls, X across and Y up (xy_axis), reassignable with the two lists under it.
// Mouse: drag; gamepad: hold A on it and press the D-pad.
bool xy_pad(Lab& lab, Slot& s) {
    namespace vis = pt::ui::visuals;
    const int tx = xy_axis(s, 0), ty = xy_axis(s, 1);
    if (tx < 0 || ty < 0) return false;
    const int w = 200, h = 96;
    const Pictures& p = lab.pics;
    const int a = xy_get(s, tx), b = xy_get(s, ty);
    const Uint64 now = p.now;
    const std::string tip = fmt("XY pad: across is %s, up is %s. Drag it, or hold A on it and press the D-pad. "
                                "The two lists under it pick what it moves.", xy_name(s, tx).c_str(), xy_name(s, ty).c_str());
    ImGui::BeginGroup();
    picture(lab, w, h, kSmallScale, tip,
            [&](pt::ui::Canvas& c, int x, int y) { vis::draw_xy_pad(c, x, y, w, h, a, b, "", p.theme); });
    bool changed = false;
    if (lab.set.visuals) {
        const ImVec2 min = ImGui::GetItemRectMin(), max = ImGui::GetItemRectMax();
        const ImVec2 after = ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos(min);
        ImGui::InvisibleButton("xy", ImVec2(max.x - min.x, max.y - min.y));
        const float inner = 8.f * kSmallScale;
        int nx = a, ny = b;
        if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            const ImVec2 m = ImGui::GetIO().MousePos;
            nx = static_cast<int>((m.x - min.x - inner) / (max.x - min.x - 2 * inner) * 255.f);
            ny = static_cast<int>((1.f - (m.y - min.y - inner) / (max.y - min.y - 2 * inner)) * 255.f);
        }
        if (ImGui::IsItemFocused() && ImGui::IsKeyDown(ImGuiKey_GamepadFaceDown)) {
            const int step = ImGui::IsKeyDown(ImGuiKey_GamepadFaceRight) ? 16 : 4;
            if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight)) nx += step;
            if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft)) nx -= step;
            if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp)) ny += step;
            if (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown)) ny -= step;
        }
        text_tooltip(tip);
        if (std::clamp(nx, 0, 255) != a) { xy_set(s, tx, nx); changed = true; }
        if (std::clamp(ny, 0, 255) != b) { xy_set(s, ty, ny); changed = true; }
        ImGui::SetCursorScreenPos(after);
    }
    // X and Y: list controls, so a gamepad reassigns them as it steps any list (A + Left / Right).
    const std::vector<int> targets = xy_targets(s);
    std::vector<std::string> names;
    for (int t : targets) names.push_back(xy_name(s, t));
    for (int axis = 0; axis < 2; ++axis) {
        int at = 0, reset = 0;
        for (size_t k = 0; k < targets.size(); ++k) {
            if (targets[k] == xy_axis(s, axis)) at = static_cast<int>(k);
            if (targets[k] == xy_default(s, axis)) reset = static_cast<int>(k);
        }
        if (axis == 1) ImGui::SameLine();
        if (chooser(axis == 0 ? "PAD X" : "PAD Y", &at, names, reset, 146.f)) s.xy[axis] = targets[static_cast<size_t>(at)];
        text_tooltip(fmt("What the XY pad moves %s. Only controls that sweep smoothly are offered (no lists such as a patch or a chord). "
                         "A new engine goes back to its own pair.\n\nClick the sides or hold A + Left / Right to step, the middle for the whole list.",
                         axis == 0 ? "across" : "up"));
    }
    ImGui::EndGroup();
    return changed;
}

// Every listed model and its measured CPU (measure_cpu), one model a frame from the Lab's start.
struct CpuTable {
    std::vector<int> models;
    std::unordered_map<int, float> cost;
    size_t measured = 0;
    void step() {
        if (models.empty()) {
            const int listed = studio::model_count() + studio::folder_built_count();
            for (int i = 0; i < listed; ++i)
                models.push_back(i < studio::model_count() ? i : studio::folder_built_model(i - studio::model_count()));
        }
        if (measured < models.size()) { cost[models[measured]] = measure_cpu(models[measured]); ++measured; }
    }
    float of(int model) const { auto it = cost.find(model); return it == cost.end() ? -1.f : it->second; }
} gCpu;

// A merged synth's engines in picker order (the shared table's), EXTRA SYNTHS left out: they are listed on their own.
std::vector<int> engines_of(int model) {
    std::vector<int> out;
    if (const Merged* g = merged_of(model))
        for (const auto& e : *g)
            if (!studio::synth_is_extra(e.model)) out.push_back(e.model);
    return out;
}

// ── the built-in sounds (specs/built-in-sounds.md) ──────────────────────────────────────────────
const char* const kSoundGroupInfo[lab::kSoundGroups] = {
    "Pianos, electric pianos, organs, harpsichord, clavinet.",
    "Guitars (nylon, steel, jazz, clean, overdrive, distortion), harp, banjo, sitar, koto, ukulele, mandolin.",
    "Upright, finger, pick, fretless, slap and synth basses.",
    "Violin, viola, cello, sections, orchestra, choir, voices.",
    "Trumpet, trombone, horn, tuba, sections.",
    "Sax, clarinet, oboe, bassoon, flutes, recorder, pan pipes, ocarina, harmonica, accordion, bagpipe.",
    "Vibes, marimba, xylophone, bells, timpani, steel drums, world percussion, drum kits.",
    "The banks' synth leads, pads and sound effects; at the end, each bank's All patches."};

// The catalog's entry for the slot's sound (its starting macros, its group), or nullptr (an All patches pick).
const lab::Sound* sound_entry(const Lab& lab, const Slot& s) {
    for (const lab::Sound& e : lab.sounds.sounds)
        if (!e.all && e.bankFile == s.bank && e.sfBank == s.sfBank && e.sfPreset == s.sfPreset) return &e;
    return nullptr;
}

// REAL INSTRUMENTS (the built-in sounds: its categories, then a category's list on the Sound tab) and SOUNDFONT
// FILE, two entries at the top of the synth list. `f`: the search, upper case.
void sound_entries(Lab& lab, const std::string& f) {
    const bool real = f.empty() || std::string("REAL INSTRUMENTS").find(f) != std::string::npos;
    const bool file = f.empty() || std::string("SOUNDFONT FILE").find(f) != std::string::npos;
    if (!real && !file) return;
    ImGui::SeparatorText("SAMPLED");
    auto open = [&](int view) {
        lab.soundView = view;
        lab.tabStep = -lab.tab;   // to the Sound tab
    };
    const Slot& s = lab.slot[lab.active];
    ImGui::Indent(10.f);
    if (real) {
        const bool on = lab.soundView == Lab::kCategories || (lab.soundView >= 0 && lab.soundView < lab::kSoundGroups) ||
                        (lab.soundView < 0 && s.isSound);
        // Picked again while on: back to the categories.
        if (ImGui::Selectable("     REAL INSTRUMENTS##real", on)) open(Lab::kCategories);
        text_tooltip("Realistic instruments from the built-in General MIDI banks: pick a category (Keys, Guitar, Strings...), "
                     "then a sound, ordered by instrument.");
        const std::string c = fmt("%d", static_cast<int>(std::count_if(lab.sounds.sounds.begin(), lab.sounds.sounds.end(),
                                                                         [](const lab::Sound& e) { return !e.all; })));
        ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(c.c_str()).x);
        ImGui::TextDisabled("%s", c.c_str());
    }
    if (file) {
        if (ImGui::Selectable("     SOUNDFONT FILE##file", lab.soundView == Lab::kSoundFontFile)) open(Lab::kSoundFontFile);
        text_tooltip("Your own .sf2 or .sf3, the classic way: load the file, then pick the instrument inside it on PATCH. "
                     "Kept apart from the built-in sounds.");
    }
    ImGui::Unindent(10.f);
}

// REAL INSTRUMENTS' 8 categories, each with its count; the problems the index scan skipped, if any.
void sound_categories(Lab& lab) {
    ImGui::SeparatorText("Categories");
    if (!lab.sounds.problems.empty()) {
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.f, .8f, .3f, 1.f), "(%d skipped)", static_cast<int>(lab.sounds.problems.size()));
        std::string all;
        for (size_t i = 0; i < lab.sounds.problems.size() && i < 20; ++i) all += lab.sounds.problems[i] + "\n";
        text_tooltip("Index lines or banks left out, never trusted (all of them in SynthLab\\sounds-log.txt):\n\n" + all);
    }
    if (lab.sounds.banks.empty()) { ImGui::TextDisabled("No banks in Sounds\\Built-in yet."); return; }
    const Slot& s = lab.slot[lab.active];
    const lab::Sound* playing = s.isSound ? sound_entry(lab, s) : nullptr;
    for (int g = 0; g < lab::kSoundGroups; ++g) {
        int n = 0;
        for (const lab::Sound& e : lab.sounds.sounds) n += e.group == g;
        if (ImGui::Selectable(fmt("%s##sg%d", lab::kSoundGroupNames[g], g).c_str(), playing && playing->group == g))
            lab.soundView = g;
        text_tooltip(kSoundGroupInfo[g]);
        const std::string c = fmt("%d", n);
        ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(c.c_str()).x);
        ImGui::TextDisabled("%s", c.c_str());
    }
}

// A macro's position as heard: what the instrument does there.
std::string sound_macro_text(int i, int v) {
    if (v == 128) return "bank";
    const lab::SoundShape s = lab::shape_of(v, v, v);
    if (i == 0) return fmt(std::strcmp(s.filterType, "lp") == 0 ? "darker %02X" : "thinner %02X", s.filterCut);
    const double secs = 0.001 * std::pow(10000.0, (i == 1 ? s.attack : s.release) / 255.0);   // tsf_ovr_to_secs
    return secs < 1.0 ? fmt("%.0f ms", secs * 1000.0) : fmt("%.1f s", secs);
}

// SOUNDFONT FILE: your own .sf2 / .sf3, as on INSTRUMENT: LOAD the file, then the instrument inside it on PATCH.
void user_soundfont_view(Lab& lab) {
    Instrument& in = lab.ins();
    if (ImGui::Button("LOAD SoundFont file...")) {
        const std::string path = file_dialog(false, lab.fs->soundfonts_directory(), "", 2);
        if (!path.empty()) { lab.all_off(); lab.load_user_soundfont(path); }
    }
    text_tooltip("Your own .sf2 or .sf3: load the file, then pick the instrument inside it on PATCH. Nothing about your own files "
                 "changes; they are kept apart from the built-in groups.");
    const bool user = in.instrumentType == songcore::InstrumentType::SOUNDFONT && in.soundfontPath &&
                      songcore::builtin_sound_bank(*in.soundfontPath).empty();
    if (!user) { ImGui::TextDisabled("No SoundFont file on this instrument yet."); return; }
    if (lab.userPath != *in.soundfontPath) {   // another instrument, or a .pti: that file's list
        lab.userPath = *in.soundfontPath;
        lab.userPresets.clear();
        pt::sf_read_preset_list(songcore::resolve_media_path(lab.userPath, lab.host->media_roots()).c_str(), lab.userPresets);
    }
    ImGui::TextUnformatted(std::filesystem::u8path(lab.userPath).filename().u8string().c_str());
    if (lab.userPresets.empty()) { ImGui::TextDisabled("The file is not there: the instrument is silent."); return; }
    std::vector<std::string> names;
    int at = 0;
    for (size_t k = 0; k < lab.userPresets.size(); ++k) {
        const pt::SfPreset& p = lab.userPresets[k];
        names.push_back(fmt("%03d:%03d %s", p.bank, p.preset, p.name.c_str()));
        if (p.bank == in.sfBank && p.preset == in.sfPreset) at = static_cast<int>(k);
    }
    if (chooser("PATCH", &at, names, 0, 360.f)) {
        const pt::SfPreset& p = lab.userPresets[static_cast<size_t>(at)];
        in.sfBank = p.bank;
        in.sfPreset = p.preset;
        in.name = p.name;
        lab.host->push_instrument(lab.active);
        lab.sfAsk[lab.active] = true;
        lab.sfWait[lab.active] = false;
        lab.sfStart[lab.active] = SDL_GetTicks();
    }
    text_tooltip("The instrument inside the file, bank:preset and its name. Click the sides or hold A + Left / Right to step, the middle "
                 "for the whole list.");
}

// The Sound tab: a group's list (ordered by instrument, bank tags where two banks have the same sound), the macros, the XY
// pad and the INSTRUMENT screen's knobs; or SOUNDFONT FILE.
void sounds_page(Lab& lab) {
    Slot& s = lab.slot[lab.active];
    Instrument& in = lab.ins();
    const bool soundfont = in.instrumentType == songcore::InstrumentType::SOUNDFONT && in.soundfontPath.has_value();
    // What plays now.
    if (soundfont) {
        ImGui::Text("%s", in.name.c_str());
        ImGui::SameLine();
        if (s.isSound) ImGui::TextDisabled("(%s, %d:%d)", s.bank.c_str(), s.sfBank, s.sfPreset);
        else ImGui::TextDisabled("(your file, %d:%d)", in.sfBank, in.sfPreset);
        if (s.missing) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.f, .35f, .3f, 1.f), "MISSING SOUND");
            text_tooltip(fmt("%s is not in %s, so this instrument plays silence. Put the bank back there and pick the sound again; "
                             "the song keeps naming it.", s.bank.c_str(), lab.soundsDir.c_str()));
        }
        if (lab.sound_loading(lab.active)) {
            ImGui::SameLine();
            ImGui::TextColored(ImVec4(1.f, .8f, .3f, 1.f), "LOADING%.*s", static_cast<int>(1 + SDL_GetTicks() / 300 % 3), "...");
            text_tooltip("Its samples load off the audio thread (an SF3 decodes them: seconds on a handheld). The old sound plays until then.");
        }
    } else {
        ImGui::TextDisabled("Pick a sound: it takes the place of the instrument's synth or sample.");
    }
    int group = lab.soundView;
    if (group < 0) {
        const lab::Sound* e = s.isSound ? sound_entry(lab, s) : nullptr;
        group = e ? e->group : s.isSound ? lab::kSoundGroups - 1 : Lab::kSoundFontFile;
    }
    if (group == Lab::kSoundFontFile) {
        ImGui::SeparatorText("SOUNDFONT FILE");
        user_soundfont_view(lab);
        return;
    }
    // Where you are: REAL INSTRUMENTS > the category, and one click back to the categories.
    const bool categories = group == Lab::kCategories;
    ImGui::BeginDisabled(categories);
    if (ImGui::Button("< CATEGORIES")) lab.soundView = Lab::kCategories;
    ImGui::EndDisabled();
    text_tooltip("Back to REAL INSTRUMENTS' categories. Picking REAL INSTRUMENTS in the list does the same.");
    ImGui::SameLine();
    if (categories) ImGui::TextUnformatted("REAL INSTRUMENTS");
    else ImGui::Text("REAL INSTRUMENTS  >  %s", lab::kSoundGroupNames[group]);
    ImGui::BeginChild("soundlist", ImVec2(300, std::max(240.f, ImGui::GetContentRegionAvail().y)), ImGuiChildFlags_Borders);
    const std::vector<lab::ListedSound> list = categories ? std::vector<lab::ListedSound>() : lab::group_list(lab.sounds, group);
    if (categories) sound_categories(lab);
    else if (list.empty()) ImGui::TextDisabled(lab.sounds.banks.empty() ? "No banks in Sounds\\Built-in yet." : "No sounds in this category.");
    for (const lab::ListedSound& l : list) {
        const lab::Sound& e = *l.sound;
        const bool sel = e.all ? lab.allBank == e.bankFile
                               : s.isSound && s.bank == e.bankFile && s.sfBank == e.sfBank && s.sfPreset == e.sfPreset;
        if (ImGui::Selectable(fmt("%s##%s:%d", l.label.c_str(), e.bankFile.c_str(), e.line).c_str(), sel) && !sel) {
            if (e.all) lab.allBank = e.bankFile;
            else {
                lab.allBank.clear();
                lab.pick_sound(e.bankFile, e.sfBank, e.sfPreset, e.macro, e.name + " " + e.tag);
                lab.soundView = group;
            }
        }
        std::string own;
        for (const lab::SoundBank& b : lab.sounds.banks)
            if (b.file == e.bankFile)
                for (const pt::SfPreset& p : b.presets) if (p.bank == e.sfBank && p.preset == e.sfPreset) own = p.name;
        text_tooltip(e.all ? fmt("Every preset of %s, by its own name, on PATCH.", e.bankFile.c_str())
                           : fmt("%s, preset %d:%d (\"%s\" in the bank).", e.bankFile.c_str(), e.sfBank, e.sfPreset, own.c_str()));
    }
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginGroup();
    sound_scene(lab, s);
    if (!lab.allBank.empty() && group == lab::kSoundGroups - 1) {   // All patches: the bank's whole list
        for (const lab::SoundBank& b : lab.sounds.banks) {
            if (b.file != lab.allBank) continue;
            std::vector<std::string> names;
            int at = 0;
            for (size_t k = 0; k < b.presets.size(); ++k) {
                names.push_back(fmt("%03d:%03d %s", b.presets[k].bank, b.presets[k].preset, b.presets[k].name.c_str()));
                if (s.isSound && s.bank == b.file && b.presets[k].bank == s.sfBank && b.presets[k].preset == s.sfPreset) at = static_cast<int>(k);
            }
            if (chooser("PATCH", &at, names, 0, 360.f)) {
                const pt::SfPreset& p = b.presets[static_cast<size_t>(at)];
                const int mid[3] = {128, 128, 128};
                lab.pick_sound(b.file, p.bank, p.preset, mid, p.name + " " + b.tag);
                lab.soundView = group;
            }
            text_tooltip(fmt("All patches of %s: every preset, by its own name (bank:preset). Click the sides or hold A + Left / Right "
                             "to step, the middle for the whole list.", b.file.c_str()));
        }
        ImGui::NewLine();
    }
    if (s.isSound) {
        const Instrument before = in;
        bool changed = false;
        const lab::Sound* e = sound_entry(lab, s);
        static const char* const kHelp[3] = {
            "Brightness: lower closes a low-pass filter (darker), higher opens a high-pass one (thinner, brighter). 128 = as the bank plays it.",
            "Lower: a sharper start. Higher: a softer, slower one. 128 = the bank's own attack.",
            "Lower: a shorter tail. Higher: a longer one. 128 = the bank's own release."};
        ImGui::SeparatorText("Macros");
        for (int i = 0; i < 3; ++i) {
            ImGui::PushID(3000 + i);
            if (knob(fmt("%c %s", 'A' + i, kSoundMacros[i]).c_str(), &s.macro[i], 0, 255, e ? e->macro[i] : 128, sound_macro_text(i, s.macro[i])))
                changed = true;
            text_tooltip(control_tip(kHelp[i], fmt("Macro %c. Drag up or down, Shift for fine steps, double-click to reset.", 'A' + i)));
            ImGui::PopID();
            knob_next();
        }
        sound_small_pictures(lab);
        knob_next();
        if (xy_pad(lab, s)) changed = true;
        ImGui::NewLine();
        ImGui::SeparatorText("On the INSTRUMENT screen in the app");
        bool insChanged = false;
        auto secs = [](int v) {
            const double t = 0.001 * std::pow(10000.0, v / 255.0);
            return t < 1.0 ? fmt("%.0f ms", t * 1000.0) : fmt("%.1f s", t);
        };
        int dec = in.sfOverrides.ampDecay, sus = in.sfOverrides.ampSustain;
        if (knob("DEC", &dec, -1, 255, -1, dec < 0 ? std::string("bank") : secs(dec))) { in.sfOverrides.ampDecay = dec; insChanged = true; }
        text_tooltip("The decay, after the attack (the SoundFont ADSR override, INSTRUMENT > DEC). -1 = the bank's own.");
        knob_next();
        if (knob("SUS", &sus, -1, 255, -1, sus < 0 ? std::string("bank") : fmt("%d %%", sus * 100 / 255))) { in.sfOverrides.ampSustain = sus; insChanged = true; }
        text_tooltip("The level a held note sustains at (INSTRUMENT > SUS). -1 = the bank's own.");
        knob_next();
        if (knob("RES", &in.filterRes, 0, 255, 0, fmt("%02X", in.filterRes))) insChanged = true;
        text_tooltip("The resonance of the filter Tone moves (INSTRUMENT > RES). Heard only with Tone away from 128.");
        knob_next();
        if (knob("FINE TUNE", &in.detune, 0, 255, 0x80, fmt("%+.1f ct", 1200.0 * std::log2(songcore::detune_multiplier(in.detune))))) insChanged = true;
        text_tooltip("The instrument's fine tune (INSTRUMENT > DETUNE).");
        knob_next();
        if (knob("LEVEL", &in.volume, 0, 255, 0xFF, fmt("%02X", in.volume))) insChanged = true;
        text_tooltip("The instrument's volume (INSTRUMENT > VOL).");
        ImGui::NewLine();
        if (changed) Lab::shape_sound(in, s);
        if (changed || insChanged) {
            // An envelope override back to the bank's own needs the sound loaded again: a loaded sound keeps the last override.
            const songcore::SFOverrides& o = before.sfOverrides;
            const songcore::SFOverrides& n = in.sfOverrides;
            const bool fresh = (o.ampAttack >= 0 && n.ampAttack < 0) || (o.ampDecay >= 0 && n.ampDecay < 0) ||
                               (o.ampSustain >= 0 && n.ampSustain < 0) || (o.ampRelease >= 0 && n.ampRelease < 0);
            if (fresh) lab.apply_sound(lab.active, true);
            else lab.host->push_instrument(lab.active);
        }
    }
    ImGui::EndGroup();
}

// The synths by purpose group (studio/synth_groups.h, the same groups as the app's picker), lightest first in each.
// PLAITS, BRAIDS and the other merged synths show once, in MULTI-ENGINE at the top, their engines picked on the Synth
// tab by type. EXTRA SYNTHS come last: kept in the Lab, not offered in the app (an extra engine is listed there alone).
void synth_list(Lab& lab) {
    gCpu.step();
    const std::vector<int>& models = gCpu.models;
    static constexpr int kMulti = -1;     // the MULTI-ENGINE group: sorts before the purpose groups
    struct Entry { int group, model; };   // a merged entry: its home engine
    std::vector<Entry> entries;
    for (const Merged& g : studio::kMultiEngineSynths) entries.push_back({kMulti, g.home});
    for (int m : models)
        if (!merged_of(m) || studio::synth_is_extra(m)) entries.push_back({studio::synth_is_extra(m) ? studio::kGroupExtra : studio::synth_group(m), m});
    auto range = [&](const Entry& en, float* lo, float* hi) {   // a merged entry's cheapest and dearest engine
        *lo = 1e9f; *hi = -1.f;
        for (int e : en.group == kMulti ? engines_of(en.model) : std::vector<int>{en.model}) {
            const float c = gCpu.of(e);
            if (c < 0.f) { *lo = *hi = -1.f; return; }
            *lo = std::min(*lo, c); *hi = std::max(*hi, c);
        }
    };
    std::vector<size_t> order(entries.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        const Entry& ea = entries[a];
        const Entry& eb = entries[b];
        if (ea.group != eb.group) return ea.group < eb.group;
        if (ea.group == kMulti) return false;   // the shared table's order: PLAITS, BRAIDS, RINGS...
        const float ca = gCpu.of(ea.model) < 0.f ? 1e9f : gCpu.of(ea.model), cb = gCpu.of(eb.model) < 0.f ? 1e9f : gCpu.of(eb.model);
        return ca < cb;
    });

    ImGui::SeparatorText("SYNTHS");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filter", "Search synths", lab.filter, sizeof lab.filter);
    if (gCpu.measured < models.size())
        ImGui::TextDisabled("Measuring CPU %d / %d...", static_cast<int>(gCpu.measured), static_cast<int>(models.size()));
    else
        ImGui::TextDisabled("CPU: one voice, %% of one core");
    text_tooltip("Each synth's first preset, one note, timed on this computer when the Lab starts. Lightest at the top of each group.");
    ImGui::BeginChild("models");
    int lastGroup = -1;
    std::string f = lab.filter;
    std::transform(f.begin(), f.end(), f.begin(), ::toupper);
    auto upper = [](std::string t) { std::transform(t.begin(), t.end(), t.begin(), ::toupper); return t; };
    sound_entries(lab, f);
    for (size_t k : order) {
        const Entry& en = entries[k];
        const int m = en.model;
        const Merged* g = en.group == kMulti ? merged_of(m) : nullptr;
        const char* merged = g ? g->name : nullptr;
        std::string name = merged ? merged : studio::model_name(m);
        const std::vector<int> members = g ? engines_of(m) : std::vector<int>{};
        const int engines = static_cast<int>(members.size());
        if (!f.empty() && upper(name).find(f) == std::string::npos) {
            bool found = false;   // a merged synth is found by any of its engines' names in this group
            for (int e : members) found = found || upper(studio::model_name(e)).find(f) != std::string::npos;
            if (!found) continue;
        }
        if (en.group != lastGroup) {
            ImGui::SeparatorText(en.group == kMulti ? studio::kMultiEngineGroupName : studio::synth_group_name(en.group));
            if (en.group == kMulti) {
                ImGui::PushTextWrapPos(0.f);
                ImGui::TextDisabled("%s", studio::kMultiEngineInfo);
                ImGui::PopTextWrapPos();
            }
            if (en.group == studio::kGroupExtra) {
                ImGui::PushTextWrapPos(0.f);
                ImGui::TextDisabled("%s", studio::kExtraSynthsInfo);
                ImGui::PopTextWrapPos();
            }
            lastGroup = en.group;
        }
        const Slot& s = lab.slot[lab.active];
        ImGui::Indent(10.f);
        const bool selected = s.isSynth && (g ? merged_of(s.model) == g && !studio::synth_is_extra(s.model) : s.model == m);
        const std::string label = g && engines == 1 ? fmt("     %s  %s##m%d", name.c_str(), engine_name(m).c_str(), m)   // its one engine here
                                : g ? fmt("     %s (%d %s)##m%d", name.c_str(), engines, g->unit, m)
                                    : fmt("%3d  %s##m%d", m, name.c_str(), m);
        if (ImGui::Selectable(label.c_str(), selected) && !selected) lab.pick_model(m, 0);
        if (const char* about = g ? nullptr : studio::synth_label(m)) text_tooltip(about);
        float lo = 0.f, hi = 0.f;
        range(en, &lo, &hi);
        const std::string c = lo < 0.f ? std::string("...") : g && engines > 1 ? fmt("%.2f-%.2f", lo, hi) : fmt("%.2f", lo);
        ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(c.c_str()).x);
        ImGui::TextDisabled("%s", c.c_str());
        ImGui::Unindent(10.f);
    }
    if (studio::folder_built_count() == 0) ImGui::TextDisabled("Candidates: none yet");
    ImGui::EndChild();
}

// ── Synth folders: move a folder synth in or out of TrackWerk, export it as a folder to share, import one ──
// A folder synth's folder is in the app's synths (native/studio/synths/) or the Lab's candidates
// (synthlab/candidates/). An exported copy carries its number in synth-number.txt, so an import keeps the
// number songs made with it store, when this checkout has that number free.
namespace fs = std::filesystem;
struct SynthFolder { int number = 0; std::string name; bool inApp = false; };
fs::path app_synths(const fs::path& root) { return root / "native/studio/synths"; }
fs::path lab_synths(const fs::path& root) { return root / "synthlab/candidates"; }
bool synth_folder_name_ok(const std::string& n) {
    return !n.empty() && n.size() < 64 &&
           std::all_of(n.begin(), n.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}
// The registry's number for a folder name (0: none yet, the next build gives it one). `nameOfNumber`: the
// folder that holds `number`, if any.
int registry_number(const fs::path& root, const std::string& folder, std::string* nameOfNumber = nullptr, int number = 0) {
    std::ifstream reg(app_synths(root) / "registry.txt");
    std::string line;
    int found = 0;
    while (std::getline(reg, line)) {
        int n = 0;
        char name[64] = {};
        if (std::sscanf(line.c_str(), "%d %63[a-z0-9_]", &n, name) != 2) continue;
        if (folder == name) found = n;
        if (nameOfNumber && n == number) *nameOfNumber = name;
    }
    return found;
}
std::vector<SynthFolder> synth_folders(const fs::path& root) {
    std::vector<SynthFolder> out;
    for (bool inApp : {true, false}) {
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(inApp ? app_synths(root) : lab_synths(root), ec)) {
            const std::string name = e.path().filename().u8string();
            if (e.is_directory(ec) && synth_folder_name_ok(name) && fs::exists(e.path() / "synth.h", ec))
                out.push_back({registry_number(root, name), name, inApp});
        }
    }
    const auto key = [](const SynthFolder& x) { return x.number ? x.number : 999; };   // new ones last
    std::sort(out.begin(), out.end(), [&](const SynthFolder& a, const SynthFolder& b) {
        return key(a) != key(b) ? key(a) < key(b) : a.name < b.name;
    });
    return out;
}
// Copies the synth's folder to `to`/<name>, with synth-number.txt. Empty when done, else why not.
std::string synth_folder_export(const fs::path& root, const SynthFolder& f, const fs::path& to) {
    const fs::path from = (f.inApp ? app_synths(root) : lab_synths(root)) / f.name, dest = to / f.name;
    std::error_code ec;
    if (fs::exists(dest, ec)) return dest.u8string() + " already exists";
    fs::copy(from, dest, fs::copy_options::recursive, ec);
    if (ec) return ec.message();
    std::ofstream(dest / "synth-number.txt") << f.number << "\n";
    return {};
}
// Copies a shared synth folder into the Lab's candidates. Its number joins the registry when it is free;
// otherwise the next build gives it a new one, and `note` says so. Empty when done, else why not.
std::string synth_folder_import(const fs::path& root, const fs::path& from, std::string& note) {
    const std::string name = from.filename().u8string();
    std::error_code ec;
    note.clear();
    if (!synth_folder_name_ok(name)) return "the folder's name must be lowercase letters, digits and _";
    if (!fs::exists(from / "synth.h", ec)) return "no synth.h in it: not a synth folder";
    if (fs::exists(app_synths(root) / name, ec) || fs::exists(lab_synths(root) / name, ec)) return "a synth named " + name + " is already here";
    const fs::path dest = lab_synths(root) / name;
    fs::create_directories(lab_synths(root), ec);
    fs::copy(from, dest, fs::copy_options::recursive, ec);
    if (ec) return ec.message();
    int number = 0;
    { std::ifstream(dest / "synth-number.txt") >> number; }
    fs::remove(dest / "synth-number.txt", ec);
    if (registry_number(root, name)) return {};   // this checkout knew it already: its number stays
    std::string taken;
    registry_number(root, name, &taken, number);
    if (number >= studio::kFirstFolderModel && number <= 255 && taken.empty())
        std::ofstream(app_synths(root) / "registry.txt", std::ios::app) << number << " " << name << "\n";
    else
        note = number ? fmt("number %d is taken here, so it gets a new one: songs made with it elsewhere won't find it", number)
                      : "it had no number, so the next build gives it one";
    return {};
}
// A Windows folder box; empty when cancelled.
std::string folder_dialog(const char* title) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const std::wstring wtitle = widen(title);
    BROWSEINFOW bi{};
    bi.lpszTitle = wtitle.c_str();
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE id = SHBrowseForFolderW(&bi);
    if (!id) return {};
    wchar_t path[MAX_PATH] = {};
    const bool ok = SHGetPathFromIDListW(id, path);
    CoTaskMemFree(id);
    return ok ? narrow(path) : std::string();
}
// LOAD ROMS...: copies the files the ROM synths recognise (every ROM synth, whichever page it was pressed on) from a
// folder, a .zip or loose files into their ROMS folders, then looks again. The sources are only read.
void load_roms_ui(Lab& lab, const char* id) {
    ImGui::PushID(id);
    if (ImGui::Button("LOAD ROMS...")) ImGui::OpenPopup("pick");
    text_tooltip("Pick where your own ROM dumps are: a folder, a .zip (like one holding M1 and D5 folders) or the files themselves "
                 "(select several at once). Only the files PICO M1 and PICO D5 recognise are copied into their ROMS folders "
                 "(by name and size for the M1, by content for the D5, D-50 card images included); everything else is left alone, and your originals are "
                 "never changed. The synths then look again. TrackWerk never ships, downloads or looks for a ROM.");
    std::vector<std::string> picked;
    if (ImGui::BeginPopup("pick")) {
        if (ImGui::Selectable("A .zip or files...")) {
            wchar_t buf[32768] = {};
            OPENFILENAMEW ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.lpstrFilter = L"All files\0*.*\0";
            ofn.lpstrFile = buf;
            ofn.nMaxFile = 32768;
            ofn.Flags = OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER;
            if (GetOpenFileNameW(&ofn)) {
                const std::wstring first = buf;
                const wchar_t* next = buf + first.size() + 1;
                if (*next == 0) picked.push_back(narrow(first));   // one file: the whole path
                else
                    for (; *next; next += wcslen(next) + 1) picked.push_back(narrow(first + L"\\" + next));
            }
        }
        if (ImGui::Selectable("A folder...")) {
            const std::string dir = folder_dialog("Pick the folder (or a parent of the M1 and D5 folders) holding your ROM files");
            if (!dir.empty()) picked.push_back(dir);
        }
        ImGui::EndPopup();
    }
    if (!picked.empty()) {
        const lab::RomImport r = lab::import_roms(picked, lab.roms.root());
        lab.romNote = !r.error.empty() ? "LOAD ROMS: " + r.error
                                       : fmt("LOAD ROMS: %d copied, %d already there, %d not used", r.copied, r.present, r.ignored);
        for (const std::string& n : r.notes) if (n.find("copied") == std::string::npos) lab.romNote += "; " + n;
        lab.roms.start(lab.roms.root());
    }
    if (!lab.romNote.empty()) { ImGui::SameLine(); ImGui::TextDisabled("%s", lab.romNote.c_str()); }
    ImGui::PopID();
}
// The Synth folders window, from the top row's SYNTH FOLDERS button.
void synth_folders_window(Lab& lab) {
    if (!lab.showFolders) return;
    ImGui::SetNextWindowSize(ImVec2(720, 360), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(.5f, .5f));
    if (!ImGui::Begin("Synth folders", &lab.showFolders)) { ImGui::End(); return; }
    static std::set<std::string> moved;   // moved or imported this run: the running build has the old place
    const fs::path root = fs::u8path(PT_SOURCE_ROOT);
    ImGui::TextWrapped("Each synth here is one folder. IN APP: TrackWerk plays it. LAB ONLY: only this Lab plays it. "
                       "A change takes effect after you rebuild the Lab and the app. Commit it with git.");
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(.1f, .6f, .85f, 1));
    if (ImGui::Button("Import a synth folder...")) {
        const std::string from = folder_dialog("Pick a synth folder to import (one with synth.h in it)");
        if (!from.empty()) {
            std::string note;
            const std::string err = synth_folder_import(root, fs::u8path(from), note);
            const std::string name = fs::u8path(from).filename().u8string();
            if (err.empty()) moved.insert(name);
            lab.status = err.empty() ? name + " imported as LAB ONLY: rebuild the Lab to play it" + (note.empty() ? "" : " (" + note + ")")
                                     : "Not imported: " + err;
        }
    }
    ImGui::PopStyleColor();
    text_tooltip("Copies a shared synth folder into the Lab's candidates (LAB ONLY). Rebuild the Lab to try it.");
    ImGui::Separator();
    if (ImGui::BeginTable("folders", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("Synth");
        ImGui::TableSetupColumn("Number");
        ImGui::TableSetupColumn("Where");
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 230);
        ImGui::TableHeadersRow();
        for (const SynthFolder& f : synth_folders(root)) {
            ImGui::PushID(f.name.c_str());
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(f.name.c_str());
            ImGui::TableNextColumn();
            if (f.number) ImGui::Text("%d", f.number);
            else ImGui::TextDisabled("new");
            ImGui::TableNextColumn();
            if (f.inApp) ImGui::TextColored(ImVec4(.4f, .9f, .5f, 1), "IN APP");
            else ImGui::TextColored(ImVec4(1.f, .75f, .3f, 1), "LAB ONLY");
            ImGui::TableNextColumn();
            if (moved.count(f.name)) ImGui::TextDisabled("rebuild to use");
            else if (studio::synth_is_extra(f.number)) ImGui::TextDisabled("EXTRA: add on its page");
            else {
                ImGui::PushStyleColor(ImGuiCol_Button, f.inApp ? ImVec4(.6f, .38f, .1f, 1) : ImVec4(.1f, .55f, .28f, 1));
                if (ImGui::SmallButton(f.inApp ? "Move out of app" : "Move into app")) {
                    const fs::path from = (f.inApp ? app_synths(root) : lab_synths(root)) / f.name;
                    const fs::path to = (f.inApp ? lab_synths(root) : app_synths(root)) / f.name;
                    std::error_code ec;
                    if (fs::exists(to, ec)) lab.status = "Not moved: " + to.u8string() + " already exists";
                    else {
                        fs::create_directories(to.parent_path(), ec);
                        fs::rename(from, to, ec);
                        if (ec) lab.status = "Not moved: " + ec.message();
                        else {
                            moved.insert(f.name);
                            lab.status = f.name + (f.inApp ? " moved out of TrackWerk" : " moved into TrackWerk") + ": rebuild the Lab and the app.";
                        }
                    }
                }
                ImGui::PopStyleColor();
                text_tooltip(f.inApp ? "Only the Lab builds it then. Songs that use it show MISSING SYNTH in TrackWerk until it moves back."
                                     : "TrackWerk plays it after its next build. It keeps its number, so songs that use it stay the same. "
                                       "Its licence notice must be in docs/licenses/THIRD-PARTY-NOTICES.md.");
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Export...")) {
                const std::string to = folder_dialog("Pick where to save the synth's folder");
                if (!to.empty()) {
                    const std::string err = synth_folder_export(root, f, fs::u8path(to));
                    lab.status = err.empty() ? f.name + " exported to " + (fs::u8path(to) / f.name).u8string() : "Not exported: " + err;
                }
            }
            text_tooltip("Saves a copy of the folder, with its number, to share. Others import it here with Import a synth folder.");
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::End();
}

// DX7: every parameter of the voice, as the DX7's own edit mode has them. It edits the instrument's copy
// of the voice (Instrument::fmVoice, saved with the song and the .pti): the banks and named sounds never
// change. Picking another voice or named sound replaces the copy. The engine reads it at the next note.
void dx7_voice_editor(Lab& lab, const Slot& s) {
    using studio::fm_sysex::PackedVoice;
    const int m = s.model;
    PackedVoice packed{};
    if (lab.ins().fmVoice) packed = *lab.ins().fmVoice;
    else {
        const int code = s.custom ? studio::custom_code(m, s.macro[0], s.macro[1], s.macro[2]) : studio::preset_code(m, s.variation);
        int bank = studio::fm_bank_index(s.params[static_cast<size_t>(studio::fm_bank_param(m))]);
        int voice = studio::fm_voice_index(s.params[static_cast<size_t>(studio::fm_voice_param(m))]);
        if (s.params[static_cast<size_t>(studio::fm_bank_param(m))] < 0 && s.params[static_cast<size_t>(studio::fm_voice_param(m))] < 0 && !s.custom) {
            const auto named = studio::fm_preset_voice(m, studio::preset_variation(code));
            bank = named[0];
            voice = named[1];
        }
        studio::fm_factory_voice(m, std::min(bank, studio::fm_factory_banks(m) - 1), voice, packed.data());
    }
    uint8_t v[155];
    studio::fm_sysex::unpack_voice(packed.data(), v);
    bool edited = false;
    // One parameter: a knob over lo..hi, or a list when it has names; `text` writes the value.
    const auto param = [&](const char* label, int at, int lo, int hi, const char* const* names = nullptr,
                           const std::function<std::string(int)>& text = {}) {
        int value = std::clamp(static_cast<int>(v[at]), lo, hi);
        ImGui::PushID(at);
        bool moved;
        if (names) {
            std::vector<std::string> list;
            for (int k = lo; k <= hi; ++k) list.push_back(names[k - lo]);
            int index = value - lo;
            moved = chooser(label, &index, list, index, 120.f);
            value = index + lo;
        } else {
            moved = knob(label, &value, lo, hi, value, text ? text(value) : std::to_string(value));
        }
        ImGui::PopID();
        if (moved) { v[at] = static_cast<uint8_t>(value); edited = true; }
        knob_next();
    };
    static const char* const kOffOn[] = {"Off", "On"};
    static const char* const kWaves[] = {"Triangle", "Saw down", "Saw up", "Square", "Sine", "Sample & hold"};
    static const char* const kCurves[] = {"-LIN", "-EXP", "+EXP", "+LIN"};
    static const char* const kModes[] = {"Ratio", "Fixed"};
    static const char* const kNotes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const auto note = [](int n) { return fmt("%s%d", kNotes[n % 12], n / 12 - 2); };   // Yamaha's names: middle C is C3
    char name[11] = {};
    for (int i = 0; i < 10; ++i) name[i] = static_cast<char>(v[145 + i] >= 32 && v[145 + i] < 127 ? v[145 + i] : ' ');

    ImGui::SeparatorText("DX7 voice: every parameter");
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", fmt("\"%s\"%s. Edits the instrument's copy of the voice (saved with the song and the .pti); "
                                  "the banks and named sounds never change. Picking another voice starts from it again. "
                                  "Heard from the next note.", name, lab.ins().fmVoice ? "" : " (built-in)").c_str());
    ImGui::PopStyleColor();
    ImGui::SetNextItemWidth(160.f);
    if (ImGui::InputText("Name", name, sizeof(name))) {
        for (int i = 0; i < 10; ++i) v[145 + i] = static_cast<uint8_t>(name[i] >= 32 && name[i] < 127 ? name[i] : ' ');
        edited = true;
    }
    namespace vis = pt::ui::visuals;
    const pt::ui::Theme& theme = lab.pics.theme;
    picture(lab, 330, 150, 1.f, "The algorithm: which operators modulate which, and which ones you hear (the bottom row).",
            [&](pt::ui::Canvas& cv, int x, int y) { vis::draw_fm_algorithm(cv, x, y, 330, 150, packed.data(), "Algorithm", theme); });
    knob_next();
    param("Algorithm", 134, 0, 31, nullptr, [](int a) { return std::to_string(a + 1); });
    param("Feedback", 135, 0, 7);
    ImGui::BeginDisabled();   // stored and kept, but this engine does not play it yet
    param("Key sync (not yet)", 136, 0, 1, kOffOn);
    ImGui::EndDisabled();
    param("Transpose", 144, 0, 48, nullptr, [&](int t) { return note(t + 36); });   // C1..C5, 24 = C3 (none)
    ImGui::NewLine();
    ImGui::TextDisabled("Pitch envelope (level 50 = the note)");
    picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, "The pitch envelope: up is higher, the middle line the note itself.",
            [&](pt::ui::Canvas& cv, int x, int y) { vis::draw_dx7_envelope(cv, x, y, vis::kSmallW, vis::kSmallH, v + 126, v + 130, true, "Pitch env", theme); });
    knob_next();
    for (int i = 0; i < 4; ++i) param(fmt("Pitch rate %d", i + 1).c_str(), 126 + i, 0, 99);
    for (int i = 0; i < 4; ++i) param(fmt("Pitch level %d", i + 1).c_str(), 130 + i, 0, 99);
    ImGui::NewLine();
    ImGui::TextDisabled("LFO");
    static const int kLfoShape[6] = {0, 3, 2, 6, 1, 8};   // the DX7's waves as draw_lfo's shapes
    picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, "The LFO's wave.",
            [&](pt::ui::Canvas& cv, int x, int y) { vis::draw_lfo(cv, x, y, vis::kSmallW, vis::kSmallH, kLfoShape[std::min<int>(v[142], 5)], -1.f, "LFO", theme); });
    knob_next();
    param("LFO wave", 142, 0, 5, kWaves);
    param("LFO speed", 137, 0, 99);
    param("LFO delay", 138, 0, 99);
    param("Pitch mod depth", 139, 0, 99);
    param("Amp mod depth", 140, 0, 99);
    param("LFO key sync", 141, 0, 1, kOffOn);
    param("Pitch mod sens", 143, 0, 7);
    ImGui::NewLine();
    for (int op = 1; op <= 6; ++op) {
        const int b = (6 - op) * 21;   // the voice keeps OP6 first
        const std::string mode = v[b + 17] ? "fixed" : "ratio";
        if (!ImGui::CollapsingHeader(fmt("Operator %d  (level %d, %s)###dx7op%d", op, v[b + 16], mode.c_str(), op).c_str())) continue;
        ImGui::PushID(op);
        param("Output level", b + 16, 0, 99);
        param("Osc mode", b + 17, 0, 1, kModes);
        param("Freq coarse", b + 18, 0, 31, nullptr, [&](int c) {
            if (v[b + 17]) return fmt("%d Hz", c % 4 == 0 ? 1 : c % 4 == 1 ? 10 : c % 4 == 2 ? 100 : 1000);
            return c == 0 ? std::string("0.50") : fmt("%d.00", c);
        });
        param("Freq fine", b + 19, 0, 99);
        param("Detune", b + 20, 0, 14, nullptr, [](int d) { return fmt("%+d", d - 7); });
        ImGui::NewLine();
        picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, "This operator's envelope: rate 1 to level 1, 2 to 2, 3 to 3 (held), 4 back to level 4.",
                [&](pt::ui::Canvas& cv, int x, int y) { vis::draw_dx7_envelope(cv, x, y, vis::kSmallW, vis::kSmallH, v + b, v + b + 4, false, fmt("OP%d env", op), theme); });
        knob_next();
        for (int i = 0; i < 4; ++i) param(fmt("EG rate %d", i + 1).c_str(), b + i, 0, 99);
        for (int i = 0; i < 4; ++i) param(fmt("EG level %d", i + 1).c_str(), b + 4 + i, 0, 99);
        ImGui::NewLine();
        picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, "Keyboard level scaling: across the keys, how much louder (up) or softer (down) this operator plays either side of the break point.",
                [&](pt::ui::Canvas& cv, int x, int y) { vis::draw_dx7_scaling(cv, x, y, vis::kSmallW, vis::kSmallH, v[b + 8], v[b + 9], v[b + 10], v[b + 11], v[b + 12], "Key scaling", theme); });
        knob_next();
        param("Break point", b + 8, 0, 99, nullptr, [&](int p) { return note(p + 21); });   // A-1 .. C8, 39 = C3
        param("Left depth", b + 9, 0, 99);
        param("Right depth", b + 10, 0, 99);
        param("Left curve", b + 11, 0, 3, kCurves);
        param("Right curve", b + 12, 0, 3, kCurves);
        ImGui::NewLine();
        param("Rate scaling", b + 13, 0, 7);
        param("Amp mod sens", b + 14, 0, 3);
        param("Velocity sens", b + 15, 0, 7);
        ImGui::NewLine();
        ImGui::PopID();
    }
    if (edited) {
        const PackedVoice changed = studio::fm_sysex::pack_voice(v);
        lab.set_fm_voice(&changed);
    }
}

// An extra synth's page: put it in TrackWerk's lists or take it out (the app's settings.json, "extraSynths").
void extra_synth_button(Lab& lab, int model) {
    static int shown = -1;
    static bool added = false;
    pt::ui::StdFileSystem files(pt::ui::default_app_root());
    if (shown != model) {
        shown = model;
        const std::vector<int> list = pt::ui::read_extra_synths(files);
        added = std::find(list.begin(), list.end(), model) != list.end();
    }
    if (ImGui::Button(added ? "REMOVE FROM APP" : "ADD TO APP")) {
        if (pt::ui::write_extra_synth(files, model, !added)) {
            added = !added;
            lab.status = std::string(studio::model_name(model)) + (added ? " added to TrackWerk" : " removed from TrackWerk");
        } else
            lab.status = "Not saved: TrackWerk's settings.json could not be read or written";
    }
    text_tooltip("Whether TrackWerk's model picker lists this extra synth; songs that use it play either way. "
                 "Close TrackWerk first: a running app writes its own list over this.");
}

void synth_page(Lab& lab) {
    Slot& s = lab.slot[lab.active];
    if (!s.isSynth) {
        ImGui::TextWrapped("This instrument is not a synth. Pick one in the list on the left, or load a .pti.");
        return;
    }
    const int model = s.model;
    if (const char* merged = merged_name(model)) ImGui::Text("%s  -  %s", merged, engine_name(model).c_str());
    else ImGui::Text("%s", studio::model_name(model));
    ImGui::SameLine();
    ImGui::TextDisabled("(model %d, %s, %s)", model, studio::synth_group_name(studio::synth_group(model)), family_of(model));
    if (const char* about = studio::synth_label(model)) ImGui::TextDisabled("%s", about);
    if (studio::synth_is_extra(model)) extra_synth_button(lab, model);
    if (const std::string romMsg = lab.roms.message(model); !romMsg.empty()) {   // silent until its ROM set loads
        ImGui::TextColored(ImVec4(1.f, .45f, .35f, 1.f), "%s", romMsg.c_str());
        text_tooltip("This synth plays only from your own ROM files. Settings > ROMs shows its folder and each file found or missing.");
    }
    if (studio::folder_synth(model) && studio::folder_synth(model)->rom) load_roms_ui(lab, "synthpage");
    const float pickerTop = ImGui::GetCursorPosY();
    if (const Merged* g = studio::synth_is_extra(model) ? nullptr : merged_of(model)) {   // ENGINE / SHAPE / RESONATOR / MODEL: its first preset loads
        const std::vector<int> engines = engines_of(model);
        std::vector<std::string> names, types, cpu;
        int at = 0, reset = 0;
        for (size_t k = 0; k < engines.size(); ++k) {
            names.push_back(engine_name(engines[k]));
            types.push_back(studio::synth_group_name(studio::synth_group(engines[k])));
            const float c = gCpu.of(engines[k]);
            cpu.push_back(c < 0.f ? std::string("...") : fmt("%.2f", c));
            if (engines[k] == model) at = static_cast<int>(k);
            if (engines[k] == g->home) reset = static_cast<int>(k);
        }
        if (chooser(g->picker, &at, names, reset, 300.f, &types, &cpu)) lab.pick_model(engines[static_cast<size_t>(at)], 0);
        text_tooltip(fmt("%s: which of its %d %s plays. Each sounds different; the macros, the controls and the presets follow it, "
                         "and its first preset loads. The list is grouped by type, lightest first, with each one's CPU (one voice, %% of one core).\n\n"
                         "Click the sides or hold A + Left / Right to step, the middle for the whole list.",
                         g->name, static_cast<int>(engines.size()), g->unit));
        // The Preset menu beside it: its label on the picker's label line, the menu centred on the picker's box.
        ImGui::SameLine(0.f, 16.f);
        ImGui::BeginGroup();
        ImGui::SetCursorPosY(pickerTop);
        ImGui::TextUnformatted("PRESET");
        ImGui::SetCursorPosY(pickerTop + 24.f + (30.f - ImGui::GetFrameHeight()) * .5f);
    }

    ImGui::SetNextItemWidth(320);
    const std::string current = s.custom ? std::string("CUSTOM (macros moved)")
                                         : studio::preset_name(studio::preset_code(model, s.variation));
    if (ImGui::BeginCombo(merged_of(model) && !studio::synth_is_extra(model) ? "##preset" : "Preset", current.c_str())) {
        for (int v = 0; v < studio::variation_count(model); ++v) {
            const int code = studio::preset_code(model, v);
            if (code < 0) continue;
            if (ImGui::Selectable(fmt("%2d  %s", v, studio::preset_name(code).c_str()).c_str(), !s.custom && v == s.variation))
                lab.pick_model(model, v);
        }
        ImGui::EndCombo();
    }
    text_tooltip("The synth's named sounds. Moving a macro makes the sound CUSTOM.");
    if (merged_of(model) && !studio::synth_is_extra(model)) {
        ImGui::EndGroup();
        ImGui::SetCursorPosY(pickerTop + 88.f + ImGui::GetStyle().ItemSpacing.y);
    }

    namespace vis = pt::ui::visuals;
    {   // The big animation: the synth's own picture of its sound.
        const float avail = ImGui::GetContentRegionAvail().x;
        const float scale = std::clamp(avail / vis::kSceneW, .8f, 1.6f);
        int controls[studio::kSynthParams] = {};
        const int cc = std::min(studio::synth_control_count(model), studio::kSynthParams);
        for (int i = 0; i < cc; ++i) {
            const studio::SynthControl c = studio::synth_control(model, i);
            if (c.slot >= 0 && c.slot < studio::kSynthParams) controls[c.slot] = control_value(s, c);
        }
        Pictures& p = lab.pics;
        if (p.app && p.draw) {
            p.app->waveform = p.wave.data();
            p.app->studioHarmonics = s.macro[0];
            p.app->studioTimbre = s.macro[1];
            p.app->studioMorph = s.macro[2];
            p.app->animationMs = p.now;
            p.app->settings.motion = pt::ui::MOTION_SHOW;
            p.app->studioDraft = lab.ins();
        }
        vis::SceneInput in;
        in.model = model;
        in.name = studio::model_name(model);
        in.wave = p.wave.data();
        in.waveCount = static_cast<int>(p.wave.size());
        for (int i = 0; i < 3; ++i) in.macro[i] = s.macro[i] / 255.f;
        in.controls = controls;
        in.controlCount = cc;
        in.ms = p.now;
        in.app = p.app.get();
        // The voices sounding this synth now: published within the last 100 ms (a stopped voice stops publishing).
        studio::SynthVisual live[8];
        const int64_t frameNow = lab.engine->getCurrentFrame();
        for (int v = 0; v < MAX_VOICES; ++v) {
            lab.engine->readStudioVisual(v, p.voices[static_cast<size_t>(v)], p.voicesSeen[static_cast<size_t>(v)]);
            const studio::SynthVisual& sv = p.voices[static_cast<size_t>(v)];
            if (sv.voice >= 0 && sv.model == model && frameNow - sv.frame < 4800 && in.voiceCount < 8) live[in.voiceCount++] = sv;
        }
        in.voices = live;
        uint8_t fmPlaying[128];   // FM SYSEX: the voice as it plays, for the algorithm it draws
        if (model == studio::kFmSysexModel) {
            const int code = s.custom ? studio::custom_code(model, s.macro[0], s.macro[1], s.macro[2]) : studio::preset_code(model, s.variation);
            studio::fm_playing_voice(code, s.params, lab.ins().fmVoice ? lab.ins().fmVoice->data() : nullptr, fmPlaying);
            in.fmVoice = fmPlaying;
        }
        picture(lab, vis::kSceneW, vis::kSceneH, scale, "The synth's sound, live: its own picture, or the wave with macros A, B, C.",
                [&](pt::ui::Canvas& c, int x, int y) { vis::draw_scene(c, x, y, vis::kSceneW, vis::kSceneH, in, p.scene, p.theme); });
    }

    bool changed = false;                  // the synth's own controls (apply_slot)
    Instrument& in = lab.ins();
    const Instrument before = in;
    bool insChanged = false;               // the instrument's, as Studio's cards reach them (push_edit)
    bool fmPicked = false;                 // FM SYSEX or DX7: Bank or Voice changed (load_fm_voice)
    const Pictures& pics = lab.pics;

    // One synth control, drawn by its kind: a knob, a list, a switch, or FROGGY's words.
    auto control = [&](int i) {
        const studio::SynthControl c = studio::synth_control(model, i);
        if (c.slot < 0 || c.slot >= studio::kSynthParams) return;
        int& stored = s.params[static_cast<size_t>(c.slot)];
        const int def = control_default(s, c);
        int v = stored < 0 ? def : stored;
        if (c.role == studio::ControlRole::WAVE_SHAPE) {   // the wave this control picks, right before it
            const vis::Wave wave = vis::wave_from_name(studio::synth_control_value(model, i, v));
            const std::string title = c.name;
            picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, title + ": the wave it picks.",
                    [&](pt::ui::Canvas& cv, int x, int y) { vis::draw_wave(cv, x, y, vis::kSmallW, vis::kSmallH, wave, title, pics.theme); });
            knob_next();
        }
        const std::string place = app_place(model, c.shown);
        const bool active = studio::synth_control_active(model, c.slot, s.params);
        const std::string what = studio::synth_control_help(model, c.slot) +
                                 (active ? std::string() : std::string("\n\nNow: ") + studio::synth_control_inactive_reason(model, c.slot));
        ImGui::PushID(i);
        ImGui::BeginDisabled(!active);
        switch (studio::synth_control_kind(model, i)) {
            case studio::ControlKind::TEXT: {
                char buf[121] = {};
                std::snprintf(buf, sizeof(buf), "%s", in.lyric.c_str());
                ImGui::BeginGroup();
                ImGui::TextUnformatted(c.name);
                ImGui::SetNextItemWidth(280);
                if (ImGui::InputTextWithHint("##text", "ribbit ribbit quack...", buf, sizeof(buf))) { in.lyric = buf; insChanged = true; }
                ImGui::EndGroup();
                text_tooltip(control_tip(what, fmt("%s: type the words, up to 120 characters.", c.name) + place));
                break;
            }
            case studio::ControlKind::LIST:
            case studio::ControlKind::SWITCH: {
                int values[studio::kMaxChoices];
                int n = studio::synth_control_choices(model, i, values);
                // FM SYSEX and DX7: only the banks there are (the built-in ones, then the SysEx folder's files, by
                // name), and the voices each holds, by name, as Studio steps through them.
                const bool fmBank = studio::is_fm_bank_model(model) && c.slot == studio::fm_bank_param(model);
                const bool fmVoice = studio::is_fm_bank_model(model) && c.slot == studio::fm_voice_param(model);
                const int fmBankNow = studio::fm_bank_index(s.params[static_cast<size_t>(studio::fm_bank_param(model))]);
                if (fmBank || fmVoice) {
                    if (!lab.fmLib.scanned) pt::ui::fm_library_scan(lab.fmLib, *lab.fs);
                    n = std::min(n, fmBank ? pt::ui::fm_library_bank_count(lab.fmLib, model)
                                           : std::max(1, pt::ui::fm_library_voice_count(lab.fmLib, fmBankNow, model)));
                }
                std::vector<std::string> names;
                int at = 0, reset = 0, best = 1 << 30, bestReset = 1 << 30;
                for (int k = 0; k < n; ++k) {
                    studio::fm_sysex::PackedVoice fv{};
                    if (fmBank) names.push_back(pt::ui::fm_library_bank_label(lab.fmLib, k, model));
                    else if (fmVoice && pt::ui::fm_library_voice(lab.fmLib, fmBankNow, k, fv, model))
                        names.push_back(std::to_string(k + 1) + " " + studio::fm_sysex::voice_name(fv));
                    else names.push_back(studio::synth_control_value(model, i, values[k], s.params.data()));
                    if (std::abs(values[k] - v) < best) { best = std::abs(values[k] - v); at = k; }
                    if (std::abs(values[k] - def) < bestReset) { bestReset = std::abs(values[k] - def); reset = k; }
                }
                if (chooser(c.name, &at, names, reset, n == 2 ? 120.f : 146.f)) { stored = values[at]; changed = true; }
                text_tooltip(control_tip(what, fmt("%s: %s. Click the sides or hold A + Left / Right to step%s.", c.name,
                                                   n == 2 ? "a switch" : "a list", n == 2 ? "" : ", the middle for the whole list") + place));
                break;
            }
            case studio::ControlKind::NOTCHED: {   // the hardware's clicks: a knob over the choices, one click each
                int values[studio::kMaxChoices];
                const int n = studio::synth_control_choices(model, i, values);
                int at = 0, reset = 0;
                for (int k = 0; k < n; ++k) {
                    if (std::abs(values[k] - v) < std::abs(values[at] - v)) at = k;
                    if (std::abs(values[k] - def) < std::abs(values[reset] - def)) reset = k;
                }
                const std::string shown = studio::synth_control_value(model, i, values[at], s.params.data()) + (stored < 0 ? " *" : "");
                if (knob(c.name, &at, 0, n - 1, reset, shown, true)) { stored = values[at]; changed = true; }
                text_tooltip(control_tip(what, fmt("%s: %d clicks, as on the hardware. * = the preset's own value. Right-click returns to it.",
                                                   c.name, n) + place));
                break;
            }
            case studio::ControlKind::CONTINUOUS: {
                const std::string shown = studio::synth_control_value(model, i, v) + (stored < 0 ? " *" : "");
                if (knob(c.name, &v, 0, 255, def, shown)) { stored = v; changed = true; }
                text_tooltip(control_tip(what, fmt("%s. * = the preset's own value. Right-click returns to it.", c.name) + place));
                break;
            }
        }
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) { stored = -1; changed = true; }
        // Another FM voice plays as stored: its own algorithm, feedback and levels (the knobs back to Patch).
        if (studio::is_fm_bank_model(model) && (c.slot == studio::fm_bank_param(model) || c.slot == studio::fm_voice_param(model)) &&
            stored != v && !(stored < 0 && v == def)) {
            if (model == studio::kFmSysexModel) studio::fm_reset_operator_knobs(s.params);
            fmPicked = true;
        }
        ImGui::EndDisabled();
        ImGui::PopID();
        knob_next();
    };

    // The synth's groups, ranked in the order a sound is built: source, filter, envelope, movement, output, space.
    auto rank = [](std::string g) {
        std::transform(g.begin(), g.end(), g.begin(), ::tolower);
        auto has = [&](const char* w) { return g.find(w) != std::string::npos; };
        if (has("contour") || has("envelope") || has("env")) return 3;
        if (has("filter")) return 2;
        if (has("lfo") || has("modulation") || has("motion")) return 4;
        if (has("output") || has("amp") || has("level")) return 5;
        if (has("space") || has("reverb") || has("delay") || has("effect") || has("chorus")) return 6;
        return 1;
    };
    const int cc = studio::synth_control_count(model);
    std::vector<std::string> groups;
    for (int i = 0; i < cc; ++i) {
        const std::string g = studio::synth_control(model, i).group;
        if (std::find(groups.begin(), groups.end(), g) == groups.end()) groups.push_back(g);
    }
    std::stable_sort(groups.begin(), groups.end(), [&](const std::string& a, const std::string& b) { return rank(a) < rank(b); });
    auto synth_groups = [&](int r) {
        for (const std::string& g : groups) {
            if (rank(g) != r) continue;
            ImGui::SeparatorText(g.c_str());
            group_pictures(lab, s, g);
            for (int i = 0; i < cc; ++i)
                if (g == studio::synth_control(model, i).group) control(i);
            ImGui::NewLine();
        }
    };
    auto ins_knob = [&](const char* label, int* v, int lo, int hi, int reset, const std::string& shown, const char* tip) {
        if (knob(label, v, lo, hi, reset, shown)) insChanged = true;
        text_tooltip(tip);
        knob_next();
    };

    // 1. Source: the macros, the XY pad, then the engine's own controls.
    if (studio::macro_count(model) > 0) {
        ImGui::SeparatorText("Source: macros");
        for (int i = 0; i < studio::macro_count(model); ++i) {
            const std::string name = studio::macro_name(model, i);
            const auto def = studio::preset_macros(studio::preset_code(model, s.variation));
            int values[studio::kMaxChoices];
            const int n = studio::synth_macro_choices(model, i, values);
            ImGui::PushID(1000 + i);
            if (n > 0) {   // the engine steps this macro itself (DX patch, chord): pick by name
                std::vector<std::string> names;
                int at = 0, reset = 0, best = 1 << 30, bestReset = 1 << 30;
                for (int k = 0; k < n; ++k) {
                    names.push_back(studio::synth_macro_choice_name(model, i, k));
                    if (std::abs(values[k] - s.macro[i]) < best) { best = std::abs(values[k] - s.macro[i]); at = k; }
                    if (std::abs(values[k] - def[static_cast<size_t>(i)]) < bestReset) { bestReset = std::abs(values[k] - def[static_cast<size_t>(i)]); reset = k; }
                }
                if (chooser(name.c_str(), &at, names, reset, 146.f)) { s.macro[i] = values[at]; s.custom = true; changed = true; }
                text_tooltip(control_tip(studio::synth_macro_help(model, i),
                                         fmt("Macro %c: %s, a list of %d. Click the sides or hold A + Left / Right to step, the middle for the whole list.",
                                             'A' + i, name.c_str(), n) + app_place(model, true)));
            } else {
                if (knob(name.c_str(), &s.macro[i], 0, 255, def[static_cast<size_t>(i)], fmt("%d", s.macro[i]))) {
                    s.custom = true;
                    changed = true;
                }
                text_tooltip(control_tip(studio::synth_macro_help(model, i),
                                         fmt("Macro %c: %s. Drag up or down, Shift for fine steps, double-click to reset.", 'A' + i, name.c_str()) + app_place(model, true)));
            }
            ImGui::PopID();
            knob_next();
        }
        if (xy_axis(s, 0) >= 0 && xy_axis(s, 1) >= 0) {
            if (xy_pad(lab, s)) changed = true;
            knob_next();
        }
        {   // A filter the macros play (MD's Cutoff and Emphasis).
            int cut = -1, res = -1;
            for (int i = 0; i < studio::macro_count(model); ++i) {
                const studio::ControlRole r = studio::synth_macro_role(model, i);
                if (r == studio::ControlRole::FILTER_CUTOFF) cut = i;
                if (r == studio::ControlRole::FILTER_RES) res = i;
            }
            if (cut >= 0) {
                const float fc = s.macro[cut] / 255.f, fr = res >= 0 ? s.macro[res] / 255.f : 0.f;
                picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, "The filter the macros play: the line is the cutoff.",
                        [&](pt::ui::Canvas& c, int x, int y) { vis::draw_filter(c, x, y, vis::kSmallW, vis::kSmallH, 1, fc, fr, "Filter", pics.theme); });
                knob_next();
            }
        }
        ImGui::NewLine();
    }
    synth_groups(1);

    // 2-6. The synth's own groups: filter, envelope, movement, output, space.
    for (int r = 2; r <= 6; ++r) synth_groups(r);
    if (model == studio::kDx7Model) dx7_voice_editor(lab, s);

    // Then the instrument's, below everything the synth has (owner's rule): filter and drive (Studio's Filter / Drive
    // card), the volume envelope (Studio's ADSR card: the instrument MOD sent to VOL), level, pan and tune.
    {
        ImGui::SeparatorText("Filter and drive (instrument)");
        static const char* kTypes[] = {"off", "lp", "hp", "bp"};
        int ft = 0;
        for (int i = 0; i < 4; ++i) if (in.filterType == kTypes[i]) ft = i;
        const int type = ft, cut = in.filterCut, res = in.filterRes;
        picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, "The instrument filter's response; the line is FREQ.",
                [&](pt::ui::Canvas& c, int x, int y) { vis::draw_filter(c, x, y, vis::kSmallW, vis::kSmallH, type, cut / 255.f, res / 255.f, "FILTER", pics.theme); });
        knob_next();
        if (chooser("FILTER", &ft, {"OFF", "LP", "HP", "BP"}, 0)) { in.filterType = kTypes[ft]; insChanged = true; }
        text_tooltip("The instrument's filter, after the synth: off, low pass, high pass or band pass. As on INSTRUMENT.");
        knob_next();
        ins_knob("FREQ", &in.filterCut, 0, 255, 0, fmt("%02X", in.filterCut), "The instrument filter's cutoff (INSTRUMENT > FREQ).");
        ins_knob("RES", &in.filterRes, 0, 255, 0, fmt("%02X", in.filterRes), "The instrument filter's resonance (INSTRUMENT > RES).");
        ins_knob("DRIVE", &in.drive, 0, 255, 0, fmt("%02X", in.drive), "The instrument's drive (INSTRUMENT > DRIVE).");
        const int drive = in.drive;
        picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, "What the instrument's drive does to the wave (in across, out up).",
                [&](pt::ui::Canvas& c, int x, int y) { vis::draw_shaper(c, x, y, vis::kSmallW, vis::kSmallH, drive / 255.f, false, "DRIVE", pics.theme); });
        ImGui::NewLine();
    }

    {
        ImGui::SeparatorText("Volume envelope (instrument MOD)");
        amp_picture(lab, s);
        knob_next();
        songcore::ModSlot* env = nullptr;
        int slotNo = -1;
        for (size_t i = 0; i < in.modSlots.size() && !env; ++i) {
            songcore::ModSlot& m = in.modSlots[i];
            if (m.dest == songcore::ModDest::VOLUME && (m.type == songcore::ModType::ADSR || m.type == songcore::ModType::TRIG ||
                                                        m.type == songcore::ModType::AHD || m.type == songcore::ModType::DRUM)) {
                env = &m;
                slotNo = static_cast<int>(i);
            }
        }
        // As Studio's ADSR page: the knobs are always there; the first one moved makes the first free MOD an ADSR
        // sent to VOL. No free MOD: the knobs wait. A+B on the MOD's TYPE (or ---) frees the slot again.
        const bool ahd = env && (env->type == songcore::ModType::AHD || env->type == songcore::ModType::DRUM);
        songcore::ModSlot draft;
        draft.type = songcore::ModType::ADSR;
        draft.dest = songcore::ModDest::VOLUME;
        songcore::ModSlot& e = env ? *env : draft;
        const bool free = env || std::any_of(in.modSlots.begin(), in.modSlots.end(),
                                             [](const songcore::ModSlot& m) { return m.type == songcore::ModType::NONE; });
        const char* tip = "The volume envelope: the instrument's MOD sent to VOL, in ticks. Moving one makes the MOD, as in Studio; "
                          "the Instrument tab's MODS edit the same values.";
        bool moved = false;
        ImGui::BeginDisabled(!free);
        auto env_knob = [&](const char* label, int* v, int reset, const std::string& shown) {
            if (knob(label, v, 0, 255, reset, env ? shown : "Off")) moved = true;
            text_tooltip(tip);
            knob_next();
        };
        env_knob("ATK", &e.attack, 0, fmt("%d ticks", e.attack));
        if (ahd) env_knob("HOLD", &e.hold, 0, fmt("%d ticks", e.hold));
        env_knob("DEC", &e.decay, 0, fmt("%d ticks", e.decay));
        if (!ahd) {
            env_knob("SUS", &e.sustain, 0x80, fmt("%d %%", e.sustain * 100 / 255));
            env_knob("REL", &e.release, 0, fmt("%d ticks", e.release));
        }
        ImGui::EndDisabled();
        if (moved) {
            insChanged = true;
            if (!env)
                for (songcore::ModSlot& m : in.modSlots)
                    if (m.type == songcore::ModType::NONE) { m = draft; break; }
        }
        if (env) ImGui::TextDisabled("MOD %d, %s", slotNo + 1, songcore::mod_type_display_name(env->type));
        else ImGui::TextDisabled(free ? "Off: moving a knob makes it (the first free MOD)." : "No free MOD slot.");
        ImGui::NewLine();
    }

    {
        ImGui::SeparatorText("Level, pan and tune (instrument)");
        ins_knob("LEVEL", &in.volume, 0, 255, 0xFF, fmt("%02X", in.volume), "The instrument's volume (INSTRUMENT > VOL).");
        const std::string pan = std::abs(in.pan - 128) <= 1 ? "Center" : fmt("%d %% %s", std::abs(in.pan - 128) * 100 / 128, in.pan < 128 ? "L" : "R");
        ins_knob("PAN", &in.pan, 0, 255, 0x80, pan, "The instrument's pan (INSTRUMENT > PAN).");
        ins_knob("FINE TUNE", &in.detune, 0, 255, 0x80, fmt("%+.1f ct", 1200.0 * std::log2(songcore::detune_multiplier(in.detune))),
                 "The instrument's fine tune (INSTRUMENT > DETUNE).");
        ImGui::NewLine();
    }

    if (changed) lab.apply_slot(lab.active);
    if (fmPicked) lab.load_fm_voice();
    if (insChanged) lab.push_edit(before);
}

bool hex_slider(const char* label, int* v, pt::ui::HelpTopic topic, int lo = 0, int hi = 255) {
    ImGui::SetNextItemWidth(260);
    bool c = ImGui::SliderInt(label, v, lo, hi, "%02X");
    c |= slider_wheel(v, lo, hi);
    help_tooltip(topic);
    return c;
}

void instrument_page(Lab& lab) {
    using pt::ui::HelpTopic;
    Instrument& in = lab.ins();
    const Instrument before = in;
    bool changed = false;
    ImGui::Text("%s", in.name.c_str());
    ImGui::SeparatorText("Level and tune");
    changed |= hex_slider("VOLUME", &in.volume, HelpTopic::INST_VOLUME);
    changed |= hex_slider("PAN", &in.pan, HelpTopic::INST_PAN);
    {   // ROOT: C-0..B-9, as the INSTRUMENT screen steps it
        int r = std::clamp(in.root.octave * 12 + std::max(in.root.pitch, 0), 0, 119);
        ImGui::SetNextItemWidth(260);
        if (ImGui::SliderInt("ROOT", &r, 0, 119, songcore::note_name(songcore::Note{r % 12, r / 12}).c_str()) | slider_wheel(&r, 0, 119)) {
            in.root = songcore::Note{r % 12, r / 12};
            changed = true;
        }
        help_tooltip(HelpTopic::INST_ROOT);
    }
    changed |= hex_slider("DETUNE", &in.detune, HelpTopic::INST_DETUNE);
    changed |= ImGui::Checkbox("TSP", &in.transposeEnabled);
    help_tooltip(HelpTopic::INST_TRANSPOSE);
    ImGui::SeparatorText("Colour");
    changed |= hex_slider("DRIVE", &in.drive, HelpTopic::INST_DRIVE);
    changed |= hex_slider("CRUSH", &in.crush, HelpTopic::INST_CRUSH, 0, 15);
    changed |= hex_slider("DOWNSAMPLE", &in.downsample, HelpTopic::INST_DOWNSAMPLE, 0, 15);
    ImGui::SeparatorText("Filter");
    static const char* kFilters[] = {"off", "lp", "hp", "bp"};
    int ft = 0;
    for (int i = 0; i < 4; ++i) if (in.filterType == kFilters[i]) ft = i;
    ImGui::SetNextItemWidth(260);
    if (ImGui::Combo("FILTER", &ft, "OFF\0LP\0HP\0BP\0")) { in.filterType = kFilters[ft]; changed = true; }
    help_tooltip(HelpTopic::INST_FILTER);
    changed |= hex_slider("FREQ", &in.filterCut, HelpTopic::INST_FILTER_FREQ);
    changed |= hex_slider("RES", &in.filterRes, HelpTopic::INST_FILTER_RES);
    {
        namespace vis = pt::ui::visuals;
        const Pictures& p = lab.pics;
        const int type = ft, cut = in.filterCut, res = in.filterRes;
        picture(lab, vis::kSmallW, vis::kSmallH, kSmallScale, "The instrument filter's response; the line is FREQ.",
                [&](pt::ui::Canvas& c, int x, int y) { vis::draw_filter(c, x, y, vis::kSmallW, vis::kSmallH, type, cut / 255.f, res / 255.f, "FILTER", p.theme); });
    }

    ImGui::SeparatorText("Modulation (MODS)");
    ImGui::TextDisabled("The instrument has no envelope of its own: its volume envelope is a MOD (AHD or ADSR) sent to VOL, as in TrackWerk.");
    // The types the MODS screen offers (TRACKING and SCALAR are hidden there), by their screen names.
    const std::vector<songcore::ModType>& types = pt::ui::user_mod_types();
    for (size_t i = 0; i < in.modSlots.size(); ++i) {
        songcore::ModSlot& m = in.modSlots[i];
        ImGui::PushID(static_cast<int>(i));
        ImGui::SetNextItemWidth(120);
        if (ImGui::BeginCombo(fmt("MOD %d", static_cast<int>(i) + 1).c_str(), songcore::mod_type_display_name(m.type))) {
            for (songcore::ModType t : types)
                if (ImGui::Selectable(songcore::mod_type_display_name(t), t == m.type)) { m.type = t; changed = true; }
            ImGui::EndCombo();
        }
        if (m.type != songcore::ModType::NONE) {
            int dest = static_cast<int>(m.dest);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(110);
            if (ImGui::Combo("DEST", &dest, songcore::MOD_DEST_DISPLAY_NAMES, IM_ARRAYSIZE(songcore::MOD_DEST_DISPLAY_NAMES))) {
                m.dest = static_cast<songcore::ModDest>(dest);
                changed = true;
            }
            auto small = [&](const char* l, int* v) {
                ImGui::SameLine();
                ImGui::SetNextItemWidth(70);
                changed |= ImGui::SliderInt(l, v, 0, 255, "%02X");
                changed |= slider_wheel(v, 0, 255);
            };
            auto named = [&](const char* l, int* v, const std::vector<std::string>& names) {
                ImGui::SameLine();
                ImGui::SetNextItemWidth(70);
                const int n = static_cast<int>(names.size());
                *v = std::clamp(*v, 0, n - 1);
                changed |= ImGui::SliderInt(l, v, 0, n - 1, names[static_cast<size_t>(*v)].c_str());
                changed |= slider_wheel(v, 0, n - 1);
            };
            small("AMT", &m.amount);
            switch (m.type) {
                case songcore::ModType::AHD:
                case songcore::ModType::DRUM: small("ATK", &m.attack); small("HOLD", &m.hold); small("DEC", &m.decay); break;
                case songcore::ModType::ADSR:
                case songcore::ModType::TRIG: small("ATK", &m.attack); small("DEC", &m.decay); small("SUS", &m.sustain); small("REL", &m.release); break;
                case songcore::ModType::LFO:
                    named("OSC", &m.oscShape, pt::ui::osc_shapes());
                    named("TRIG", &m.lfoTrigMode, pt::ui::trig_modes());
                    small("FREQ", &m.lfoFreq);
                    break;
                case songcore::ModType::TRACKING: small("ATK", &m.attack); small("DEC", &m.decay); break;
                default: break;
            }
            // Its shape, beside it: the envelope with the playing note's dot, or the LFO's cycle.
            namespace vis = pt::ui::visuals;
            const Pictures& p = lab.pics;
            const std::string title = fmt("MOD %d", static_cast<int>(i) + 1);
            if (m.type == songcore::ModType::LFO) {
                const float hz = .05f * std::pow(400.f, m.lfoFreq / 255.f);
                const float phase = std::fmod(p.since_on() * hz, 1.f);
                const int shape = std::clamp(m.oscShape, 0, 9);
                ImGui::SameLine();
                picture(lab, vis::kSmallW, vis::kSmallH, 1.f, title + ": the LFO's shape; the dot is where it is now.",
                        [&](pt::ui::Canvas& c, int x, int y) { vis::draw_lfo(c, x, y, vis::kSmallW, vis::kSmallH, shape, phase, title, p.theme); });
            } else if (m.type == songcore::ModType::AHD || m.type == songcore::ModType::DRUM || m.type == songcore::ModType::ADSR ||
                       m.type == songcore::ModType::TRIG) {
                const bool adsr = m.type == songcore::ModType::ADSR || m.type == songcore::ModType::TRIG;
                vis::Envelope e;
                e.attack = m.attack / 255.f;
                e.hold = adsr ? 0.f : m.hold / 255.f;
                e.decay = m.decay / 255.f;
                e.sustains = adsr;
                e.sustain = adsr ? m.sustain / 255.f : 0.f;
                e.release = adsr ? m.release / 255.f : 0.f;
                const float d = p.dot(e);
                ImGui::SameLine();
                picture(lab, vis::kSmallW, vis::kSmallH, 1.f, title + ": the envelope; the dot is the playing note.",
                        [&](pt::ui::Canvas& c, int x, int y) { vis::draw_envelope(c, x, y, vis::kSmallW, vis::kSmallH, e, d, title, p.theme); });
            }
        }
        ImGui::PopID();
    }

    ImGui::SeparatorText("Table");
    changed |= hex_slider("TIC", &in.tableTicRate, HelpTopic::INST_TIC);
    {   // The instrument's table (its own number unless the song points it elsewhere), saved in the .pti.
        songcore::Project& pr = lab.project();
        const int tid = in.tableId >= 0 && in.tableId < static_cast<int>(pr.tables.size()) ? in.tableId : in.id;
        if (tid >= 0 && tid < static_cast<int>(pr.tables.size())) {
            std::vector<songcore::TableRow>& rows = pr.tables[static_cast<size_t>(tid)].rows;
            ImGui::TextDisabled("Table %02X: TSP, VOL (-1 = none) and three commands each row; played from each note at TIC speed.", tid);
            if (ImGui::BeginTable("table", 6, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg)) {
                const char* heads[] = {"ROW", "TSP", "VOL", "FX1", "FX2", "FX3"};
                for (const char* h : heads) ImGui::TableSetupColumn(h);
                ImGui::TableHeadersRow();
                auto hex = [&](const char* id, int* v, int lo, int hi, const char* f) {
                    ImGui::SetNextItemWidth(56);
                    changed |= ImGui::DragInt(id, v, .2f, lo, hi, f);
                    changed |= slider_wheel(v, lo, hi);
                };
                auto fx = [&](const char* id, int* type, int* value) {
                    ImGui::SetNextItemWidth(64);
                    if (ImGui::BeginCombo(fmt("##t%s", id).c_str(), *type ? songcore::effect_name(*type).c_str() : "---")) {
                        if (ImGui::Selectable("---", *type == 0)) { *type = 0; changed = true; }
                        for (int code = 1; code < 256; ++code) {   // every command the app names
                            const std::string n = songcore::effect_name(code);
                            if (n != "---" && ImGui::Selectable(n.c_str(), code == *type)) { *type = code; changed = true; }
                        }
                        ImGui::EndCombo();
                    }
                    ImGui::SameLine();
                    hex(fmt("##v%s", id).c_str(), value, 0, 255, "%02X");
                };
                for (size_t r = 0; r < rows.size(); ++r) {
                    songcore::TableRow& row = rows[r];
                    ImGui::PushID(static_cast<int>(r));
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn(); ImGui::Text("%X", static_cast<int>(r));
                    ImGui::TableNextColumn(); hex("##tsp", &row.transpose, 0, 255, "%02X");
                    ImGui::TableNextColumn(); hex("##vol", &row.volume, -1, 255, row.volume < 0 ? "--" : "%02X");
                    ImGui::TableNextColumn(); fx("1", &row.fx1Type, &row.fx1Value);
                    ImGui::TableNextColumn(); fx("2", &row.fx2Type, &row.fx2Value);
                    ImGui::TableNextColumn(); fx("3", &row.fx3Type, &row.fx3Value);
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            help_tooltip(HelpTopic::TABLE_TRANSPOSE);
        }
    }
    ImGui::SeparatorText("EQ");
    {   // The song's EQ slot this instrument uses; the slot's bands are the song's (not in the .pti).
        int eq = in.eqSlot;
        ImGui::SetNextItemWidth(260);
        if (ImGui::SliderInt("EQ", &eq, -1, songcore::POOL_EQPRESETS - 1, eq < 0 ? "OFF" : "%02X") | slider_wheel(&eq, -1, songcore::POOL_EQPRESETS - 1)) { in.eqSlot = eq; changed = true; }
        help_tooltip(HelpTopic::INST_EQ);
    }
    if (changed) lab.push_edit(before);
}

// The instrument effects rack (specs/instrument-effects.md): 4 slots run top to bottom after the instrument's filter,
// amp and pan, before the track fader. Saved with the Lab's settings, for A and B apart.
void rack_panel(Lab& lab) {
    ImGui::SeparatorText(lab.active == 0 ? "Instrument A's effects rack (slot 1 runs first)" : "Instrument B's effects rack (slot 1 runs first)");
    fxrack::Settings& rack = lab.set.rack[static_cast<size_t>(lab.active)];
    static std::vector<std::string> effects;
    if (effects.empty()) for (int e = 0; e < fxrack::kInstrumentEffects; ++e) effects.push_back(fxrack::effect_name(e));
    static const std::vector<std::string> onOff = {"OFF", "ON"};
    bool changed = false;
    int moveFrom = -1, moveDir = 0;
    for (int pos = 0; pos < fxrack::kSlots; ++pos) {
        fxrack::SlotSettings& s = rack[static_cast<size_t>(pos)];
        ImGui::PushID(pos);
        ImGui::AlignTextToFramePadding();
        ImGui::Text("SLOT %d", pos + 1);
        ImGui::SameLine();
        ImGui::BeginDisabled(pos == 0);
        if (ImGui::ArrowButton("up", ImGuiDir_Up)) { moveFrom = pos; moveDir = -1; }
        ImGui::EndDisabled();
        text_tooltip("Moves this slot up: it then runs before the one above. The effect keeps its sound and its tail.");
        ImGui::SameLine();
        ImGui::BeginDisabled(pos == fxrack::kSlots - 1);
        if (ImGui::ArrowButton("down", ImGuiDir_Down)) { moveFrom = pos; moveDir = 1; }
        ImGui::EndDisabled();
        text_tooltip("Moves this slot down: it then runs after the one below.");
        int e = s.effect;
        if (chooser("EFFECT", &e, effects, 0, 146.f)) {
            const bool on = s.on;
            s = fxrack::default_slot(e);   // a new effect starts from its own values
            s.on = on;
            changed = true;
        }
        text_tooltip("What this slot does to the sound: EMPTY passes it through. Click the sides to step, the middle for the list.");
        if (s.effect != fxrack::NONE) {
            knob_next();
            int on = s.on ? 1 : 0;
            if (chooser("ON", &on, onOff, 1, 92.f)) { s.on = on != 0; changed = true; }
            text_tooltip("OFF bypasses the slot: the sound passes exactly as if it were empty, and its tail stops.");
            if (const int modes = fxrack::mode_count(s.effect)) {
                std::vector<std::string> names;
                for (int m = 0; m < modes; ++m) names.push_back(fxrack::mode_name(s.effect, m));
                knob_next();
                if (chooser("MODE", &s.mode, names, 0, 146.f)) changed = true;
                text_tooltip("The effect's kind. The knobs keep their values.");
            }
            const fxrack::SlotSettings def = fxrack::default_slot(s.effect);
            for (int k = 0; k < fxrack::kKnobs; ++k) {
                const char* name = fxrack::knob_name(s.effect, s.mode, k);
                if (!name) continue;
                knob_next();
                int& v = s.knob[static_cast<size_t>(k)];
                const int hi = fxrack::knob_max(s.effect, k);
                if (knob(name, &v, 0, hi, def.knob[static_cast<size_t>(k)], fxrack::knob_text(s.effect, s.mode, k, v), hi < 255)) changed = true;
                if (fxrack::main_knob(s.effect) == k) text_tooltip(fmt("%s: this effect's main knob (the one the commands RK1-RK4 move in the app).", name));
            }
            knob_next();
            if (knob("MIX", &s.mix, 0, 255, def.mix, fmt("%d%%", s.mix * 100 / 255))) changed = true;
            text_tooltip(s.effect == fxrack::DELAY ? "MIX: the echoes' level over the dry sound."
                                                   : "MIX: dry (0%) to the effect alone (100%).");
        }
        ImGui::PopID();
        ImGui::Spacing();
    }
    if (moveFrom >= 0) lab.move_rack_slot(moveFrom, moveDir);
    else if (changed) { lab.push_rack(); lab.save_settings(); }
}

void effects_page(Lab& lab) {
    using pt::ui::HelpTopic;
    rack_panel(lab);
    Instrument& in = lab.ins();
    const Instrument before = in;
    ImGui::SeparatorText("This instrument (saved in the preset)");
    bool changed = false;
    changed |= hex_slider("REVERB SEND", &in.reverbSend, HelpTopic::INST_REVERB_SEND);
    changed |= hex_slider("DELAY SEND", &in.delaySend, HelpTopic::INST_DELAY_SEND);
    if (changed) lab.push_edit(before);

    ImGui::SeparatorText("The song's shared effects (for listening only, never saved)");
    songcore::Project& p = lab.project();
    bool g = false;
    g |= hex_slider("REVERB DECAY", &p.reverbFeedback, HelpTopic::NONE);
    g |= hex_slider("REVERB SIZE", &p.reverbSize, HelpTopic::NONE);
    g |= hex_slider("REVERB DAMP", &p.reverbDamp, HelpTopic::NONE);
    g |= hex_slider("REVERB WET", &p.reverbWet, HelpTopic::NONE);
    g |= hex_slider("DELAY TIME", &p.delayTime, HelpTopic::NONE);
    g |= hex_slider("DELAY FEEDBACK", &p.delayFeedback, HelpTopic::NONE);
    g |= hex_slider("DELAY WET", &p.delayWet, HelpTopic::NONE);
    g |= hex_slider("MASTER VOLUME", &p.masterVolume, HelpTopic::NONE);
    if (ImGui::Button("Back to TrackWerk's defaults")) {
        const songcore::Project& d = lab.newSong;
        p.reverbFeedback = d.reverbFeedback; p.reverbSize = d.reverbSize; p.reverbDamp = d.reverbDamp;
        p.reverbWet = d.reverbWet; p.delayTime = d.delayTime; p.delayFeedback = d.delayFeedback;
        p.delayWet = d.delayWet; p.masterVolume = d.masterVolume;
        g = true;
    }
    if (g) lab.host->push_globals();
}

// Draws the four-octave piano filling the width, `height` tall, as one item. Returns the key under
// the mouse (-1 none); `held`: the left button is down on it; `right`: it was right-clicked.
// `mapping` marks the key waiting for a PC key instead of the gamepad cursor.
int draw_keys(Lab& lab, const char* id, float height, bool mapping, bool* held, bool* right) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const int whites = lab::kPianoKeys / 12 * 7;
    const float ww = std::floor(ImGui::GetContentRegionAvail().x / whites), wh = std::max(90.f, height);
    const float bw = ww * .62f, bh = wh * .6f;
    ImGui::InvisibleButton(id, ImVec2(ww * whites, wh), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    *held = ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    *right = ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    static const int whiteSemis[7] = {0, 2, 4, 5, 7, 9, 11};
    static const int blackSemis[5] = {1, 3, 6, 8, 10};
    static const float blackPos[5] = {1, 2, 4, 5, 6};   // after which white key (1-based)
    const lab::Layout& l = lab.set.keys();
    int hoverKey = -1;
    auto lit = [&](int key) {
        const int midi = lab.midi_of(key);
        return !mapping && midi >= 0 && midi < 128 && lab.refs[midi] > 0;
    };
    auto marked = [&](int key) { return mapping ? lab.assigning == key : (lab.padPiano && lab.padKey == key); };
    const ImU32 markCol = mapping ? IM_COL32(255, 160, 0, 255) : IM_COL32(0, 200, 220, 255);
    if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
        for (int o = 0; o < lab::kPianoKeys / 12 && hoverKey < 0; ++o)   // black keys first: they sit on top
            for (int b = 0; b < 5; ++b) {
                const float x = origin.x + (o * 7 + blackPos[b]) * ww - bw * .5f;
                if (mouse.x >= x && mouse.x < x + bw && mouse.y >= origin.y && mouse.y < origin.y + bh) hoverKey = o * 12 + blackSemis[b];
            }
        if (hoverKey < 0 && mouse.y >= origin.y && mouse.y < origin.y + wh && mouse.x >= origin.x) {
            const int w = static_cast<int>((mouse.x - origin.x) / ww);
            if (w >= 0 && w < whites) hoverKey = (w / 7) * 12 + whiteSemis[w % 7];
        }
    }
    for (int w = 0; w < whites; ++w) {
        const int key = (w / 7) * 12 + whiteSemis[w % 7];
        const ImVec2 a(origin.x + w * ww, origin.y), b(a.x + ww - 1, origin.y + wh);
        dl->AddRectFilled(a, b, lit(key) ? IM_COL32(120, 190, 255, 255) : IM_COL32(235, 235, 240, 255), 3.f);
        if (whiteSemis[w % 7] == 0) dl->AddText(ImVec2(a.x + 4, b.y - 20), IM_COL32(90, 90, 100, 255), fmt("C%d", lab.set.octave + w / 7).c_str());
        const int sc = l.keys[static_cast<size_t>(key)];
        if (sc > 0) dl->AddText(ImVec2(a.x + 4, b.y - 40), IM_COL32(110, 110, 125, 255), SDL_GetScancodeName(static_cast<SDL_Scancode>(sc)));
        if (!mapping && lab.picked[static_cast<size_t>(key)]) dl->AddCircleFilled(ImVec2(a.x + ww * .5f, origin.y + bh + 14), 7, IM_COL32(245, 140, 30, 255));
        if (marked(key)) dl->AddRect(a, b, markCol, 3.f, 0, 4.f);
    }
    for (int o = 0; o < lab::kPianoKeys / 12; ++o)
        for (int bi = 0; bi < 5; ++bi) {
            const int key = o * 12 + blackSemis[bi];
            const float x = origin.x + (o * 7 + blackPos[bi]) * ww - bw * .5f;
            const ImVec2 a(x, origin.y), b(x + bw, origin.y + bh);
            dl->AddRectFilled(a, b, lit(key) ? IM_COL32(60, 140, 230, 255) : IM_COL32(30, 30, 36, 255), 3.f);
            const int sc = l.keys[static_cast<size_t>(key)];
            if (sc > 0) dl->AddText(ImVec2(x + 3, origin.y + bh - 20), IM_COL32(190, 190, 200, 255), SDL_GetScancodeName(static_cast<SDL_Scancode>(sc)));
            if (!mapping && lab.picked[static_cast<size_t>(key)]) dl->AddCircleFilled(ImVec2(x + bw * .5f, origin.y + bh - 30), 7, IM_COL32(245, 140, 30, 255));
            if (marked(key)) dl->AddRect(a, b, markCol, 3.f, 0, 4.f);
        }
    return hoverKey;
}

// The split keyboard as accordion buttons, in the board's own shape: two hands of 5 columns x 3
// rows with its column stagger, and the thumbs below (specs/accessible-accordion.md "On screen").
// Chord buttons show their chord, melody buttons their note; the key's root is light, what sounds is
// blue. The pinky columns and thumbs show their function and its state; held ones turn orange.
// Returns the note button under the mouse (0..29), Lab::kAssignOctaveDown/Up over the octave thumbs,
// or -1; `held`: the left button is down. Outside `mapping`, clicking a function key or thumb does its tap.
int draw_accordion(Lab& lab, const char* id, float height, bool mapping, bool* held) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    height = std::max(90.f, height);
    ImGui::InvisibleButton(id, ImVec2(width, height), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const bool rightClicked = ImGui::IsItemClicked(ImGuiMouseButton_Right);
    *held = ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    const bool hovered = ImGui::IsItemHovered() || ImGui::IsItemActive();
    const bool clicked = ImGui::IsItemClicked();
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    // 10 columns and a gap of 2 between the hands; 3 rows, half a row of stagger, the thumb row.
    const float cell = std::min(width / 12.5f, height / 4.7f);
    const float r = cell * .44f;
    const float x0 = origin.x + (width - cell * 12.f) * .5f;
    // Column stagger from the board (the layer pictures): the middle finger highest, the pinky lowest.
    static const float kStagger[lab::kAccordionCols] = {.5f, .25f, 0.f, .12f, .25f, .25f, .12f, 0.f, .25f, .5f};
    auto centre = [&](int col, int row) {
        return ImVec2(x0 + (col + (col >= 5 ? 2.f : 0.f)) * cell + cell * .5f,
                      origin.y + (kStagger[col] + (2 - row)) * cell + cell * .5f);
    };
    auto over = [&](ImVec2 c, float rad) {
        return hovered && (mouse.x - c.x) * (mouse.x - c.x) + (mouse.y - c.y) * (mouse.y - c.y) <= rad * rad;
    };
    // Text centred on `c`, `dy` lines down. `maxW` > 0: never wider than that, so it stays inside its circle or
    // box: a long label is drawn smaller (down to half size), in the same line.
    auto centred = [&](ImVec2 c, float dy, ImU32 col, const char* s, float maxW = 0.f) {
        ImFont* font = ImGui::GetFont();
        const float full = ImGui::GetFontSize();
        ImVec2 ts = ImGui::CalcTextSize(s);
        const float lineH = ts.y;
        float size = full;
        if (maxW > 0.f && ts.x > maxW) {
            size = full * std::max(.5f, maxW / ts.x);
            ts = font->CalcTextSizeA(size, FLT_MAX, 0.f, s);
        }
        dl->AddText(font, size, ImVec2(c.x - ts.x * .5f, c.y + dy * lineH + (lineH - ts.y) * .5f), col, s);
    };
    // The room for a label inside a circle of radius `rad`: its upper line (the name) and its lower one (the key).
    auto nameW = [](float rad) { return rad * 1.62f; };
    auto keyW = [](float rad) { return rad * 1.45f; };
    // Chord names as the map shows them, short enough for a button: maj7 -> M7, m(maj7) -> mM7, m7b5 -> ø7.
    auto short_name = [](std::string n) {
        static const std::pair<const char*, const char*> kShort[] = {
            {"m(maj9)", "mM9"}, {"m(maj7)", "mM7"}, {"+maj7", "+M7"}, {"maj9", "M9"}, {"maj7", "M7"}, {"m7b5", "\xC3\xB8" "7"}};
        for (const auto& p : kShort) {
            const size_t at = n.find(p.first);
            if (at != std::string::npos) { n.replace(at, std::strlen(p.first), p.second); break; }
        }
        return n;
    };
    const lab::Layout& l = lab.set.keys();
    const lab::Settings& st = lab.set;
    std::array<bool, lab::kAccordionKeys> lit{};
    for (const auto& dk : lab.downKey)
        if (dk.second >= 0 && dk.second < lab::kAccordionKeys) lit[static_cast<size_t>(dk.second)] = true;
    if (lab.chordKey >= 0 && lab.chordKey < lab::kAccordionKeys) lit[static_cast<size_t>(lab.chordKey)] = true;
    for (int k = 0; k < lab::kAccordionKeys; ++k) {   // melody notes still sounding (HOLD, Sustain)
        const int n = lab.button_note(k);
        if (n >= 0 && lab.refs[Lab::kMelody + n] > 0) lit[static_cast<size_t>(k)] = true;
    }
    const ImU32 ink = IM_COL32(20, 20, 26, 255), inkLight = IM_COL32(235, 235, 240, 255);
    const ImU32 fnFill = IM_COL32(170, 110, 40, 255), onFill = IM_COL32(40, 150, 120, 255), heldFill = IM_COL32(240, 140, 30, 255);
    int hover = -1;
    // The left pinky column's function keys (Z/Shift, V/Ctrl, 5/Alt), by row.
    static const char* kStrum[3] = {"Together", "Strum", "Arp"};
    static const char* kChordOctName[3] = {"Chords Low", "Chords Mid", "Chords High"};
    struct Fn { const char* label; const char* key; int sc; bool on, isHeld; };
    const Fn fns[3] = {
        {st.accSplit ? kChordOctName[std::clamp(st.accChordOct, -1, 1) + 1] : "-", "5 / Alt", SDL_SCANCODE_5, false, lab.melodyUp},
        {kStrum[std::clamp(st.accStrum, 0, 2)], "V / Ctrl", SDL_SCANCODE_V, st.accStrum != 0, lab.colourHeld},
        {st.accLatch ? "Latch ON" : "Latch", "Z / Shift", SDL_SCANCODE_Z, st.accLatch, lab.sustainHeld},
    };
    for (int col = 0; col < lab::kAccordionCols; ++col)
        for (int row = 0; row < lab::kAccordionRows; ++row) {
            const int k = col * lab::kAccordionRows + row;
            const ImVec2 c = centre(col, row);
            if (col == 0) {
                const Fn& f = fns[row];
                const ImU32 fill = f.isHeld ? heldFill : f.on ? onFill : fnFill;
                dl->AddCircleFilled(c, r, mapping ? IM_COL32(60, 60, 70, 255) : fill, 32);
                centred(c, -.75f, inkLight, f.label, nameW(r));
                centred(c, .3f, IM_COL32(240, 215, 170, 255), f.key, keyW(r));
                if (!mapping && clicked && over(c, r)) lab.accordion_key(f.sc, true);
                continue;
            }
            if (over(c, r)) hover = k;
            std::string label;
            ImU32 fill;
            bool dark = false;
            lab::Chord ch;
            if (lab.button_chord(k, &ch, nullptr)) {
                static const ImU32 kRow[lab::kAccordionRows] = {IM_COL32(150, 165, 200, 255), IM_COL32(235, 235, 240, 255),
                                                                IM_COL32(225, 195, 140, 255)};
                label = ch.iv.empty() ? std::string() : short_name(lab::chord_name(ch));   // a chord set's empty button: blank
                // The key's own chord (I, the home row's first finger) is the root: it stands out.
                fill = ch.iv.empty() ? IM_COL32(70, 70, 80, 255)
                     : row == 1 && !ch.borrowed && ch.root == lab.scaleRoot && !lab.useSet ? IM_COL32(255, 235, 120, 255) : kRow[row];
            } else {
                const int midi = lab.button_note(k);
                const int pc = midi >= 0 ? (midi - lab.scaleRoot + 120) % 12 : -1;
                // Follow: the chord's own tones (the strong notes) stand out in green; else the key's root notes.
                const bool follow = lab.following() && Lab::note_col(k) >= 4;
                bool tone = false;
                if (follow && midi >= 0)
                    for (int iv : lab.lastChord.iv) tone = tone || (midi - lab.lastChord.root - iv + 120) % 12 == 0;
                dark = follow ? !tone : pc != 0;
                static const char* kFlatNames[12] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
                const bool flat = follow ? lab.lastChord.flat   // as the chords name them
                                         : lab::grid_chord(lab.chord_steps(), lab.scaleRoot, 1, 0, false).flat;
                label = midi >= 0 ? fmt("%s%d", (flat ? kFlatNames : kNoteNames)[midi % 12], midi / 12 - 1) : std::string();
                fill = tone ? IM_COL32(120, 215, 150, 255) : dark ? IM_COL32(45, 45, 54, 255) : IM_COL32(235, 235, 240, 255);
            }
            if (!mapping && lit[static_cast<size_t>(k)]) { fill = IM_COL32(90, 165, 245, 255); dark = false; }
            dl->AddCircleFilled(c, r, fill, 32);
            dl->AddCircle(c, r, IM_COL32(70, 70, 80, 255), 32, 1.5f);
            centred(c, -.75f, dark ? inkLight : ink, label.c_str(), nameW(r));
            const int sc = l.keys[static_cast<size_t>(k)];
            if (sc > 0) centred(c, .3f, dark ? IM_COL32(150, 150, 165, 255) : IM_COL32(110, 110, 125, 255),
                                SDL_GetScancodeName(static_cast<SDL_Scancode>(sc)), keyW(r));
            if ((mapping && lab.assigning == k) || (!mapping && lab.padPiano && lab.padKey == k))
                dl->AddCircle(c, r + 3, mapping ? IM_COL32(255, 160, 0, 255) : IM_COL32(0, 200, 220, 255), 32, 4.f);
        }
    // Thumbs, smaller, fanning down toward the split: left X, C, Space; right Tab (Colour) and Esc (STOP).
    struct Thumb { ImVec2 c; std::string label; int code; int sc; const char* key; ImU32 fill; };
    auto name = [](int sc) { return sc > 0 ? SDL_GetScancodeName(static_cast<SDL_Scancode>(sc)) : ""; };
    const float ty = origin.y + 3.75f * cell;
    const bool colour = st.accColour || lab.colourHeld;
    const Thumb thumbs[5] = {
        {ImVec2(centre(2, 0).x, ty + .1f * cell),
         st.accSplit ? (st.accRightFollow ? "R: Follow" : "R: Scale") : (st.accChords ? "Chords" : "Notes"), -1, SDL_SCANCODE_X, "X",
         st.accSplit ? (st.accRightFollow ? onFill : fnFill) : (st.accChords ? onFill : fnFill)},
        {ImVec2(centre(3, 0).x + .15f * cell, ty + .3f * cell), st.accSplit ? fmt("Mel %d -", st.accMelodyOct) : fmt("Oct %d -", st.octave),
         Lab::kAssignOctaveDown, 0, name(l.octaveDown), fnFill},
        {ImVec2(centre(4, 0).x + .3f * cell, ty + .55f * cell), st.accSplit ? fmt("Mel %d +", st.accMelodyOct) : fmt("Oct %d +", st.octave),
         Lab::kAssignOctaveUp, 0, name(l.octaveUp), fnFill},
        {ImVec2(centre(6, 0).x - .15f * cell, ty + .3f * cell), colour ? "Colour ON" : "Colour", -1, SDL_SCANCODE_TAB, "Tab",
         lab.colourHeld ? heldFill : colour ? onFill : fnFill},
        {ImVec2(centre(7, 0).x, ty + .1f * cell), "STOP", -1, SDL_SCANCODE_ESCAPE, "Esc", IM_COL32(170, 50, 50, 255)},
    };
    const float tr = r * .8f;
    for (const Thumb& t : thumbs) {
        if (over(t.c, tr)) {
            if (t.code >= 0) hover = t.code;
            if (clicked && !mapping) {
                if (t.sc) lab.accordion_key(t.sc, true);
                else lab.octave_step(t.code == Lab::kAssignOctaveDown ? -1 : 1);
            }
        }
        dl->AddCircleFilled(t.c, tr, mapping && t.code < 0 ? IM_COL32(60, 60, 70, 255) : t.fill, 32);
        if (mapping && t.code >= 0 && lab.assigning == t.code) dl->AddCircle(t.c, tr + 3, IM_COL32(255, 160, 0, 255), 32, 4.f);
        centred(t.c, -.75f, inkLight, t.label.c_str(), nameW(tr));
        centred(t.c, .3f, IM_COL32(240, 215, 170, 255), t.key, keyW(tr));
    }
    // In the gap between the hands: the Key and Scale boxes (a click: the next one, a right-click: the one
    // before), then what the held modifiers do now.
    auto box = [&](float top, const char* title, const std::string& value, float left = 5.1f, float right = 6.9f, bool on = false) {
        const ImVec2 a(x0 + left * cell, origin.y + top * cell), b(x0 + right * cell, origin.y + (top + .95f) * cell);
        const bool in = hovered && mouse.x >= a.x && mouse.x < b.x && mouse.y >= a.y && mouse.y < b.y;
        dl->AddRectFilled(a, b, mapping ? IM_COL32(45, 45, 54, 255) : on ? (in ? IM_COL32(60, 175, 140, 255) : onFill)
                                : in ? IM_COL32(85, 85, 105, 255) : IM_COL32(60, 60, 75, 255), 8.f);
        dl->AddRect(a, b, IM_COL32(110, 110, 125, 255), 8.f, 0, 1.5f);
        const ImVec2 mid((a.x + b.x) * .5f, (a.y + b.y) * .5f);
        const float inner = b.x - a.x - 10.f;   // inside the box's rounded edge
        centred(mid, -1.1f, IM_COL32(170, 170, 185, 255), title, inner);
        centred(mid, .05f, inkLight, value.c_str(), inner);
        return mapping || !in ? 0 : clicked ? 1 : rightClicked ? -1 : 0;
    };
    const int nScales = static_cast<int>(Lab::scales().size());
    const int keyStep = box(.1f, "KEY (click)", kNoteNames[std::clamp(lab.scaleRoot, 0, 11)], 5.1f, 5.97f);
    // The chord page (Enter), green on page 2; a click switches it too.
    if (box(.1f, "Enter", st.accPage == 1 ? "PAGE 2" : "PAGE 1", 6.03f, 6.9f, st.accPage == 1)) lab.accordion_key(SDL_SCANCODE_RETURN, true);
    // Split or Both hands: a big button under the left hand.
    if (box(3.7f, "HANDS (click)", st.accSplit ? "Split" : "Both hands", .05f, 1.95f)) lab.toggle_split();
    const int scaleStep = box(1.2f, "SCALE (click)", Lab::scales()[static_cast<size_t>(std::clamp(lab.scale, 0, nScales - 1))].name);
    if (keyStep) { lab.scaleRoot = lab.set.scaleRoot = (lab.scaleRoot + 12 + keyStep) % 12; lab.save_settings(); }
    if (scaleStep) { lab.scale = lab.set.scale = (std::clamp(lab.scale, 0, nScales - 1) + nScales + scaleStep) % nScales; lab.save_settings(); }
    // The octaves: Split, one box per hand (CHORDS low / middle / high, MELODY's first C); Both hands, one.
    static const char* kChordOct[3] = {"Low", "Middle", "High"};
    if (st.accSplit) {
        const int chordStep = box(2.3f, "CHORDS", kChordOct[std::clamp(st.accChordOct, -1, 1) + 1], 5.1f, 5.97f);
        const int melodyStep = box(2.3f, "MELODY", fmt("C%d", st.accMelodyOct), 6.03f, 6.9f);
        if (chordStep) { lab.set.accChordOct = std::clamp(st.accChordOct + chordStep, -1, 1); lab.lastVoicing.clear(); lab.save_settings(); }
        if (melodyStep) lab.octave_step(melodyStep);
    } else if (const int octStep = box(2.3f, "OCTAVE", fmt("C%d", st.octave))) {
        lab.octave_step(octStep);
    }
    // The left hand's chord set: a click opens the picker.
    std::string setName = lab.useSet ? lab.chordSet.name : std::string("In key");
    if (setName.size() > 16) setName = setName.substr(0, 15) + "...";
    if (box(3.4f, "CHORD SET", setName)) { lab.showSets = true; lab.scan_sets(); }
    std::string heldNow;   // what the held modifiers do now
    if (lab.sustainHeld) heldNow += "Sustain  ";
    if (lab.colourHeld) heldNow += "Colour  ";
    if (lab.melodyUp) heldNow += "Melody +1";
    if (!mapping && !heldNow.empty()) centred(ImVec2(x0 + 6.f * cell, origin.y + 4.45f * cell), 0.f, heldFill, heldNow.c_str());
    return hover;
}

// The chord set picker: RESET (In key), ADD (a new set), In key, the presets by genre and My sets, each with its Edit.
void chord_sets_window(Lab& lab) {
    static bool editing = false;
    static lab::ChordSet edit;
    static char nameBuf[64] = "";
    static std::string message;
    if (!lab.showSets) { editing = false; return; }
    ImGui::SetNextWindowSize(ImVec2(760, 660), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Chord sets", &lab.showSets)) { ImGui::End(); return; }
    static const char* const kNumeral[12] = {"I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII"};
    static const char* const kInterval[12] = {"R", "b2", "2", "b3", "3", "4", "b5", "5", "#5", "6", "b7", "7"};
    auto chords_of = [&lab](const lab::ChordSet& s) {
        std::string out;
        for (const lab::SetChord& c : s.slots)
            if (c.root >= 0) out += (out.empty() ? "" : "  ") + lab::chord_name(lab::set_chord(c, lab.scaleRoot, lab.chord_steps(), false));
        return out;
    };
    // Opens the editor on a copy of `from` (nullptr: the In key grid's two pages); a preset saves as a copy.
    auto open_editor = [&](const lab::ChordSet* from, const std::string& name) {
        edit = from ? *from : lab::ChordSet{};
        if (!from) {
            static const int kRowOf[3] = {1, 2, 0};
            for (int page = 0; page < 2; ++page)
                for (int r = 0; r < 3; ++r)
                    for (int c = 0; c < 4; ++c) {
                        lab::Chord g = lab::grid_chord(lab.chord_steps(), lab.scaleRoot, kRowOf[r], c, false);
                        if (page) g = lab::flip_quality(g);
                        if (g.iv.empty()) continue;
                        lab::SetChord& s = edit.slots[page * lab::kPageSlots + lab::set_slot(kRowOf[r], c)];
                        s.root = (g.root - lab.scaleRoot + 12) % 12;
                        s.flat = g.flat;
                        s.type = lab::kCustomType;   // a shape the type list lacks stays as its own notes
                        s.iv = g.iv;
                        for (int t = 0; t < lab::kChordTypes; ++t)
                            if (lab::chord_type_iv(t) == g.iv) { s.type = t; s.iv.clear(); break; }
                    }
        }
        edit.name = name;
        edit.genre.clear();
        edit.numerals.clear();
        std::snprintf(nameBuf, sizeof nameBuf, "%s", name.c_str());
        editing = true;
        message.clear();
    };
    ImGui::Text("In use: %s", lab.useSet ? lab.chordSet.name.c_str() : "In key");
    ImGui::SameLine();
    ImGui::BeginDisabled(!lab.useSet);
    if (ImGui::Button("RESET", ImVec2(90, 0))) { lab.all_off(); lab.pick_set(""); message = "Back to In key."; }
    ImGui::EndDisabled();
    text_tooltip("Back to In key: the 12-chord grid of KEY and SCALE (and its page 2).");
    ImGui::SameLine();
    if (ImGui::Button("ADD", ImVec2(90, 0))) {
        const lab::ChordSet blank;
        open_editor(&blank, "New set");
    }
    text_tooltip("A new set of your own, starting blank: pick each button's root and chord (or build one note by "
                 "note), name it and save it under My sets.");
    ImGui::TextWrapped("Chords fill the left hand's buttons home row first (A S D F), then the top row, then the bottom "
                       "row: 12 on page 1, and 13 to 24 on page 2 (Enter switches pages). Buttons a set leaves empty "
                       "are blank and silent. Presets are written in Roman numerals against KEY, so they follow it; a "
                       "major or minor preset suits a matching scale. In key's page 2 is the grid with every chord's "
                       "quality turned over (C becomes Cm, Dm becomes D). Edit beside a set opens it in the editor; "
                       "a preset or In key saves as your own copy.");
    if (!lab.setProblems.empty()) {
        ImGui::TextColored(ImVec4(1.f, .7f, .3f, 1.f), "This set's file had lines that were skipped:");
        for (const std::string& p : lab.setProblems) ImGui::BulletText("%s", p.c_str());
    }
    ImGui::Separator();
    ImGui::BeginChild("sets", ImVec2(0, editing ? ImGui::GetContentRegionAvail().y * .38f : 0), ImGuiChildFlags_Borders);
    const float buttonsW = 120.f;   // Edit (and Delete) at the right of every row
    auto row_width = [&] { return ImVec2(std::max(80.f, ImGui::GetContentRegionAvail().x - buttonsW), 0); };
    if (ImGui::Selectable("In key (the 12-chord grid of KEY and SCALE)", !lab.useSet, 0, row_width())) { lab.all_off(); lab.pick_set(""); }
    ImGui::SameLine();
    if (ImGui::SmallButton("Edit##inkey")) open_editor(nullptr, "My chords");
    text_tooltip("Opens the In key grid (both pages) in the editor, to save a changed copy under My sets.");
    std::string genre;
    bool open = false;
    for (const lab::ChordSet& p : lab::chord_presets()) {
        if (p.genre != genre) { genre = p.genre; open = ImGui::CollapsingHeader(genre.c_str()); }
        if (!open) continue;
        const std::string id = "preset:" + p.name;
        ImGui::PushID(id.c_str());
        if (ImGui::Selectable(("    " + p.name).c_str(), lab.set.accChordSet == id, 0, row_width())) { lab.all_off(); lab.pick_set(id); }
        text_tooltip((p.info + "\nIn " + kNoteNames[lab.scaleRoot] + ": " + chords_of(p)).c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("Edit")) open_editor(&p, p.name + " (mine)");
        text_tooltip("Opens this preset in the editor; saving makes your own copy (the preset never changes).");
        ImGui::PopID();
    }
    if (ImGui::CollapsingHeader("My sets", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (lab.userSets.empty()) ImGui::TextDisabled("    None yet: ADD one, or Edit a set and save it. (%s)", lab.setsDir.c_str());
        for (const Lab::UserSet& u : lab.userSets) {
            const std::string id = "user:" + u.file;
            ImGui::PushID(u.file.c_str());
            if (ImGui::Selectable(("    " + u.name).c_str(), lab.set.accChordSet == id, 0, row_width())) {
                lab.all_off();
                if (!lab.pick_set(id)) message = "Could not read " + u.file + ": back to In key.";
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("Edit")) {
                lab.all_off();
                if (lab.pick_set(id)) open_editor(&lab.chordSet, lab.chordSet.name);
                else message = "Could not read " + u.file + ": back to In key.";
            }
            text_tooltip("Opens this set in the editor; saving under the same name replaces it.");
            ImGui::SameLine();
            if (ImGui::SmallButton("Delete")) {
                message = lab.delete_set(u.file) ? u.name + " went to the recycle bin." : "Could not delete " + u.file + ".";
                ImGui::PopID();
                break;   // the list changed
            }
            text_tooltip("Sends this set's file to the recycle bin (you can restore it from there).");
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    if (!message.empty()) ImGui::TextWrapped("%s", message.c_str());
    if (editing) {
        ImGui::Separator();
        ImGui::SetNextItemWidth(260);
        ImGui::InputText("Name", nameBuf, sizeof nameBuf);
        ImGui::TextDisabled("Roots are relative to KEY (I = KEY's root), so the set follows KEY. Type \"custom\" builds a "
                            "chord note by note (R is the root).");
        static const char* const kSlotName[3] = {"Home", "Top", "Bottom"};
        if (ImGui::BeginTable("slots", 5, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
                              ImVec2(0, std::max(160.f, ImGui::GetContentRegionAvail().y - 40.f)))) {
            for (int k = 0; k < lab::kSetSlots; ++k) {
                lab::SetChord& s = edit.slots[k];
                ImGui::PushID(k);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("P%d %s %d", k / lab::kPageSlots + 1, kSlotName[k % lab::kPageSlots / 4], k % 4 + 1);
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(110);
                const std::string rootLabel = s.root < 0 ? std::string("(empty)")
                    : fmt("%s (%s)", kNumeral[s.root], lab::chord_name(lab::set_chord({s.root, 0, s.flat}, lab.scaleRoot, lab.chord_steps(), false)).c_str());
                if (ImGui::BeginCombo("##root", rootLabel.c_str())) {
                    if (ImGui::Selectable("(empty)", s.root < 0)) s.root = -1;
                    for (int r = 0; r < 12; ++r) {
                        const bool flat = kNumeral[r][0] == 'b';
                        const std::string item = fmt("%s (%s)", kNumeral[r],
                            lab::chord_name(lab::set_chord({r, 0, flat}, lab.scaleRoot, lab.chord_steps(), false)).c_str());
                        if (ImGui::Selectable(item.c_str(), s.root == r)) { s.root = r; s.flat = flat; }
                    }
                    ImGui::EndCombo();
                }
                ImGui::TableNextColumn();
                ImGui::SetNextItemWidth(80);
                ImGui::BeginDisabled(s.root < 0);
                if (ImGui::BeginCombo("##type", lab::chord_type_name(s.type))) {
                    for (int t = 0; t <= lab::kCustomType; ++t)
                        if (ImGui::Selectable(lab::chord_type_name(t), s.type == t)) {
                            if (t == lab::kCustomType && s.type != t) s.iv = lab::chord_type_iv(s.type);   // starts from the chord it was
                            s.type = t;
                        }
                    ImGui::EndCombo();
                }
                ImGui::TableNextColumn();
                if (s.type == lab::kCustomType) {   // the notes, from the root: click to add or take away
                    if (s.iv.empty() || s.iv[0] != 0) s.iv.insert(s.iv.begin(), 0);
                    for (int iv = 0; iv < 12; ++iv) {
                        const bool on = std::find(s.iv.begin(), s.iv.end(), iv) != s.iv.end();
                        if (iv) ImGui::SameLine(0, 2);
                        ImGui::PushStyleColor(ImGuiCol_Button, on ? ImVec4(.16f, .59f, .47f, 1.f) : ImVec4(.25f, .25f, .3f, 1.f));
                        ImGui::PushID(iv);
                        if (ImGui::SmallButton(kInterval[iv]) && iv != 0) {   // the root always sounds
                            if (on) s.iv.erase(std::find(s.iv.begin(), s.iv.end(), iv));
                            else if (s.iv.size() < 7) { s.iv.push_back(iv); std::sort(s.iv.begin(), s.iv.end()); }
                        }
                        ImGui::PopID();
                        ImGui::PopStyleColor();
                    }
                }
                ImGui::EndDisabled();
                ImGui::TableNextColumn();
                if (s.root >= 0) {
                    const lab::Chord c = lab::set_chord(s, lab.scaleRoot, lab.chord_steps(), false);
                    ImGui::TextUnformatted(c.iv.empty() ? "(pick 2 to 7 notes)" : lab::chord_name(c).c_str());
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (ImGui::Button("Save to My sets", ImVec2(160, 0))) {
            edit.name = nameBuf;
            if (edit.name.empty()) edit.name = "My chords";
            lab.all_off();
            const std::string file = lab.save_set(edit);
            message = file.empty() ? lab.status : "Saved as " + file + " in " + lab.setsDir + ".";
            if (!file.empty()) editing = false;
        }
        text_tooltip("Saves a plain-text file in Documents\\TrackWerk\\SynthLab\\chord-sets and plays it. A set with the "
                     "same name is replaced; presets never are.");
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) editing = false;
    }
    ImGui::End();
}

void sequencer(Lab& lab);

void piano(Lab& lab) {
    if (ImGui::RadioButton("PIANO", !lab.seqTab)) lab.seqTab = false;
    ImGui::SameLine();
    if (ImGui::RadioButton("SEQ", lab.seqTab)) lab.seqTab = true;
    text_tooltip("SEQ: a short loop to hear the synth play a phrase. It keeps playing when you come back to PIANO, "
                 "and the keys play on top of it; together they never pass TrackWerk's voices.");
    ImGui::SameLine(0, 24);
    if (lab.seqTab) { sequencer(lab); return; }
    // Controls row.
    if (ImGui::Checkbox("HOLD", &lab.hold) && !lab.hold) lab.release_held();
    text_tooltip("Keeps notes sounding after you let go, to hear what the knobs do. Press a held key again to let it go. Gamepad: START.");
    ImGui::SameLine();
    if (ImGui::Button("All notes off")) lab.all_off();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110);
    ImGui::SliderInt("Velocity", &lab.velocity, 1, 127);
    slider_wheel(&lab.velocity, 1, 127);
    if (!lab.split_octaves()) {   // Split: each hand's octave is a box on the map
        ImGui::SameLine();
        ImGui::SetNextItemWidth(90);
        if (ImGui::InputInt("Octave", &lab.set.octave)) {
            lab.set.octave = std::clamp(lab.set.octave, 0, 6);
            lab.save_settings();
        }
        text_tooltip("The piano's first C. PAGE UP / PAGE DOWN change it too.");
    }
    if (lab.accordion()) {
        // The split keyboard's accordion. The mouse plays one button at a time, like the piano.
        ImGui::SameLine(0, 24);
        if (ImGui::RadioButton("Split", lab.set.accSplit)) { lab.set.accSplit = true; lab.save_settings(); }
        text_tooltip("Split: the left hand plays chords, the right hand the melody, at the same time. The HANDS button on "
                     "the map switches.\n"
                     "Chords (left hand), in the key and scale, so every chord fits:\n"
                     "  home row  I  IV  V  vi       (C major: C F G Am)\n"
                     "  top row   ii iii vii bVII    (Dm Em B\xC2\xB0 Bb; in minor V major instead of bVII)\n"
                     "  bottom    Imaj7 IVmaj7 V7 vi7\n"
                     "Enter turns to page 2: the same places with the opposite quality (C major: Cm Fm Gm A / D E B Bbm / "
                     "C7 F7 Gm7 A7), and back.\n"
                     "CHORD SET (the box between the hands) swaps this grid for a preset progression (by genre) or one of "
                     "your own: up to 12 chords, home row first, then the top row, then the bottom row.\n"
                     "Each chord takes the inversion nearest the last one, with its root an octave down as the bass.\n"
                     "Right hand: 15 buttons, its pinky included. They climb from the bottom row, index finger to pinky, each row "
                     "going on where the one below ended (a 7-note scale: two octaves and the top tonic; a pentatonic: three "
                     "octaves). X switches Scale and Follow: the last chord's own scale, from its root, "
                     "by chord-scale theory. A chord in the key plays the key scale's mode (in C harmonic minor, G7 plays G "
                     "Phrygian dominant: F, never F#); any other chord a scale from its quality (major Ionian, minor Dorian, "
                     "7 Mixolydian, m7b5 Locrian, dim diminished, aug whole tone). Pentatonics, blues and Hirajoshi keep "
                     "their shape, major or minor to match. Every chord tone is always in it. The root nearest the MELODY "
                     "octave's C; its chord tones show green. Before any chord, Follow plays the scale.");
        ImGui::SameLine();
        if (ImGui::RadioButton("Both hands", !lab.set.accSplit)) { lab.set.accSplit = false; lab.save_settings(); }
        text_tooltip("Both hands: all 27 buttons play the melody, as on an accordion row: each row's tonic is on the right index "
                     "finger, the right hand climbs from it and the left hand plays the 4 scale notes below it (C major: F G A B | "
                     "C D E F G); the row above is an octave up. X switches them to chords: the chord grid on the left, the same "
                     "an octave up on the right by finger (the right pinky then plays nothing).");
        ImGui::SameLine();
        ImGui::TextDisabled("(keys)");
        text_tooltip("The function keys (tap / hold on your board):\n"
                     "  Z / Shift: Latch on or off (a chord sounds until the next chord or STOP) / Sustain while held\n"
                     "  V / Ctrl: Together, Strum (30 ms low to high) or Arp (sixteenths at SEQ's BPM) / Colour while held\n"
                     "  5 / Alt: (Split) the chords' octave: low, middle, high / the melody an octave up while held\n"
                     "  Thumbs: X right hand Scale/Follow (Both hands: notes/chords), C octave down, Space octave up\n"
                     "  (Split: the melody's octave only), Tab Colour on or off (add9, sus4 on V), Enter chord page 1 or 2\n"
                     "  (PAGE on the map); Esc STOP (every note off, latch released).\n"
                     "Split or Both hands: the HANDS button under the left hand.\n"
                     "The key, the scale and the octaves: click their boxes between the hands (right-click: back or down one).\n"
                     "CHORD SET (under them) opens the chord set picker: In key, presets by genre, My sets (each with Edit),\n"
                     "ADD for a new set of your own, RESET back to In key.\n"
                     "Split has an octave per hand (CHORDS and MELODY); Both hands one for every button.\n"
                     "Latch, Strum/Arp, Colour, the hands, the key, the scale, the octaves, the chord set and the page are "
                     "remembered.\n"
                     "Click a function key or thumb in the picture to do its tap.");
        {
            ImGui::SameLine(0, 24);
            ImGui::SetNextItemWidth(70);
            if (ImGui::BeginCombo("Key", kNoteNames[lab.scaleRoot])) {
                for (int i = 0; i < 12; ++i)
                    if (ImGui::Selectable(kNoteNames[i], i == lab.scaleRoot)) { lab.all_off(); lab.scaleRoot = lab.set.scaleRoot = i; lab.save_settings(); }
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(170);
            if (ImGui::BeginCombo("Scale", Lab::scales()[static_cast<size_t>(lab.scale)].name)) {
                for (int i = 0; i < static_cast<int>(Lab::scales().size()); ++i)
                    if (ImGui::Selectable(Lab::scales()[static_cast<size_t>(i)].name, i == lab.scale)) { lab.all_off(); lab.scale = lab.set.scale = i; lab.save_settings(); }
                ImGui::EndCombo();
            }
            text_tooltip("Chromatic plays every note: the rows carry on from each other instead of repeating an octave up. "
                         "Pentatonic, blues, chromatic, melodic minor, Phrygian dominant (Hijaz), whole tone, diminished and Hirajoshi "
                         "change the melody only: their chords come from the major or minor scale with the same third. "
                         "Or click the Key and Scale boxes between the hands.");
        }
        bool held = false;
        const int k = draw_accordion(lab, "accordion", std::max(90.f, ImGui::GetContentRegionAvail().y - 4.f), false, &held);
        chord_sets_window(lab);
        static int mouseButton = -1;
        if (held && k >= 0 && k < lab::kAccordionKeys && k != mouseButton) {
            lab.key_up(Lab::kMouse);
            lab.key_down(Lab::kMouse, k);
            mouseButton = k;
        } else if (!held && mouseButton >= 0) {
            lab.key_up(Lab::kMouse);
            mouseButton = -1;
        }
        return;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(220);
    // shortcut: main has CHD's 16 built-in chords; follow the song's chord banks once chord-editor merges.
    const std::string chordLabel = lab.chordSlot < 0 ? std::string("Single notes")
        : fmt("CHD %X: %s", lab.chordSlot, songcore::Chord(lab.chordSlot).name.c_str());
    if (ImGui::BeginCombo("Chord", chordLabel.c_str())) {
        if (ImGui::Selectable("Single notes", lab.chordSlot < 0)) lab.chordSlot = -1;
        for (int sl = 0; sl < 16; ++sl)
            if (ImGui::Selectable(fmt("CHD %X: %s", sl, songcore::Chord(sl).name.c_str()).c_str(), sl == lab.chordSlot))
                lab.chordSlot = sl;
        ImGui::EndCombo();
    }
    text_tooltip("TrackWerk's own chords: each key plays the chord a CHD would.");
    if (lab.chordSlot >= 0) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120);
        ImGui::SliderInt("Voicing", &lab.voicing, 0, 15, "%X");
        slider_wheel(&lab.voicing, 0, 15);
        text_tooltip("CHD's second digit: 0-3 inversions, 4-7 drop-2, 8-B drop-3, C-F spread.");
    }

    // Your own chord: the right-clicked notes.
    {
        std::string names;
        for (int k = 0; k < lab::kPianoKeys; ++k)
            if (lab.picked[static_cast<size_t>(k)]) names += fmt("%s%d ", kNoteNames[k % 12], lab.set.octave + k / 12);
        ImGui::Button(lab.any_picked() ? "Play picked chord" : "Right-click keys to pick a chord");
        if (ImGui::IsItemActivated()) lab.chord_down(Lab::kChordPlay);
        if (ImGui::IsItemDeactivated()) lab.key_up(Lab::kChordPlay);
        text_tooltip("Right-click piano keys to pick notes, then hold this button, SPACE, or click a picked key to play them together. "
                     "Gamepad: hold L2, X picks the note under the cursor, Y plays the chord.");
        if (lab.any_picked()) {
            ImGui::SameLine();
            ImGui::TextUnformatted(names.c_str());
            ImGui::SameLine();
            if (ImGui::SmallButton("Clear")) lab.picked.fill(false);
        }
    }
    // The mouse plays one key at a time; sliding across keys moves the note. Right-click picks a note
    // for your own chord; left-click on a picked note plays them all.
    bool held = false, right = false;
    const int hoverKey = draw_keys(lab, "piano", std::max(90.f, ImGui::GetContentRegionAvail().y - 26.f), false, &held, &right);
    if (right && hoverKey >= 0) lab.picked[static_cast<size_t>(hoverKey)] = !lab.picked[static_cast<size_t>(hoverKey)];
    static int mouseKey = -1;
    if (held && hoverKey >= 0 && hoverKey != mouseKey) {
        lab.key_up(Lab::kMouse);
        if (lab.picked[static_cast<size_t>(hoverKey)]) lab.chord_down(Lab::kMouse);
        else lab.key_down(Lab::kMouse, hoverKey);
        mouseKey = hoverKey;
    } else if (!held && mouseKey >= 0) {
        lab.key_up(Lab::kMouse);
        mouseKey = -1;
    }
}

// The SEQ tab: a piano roll of sixteenths, two octaves high. Click an empty cell for a note, drag right to make it
// longer, stack notes for a chord; click a note (or right-click) to remove it. Edits are heard at once.
void sequencer(Lab& lab) {
    Lab::Sequencer& q = lab.seq;
    bool edited = false;
    const bool live = q.playing && lab.player.playing;
    if (ImGui::Button(live ? "Stop##seq" : "Play##seq", ImVec2(60, 0))) { if (live) lab.seq_stop(); else lab.seq_play(); }
    text_tooltip("Plays the loop on the instrument under test, round and round, until you stop it.");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110);
    if (ImGui::InputInt("BPM", &q.bpm)) { q.bpm = std::clamp(q.bpm, 40, 240); edited = true; }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(80);
    static const char* kBars[3] = {"1 bar", "2 bars", "4 bars"};
    const int barIdx = q.steps == 16 ? 0 : q.steps == 32 ? 1 : 2;
    if (ImGui::BeginCombo("Length", kBars[barIdx])) {
        for (int i = 0; i < 3; ++i)
            if (ImGui::Selectable(kBars[i], i == barIdx)) { q.steps = 16 << i; edited = true; }
        ImGui::EndCombo();
    }
    text_tooltip("How long the loop is, in bars of 16 sixteenths. Notes past the end stay, and play again when it grows.");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(100);
    int oct = q.low / 12 - 1;
    if (ImGui::InputInt("Grid octave", &oct)) { q.low = 12 * (std::clamp(oct, 0, 7) + 1); }
    text_tooltip("The lowest C the grid shows; it shows two octaves up from there. Notes outside stay and still play.");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(130);
    static const char* kStarters[5] = {"Arpeggio", "Bass line", "Chords", "Melody", "Clear"};
    if (ImGui::BeginCombo("##starter", "Start from...")) {
        for (int i = 0; i < 5; ++i)
            if (ImGui::Selectable(kStarters[i])) { if (i < 4) lab.seq_starter(i); else q.notes.clear(); edited = true; }
        ImGui::EndCombo();
    }
    text_tooltip("Fills the loop with a starter phrase from the grid's lowest C (replacing what is there), or clears it.");
    ImGui::SameLine();
    ImGui::TextDisabled("Click: add  -  drag right: longer  -  click a note: remove");

    // The grid
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const int rows = 25;
    const float labelW = 34.f;
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float ch = std::max(5.f, std::floor((ImGui::GetContentRegionAvail().y - 4.f) / rows));
    const float cw = std::max(6.f, std::floor((ImGui::GetContentRegionAvail().x - labelW) / q.steps));
    ImGui::InvisibleButton("seqgrid", ImVec2(labelW + cw * q.steps, ch * rows), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const int step = static_cast<int>(std::floor((mouse.x - origin.x - labelW) / cw));
    const int row = static_cast<int>(std::floor((mouse.y - origin.y) / ch));
    const bool inCell = step >= 0 && step < q.steps && row >= 0 && row < rows;
    const int midi = q.low + rows - 1 - row;
    auto covering = [&](int s, int m) {
        for (size_t i = 0; i < q.notes.size(); ++i)
            if (q.notes[i].midi == m && s >= q.notes[i].step && s < q.notes[i].step + q.notes[i].length) return static_cast<int>(i);
        return -1;
    };
    static int dragNote = -1;
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && inCell) {
        const int at = covering(step, midi);
        if (at >= 0) q.notes.erase(q.notes.begin() + at);
        else { q.notes.push_back({step, 1, midi}); dragNote = static_cast<int>(q.notes.size()) - 1; }
        edited = true;
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && inCell) {
        const int at = covering(step, midi);
        if (at >= 0) { q.notes.erase(q.notes.begin() + at); edited = true; }
    }
    if (dragNote >= 0 && dragNote < static_cast<int>(q.notes.size()) && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        Lab::SeqNote& n = q.notes[static_cast<size_t>(dragNote)];
        int limit = q.steps - n.step;   // up to the loop's end, or the next note on the same key
        for (const Lab::SeqNote& o : q.notes)
            if (&o != &n && o.midi == n.midi && o.step > n.step) limit = std::min(limit, o.step - n.step);
        const int len = std::clamp(step - n.step + 1, 1, std::max(1, limit));
        if (len != n.length) { n.length = len; edited = true; }
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) dragNote = -1;

    const float gx = origin.x + labelW;
    for (int r = 0; r < rows; ++r) {
        const int m = q.low + rows - 1 - r;
        const bool black = (m % 12 == 1 || m % 12 == 3 || m % 12 == 6 || m % 12 == 8 || m % 12 == 10);
        const float y = origin.y + r * ch;
        dl->AddRectFilled(ImVec2(gx, y), ImVec2(gx + cw * q.steps, y + ch), black ? IM_COL32(24, 27, 34, 255) : IM_COL32(34, 38, 47, 255));
        if (m % 12 == 0)
            dl->AddText(ImVec2(origin.x + 2, y + (ch - ImGui::GetFontSize()) * .5f), IM_COL32(170, 180, 200, 255), fmt("C%d", m / 12 - 1).c_str());
    }
    for (int s = 0; s <= q.steps; ++s)
        dl->AddLine(ImVec2(gx + s * cw, origin.y), ImVec2(gx + s * cw, origin.y + rows * ch),
                    s % 16 == 0 ? IM_COL32(150, 160, 180, 200) : s % 4 == 0 ? IM_COL32(90, 98, 115, 180) : IM_COL32(50, 55, 66, 160));
    if (live) {   // the playhead
        const double stepSec = 15.0 / q.bpm;
        const int at = static_cast<int>(lab.player.posFrames.load() / (stepSec * lab.audio->sampleRate())) % q.steps;
        dl->AddRectFilled(ImVec2(gx + at * cw, origin.y), ImVec2(gx + (at + 1) * cw, origin.y + rows * ch), IM_COL32(0, 200, 220, 40));
    }
    for (const Lab::SeqNote& n : q.notes) {
        const int r = q.low + rows - 1 - n.midi;
        if (r < 0 || r >= rows || n.step >= q.steps) continue;
        const float x0 = gx + n.step * cw, x1 = gx + std::min(n.step + n.length, q.steps) * cw, y = origin.y + r * ch;
        dl->AddRectFilled(ImVec2(x0 + 1, y + 1), ImVec2(x1 - 1, y + ch - 1), IM_COL32(0, 190, 210, 255), 2.f);
    }
    if (inCell && ImGui::IsItemHovered())
        dl->AddRect(ImVec2(gx + step * cw, origin.y + row * ch), ImVec2(gx + (step + 1) * cw, origin.y + (row + 1) * ch), IM_COL32(255, 255, 255, 90));
    if (edited && live) lab.seq_play();
}

// The PC keys of the chosen layout on a drawn piano the size of the main one. Click a piano key,
// then press the PC key that should play it.
void key_map_window(Lab& lab) {
    if (!lab.showKeyMap) { lab.assigning = -1; return; }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x - 20, 420), ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + 10, vp->WorkPos.y + vp->WorkSize.y - 430), ImGuiCond_Appearing);
    if (!ImGui::Begin(fmt("Piano keys: %s###keymap", lab::layout_name(lab.set.layout)).c_str(), &lab.showKeyMap)) { ImGui::End(); return; }
    lab::Layout& l = lab.set.keys();
    if (lab.assigning >= 0) {
        const std::string what = lab.assigning == Lab::kAssignOctaveDown ? std::string("OCTAVE DOWN")
                               : lab.assigning == Lab::kAssignOctaveUp   ? std::string("OCTAVE UP")
                               : fmt("%s%d", kNoteNames[lab.assigning % 12], lab.set.octave + lab.assigning / 12);
        ImGui::TextColored(ImVec4(1, .7f, .2f, 1), "Press the PC key for %s  (ESC: no key)", what.c_str());
    } else {
        ImGui::TextUnformatted("Click a piano key, then press the PC key that plays it. Nothing sounds while this window is open.");
    }
    auto name = [](int sc) { return sc > 0 ? SDL_GetScancodeName(static_cast<SDL_Scancode>(sc)) : "none"; };
    if (ImGui::Button(fmt("Octave down: %s", name(l.octaveDown)).c_str())) lab.assigning = Lab::kAssignOctaveDown;
    ImGui::SameLine();
    if (ImGui::Button(fmt("Octave up: %s", name(l.octaveUp)).c_str())) lab.assigning = Lab::kAssignOctaveUp;
    ImGui::SameLine(0, 30);
    if (ImGui::Button("Reset this layout")) { l = lab::default_layout(lab.set.layout); lab.save_settings(); }
    bool held = false, right = false;
    if (lab.accordion()) {
        const int key = draw_accordion(lab, "mapaccordion", ImGui::GetContentRegionAvail().y - 4.f, true, &held);
        if (key != -1 && ImGui::IsItemClicked()) lab.assigning = key;
    } else {
        const int key = draw_keys(lab, "mappiano", ImGui::GetContentRegionAvail().y - 4.f, true, &held, &right);
        if (ImGui::IsItemClicked() && key >= 0) lab.assigning = key;
    }
    ImGui::End();
}

// The gamepad mapping, through SDL's own controller mappings: the button set for a job gets that job's
// place, so ImGui's navigation and the Lab's buttons both follow it. Each controller's original mapping is
// kept, so a change always starts from the buttons as printed.
void apply_pad_map(const lab::Settings& set) {
    static std::map<std::string, std::string> original;   // GUID -> SDL's mapping as it came
    for (int j = 0; j < SDL_NumJoysticks(); ++j) {
        if (!SDL_IsGameController(j)) continue;
        char guid[64];
        SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(j), guid, sizeof guid);
        if (!original.count(guid)) {
            char* m = SDL_GameControllerMappingForDeviceIndex(j);
            if (!m) continue;
            original[guid] = m;
            SDL_free(m);
        }
        // "guid,name,a:b0,b:b1,...": keep the first two fields and every binding the map does not cover.
        std::vector<std::string> fields;
        std::string field;
        for (char c : original[guid] + ",") {
            if (c != ',') { field += c; continue; }
            if (!field.empty()) fields.push_back(field);
            field.clear();
        }
        if (fields.size() < 2) continue;
        std::map<std::string, std::string> bind;
        for (size_t i = 2; i < fields.size(); ++i) {
            const size_t colon = fields[i].find(':');
            if (colon != std::string::npos) bind[fields[i].substr(0, colon)] = fields[i].substr(colon + 1);
        }
        std::string mapping = fields[0] + "," + fields[1] + ",";
        auto covered = [](const std::string& k) {
            for (int f = 0; f < lab::kPadButtons; ++f) if (k == lab::pad_button(f)) return true;
            return false;
        };
        for (const auto& [k, v] : bind) if (!covered(k)) mapping += k + ":" + v + ",";
        for (int f = 0; f < lab::kPadButtons; ++f) {
            const auto it = bind.find(lab::pad_button(set.pad[static_cast<size_t>(f)]));
            if (it != bind.end()) mapping += std::string(lab::pad_button(f)) + ":" + it->second + ",";
        }
        SDL_GameControllerAddMapping(mapping.c_str());
    }
}

void settings_window(Lab& lab) {
    if (!lab.showSettings) return;
    ImGui::SetNextWindowSize(ImVec2(560, 380), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(.5f, .5f));
    if (!ImGui::Begin("Settings", &lab.showSettings)) { ImGui::End(); return; }
    ImGui::SeparatorText("Piano keys");
    ImGui::SetNextItemWidth(260);
    if (ImGui::BeginCombo("Layout", lab::layout_name(lab.set.layout))) {
        for (int i = 0; i < lab::kLayouts; ++i)
            if (ImGui::Selectable(lab::layout_name(i), i == lab.set.layout)) {
                lab.all_off();
                lab.set.layout = i;
                lab.assigning = -1;
                lab.save_settings();
            }
        ImGui::EndCombo();
    }
    text_tooltip("Default: two rows like most trackers, the number row for the black keys of the upper octave.\n"
                 "My split keyboard: your 36-key board in gaming mode (Esc + X), played as an accessible accordion "
                 "(specs/accessible-accordion.md): 4 note columns on the left hand and 5 on the right, every note and chord in "
                 "the key you choose. Split: left hand in-key chords, right hand a 15-note melody; Both hands: all 27 buttons. "
                 "The left pinky column and the thumbs are function keys: Z Latch / Shift Sustain, V Strum or Arp / Ctrl "
                 "Colour, 5 the chords' octave (Split) / Alt melody up; thumbs X right hand Scale/Follow, C and Space octave "
                 "(Split: the melody's), Enter chord page 1 or 2, Tab Colour, Esc STOP. Split or Both hands: the HANDS button.\n"
                 "Both can be changed key by key, and each keeps its own changes.");
    ImGui::SameLine();
    if (ImGui::Button("Edit piano keys...")) lab.showKeyMap = true;

    ImGui::SeparatorText("ROMs");
    {   // specs/rom-files.md: the user's own ROM files, one folder per ROM synth; never shipped or downloaded.
        static char romBuf[512] = {};
        static bool romInit = false;
        if (!romInit) { std::snprintf(romBuf, sizeof romBuf, "%s", lab.set.romsDir.c_str()); romInit = true; }
        ImGui::SetNextItemWidth(380);
        ImGui::InputTextWithHint("##roms", (lab.appRoot + "/ROMS (default)").c_str(), romBuf, sizeof romBuf);
        ImGui::SameLine();
        if (ImGui::Button("Use folder")) {
            lab.set.romsDir = romBuf;
            lab.save_settings();
            lab.roms.start(lab.set.romsDir.empty() ? lab.appRoot + "/ROMS" : lab.set.romsDir);
        }
        ImGui::SameLine();
        if (ImGui::Button("Look again")) lab.roms.start(lab.roms.root());
        text_tooltip("The ROM engines play only from your own ROM dumps: TrackWerk never ships, downloads or looks for one. "
                     "Each has its own folder below this one; drop the files there and press Look again. "
                     "A synth whose files are missing stays in the list, silent.");
        load_roms_ui(lab, "settings");
        for (const lab::RomSynth& r : lab.roms.list()) {
            const bool ready = r.info->rom->ready();
            int found = 0;
            for (const studio::RomFile& file : r.report.files) found += file.found;
            ImGui::Text("%s", r.info->name);
            ImGui::SameLine(140);
            if (ready) ImGui::TextColored(ImVec4(.4f, .9f, .4f, 1.f), "ready");
            else if (r.loading) ImGui::TextDisabled("loading...");
            else ImGui::TextColored(ImVec4(1.f, .45f, .35f, 1.f), "%s", r.report.error.c_str());
            ImGui::SameLine();
            ImGui::TextDisabled("%s: %d of %d files found   %s", r.info->rom->folder, found, static_cast<int>(r.report.files.size()), r.dir.c_str());
            for (const studio::RomFile& file : r.report.files) {
                ImGui::TextDisabled("    %s", file.found ? "found  " : "missing");
                ImGui::SameLine();
                ImGui::TextUnformatted(file.name.c_str());
            }
        }
    }

    ImGui::SeparatorText("MIDI keyboard");
    const std::string cur = lab.set.midiIn.empty() ? std::string("None") : lab.set.midiIn;
    ImGui::SetNextItemWidth(320);
    if (ImGui::BeginCombo("MIDI input", cur.c_str())) {
        if (ImGui::Selectable("None", lab.set.midiIn.empty())) lab.open_midi("");
        for (int i = 0; i < lab.midiIn.device_count(); ++i) {
            const std::string n = lab.midiIn.device_name(i);
            if (ImGui::Selectable(n.c_str(), n == lab.set.midiIn)) lab.open_midi(n);
        }
        ImGui::EndCombo();
    }
    text_tooltip("A MIDI keyboard plays the instrument through TrackWerk's own MIDI input.");
    ImGui::SeparatorText("MIDI file player");
    static char sfBuf[512] = {};
    static bool sfInit = false;
    if (!sfInit) { std::snprintf(sfBuf, sizeof sfBuf, "%s", lab.set.soundfont.c_str()); sfInit = true; }
    ImGui::SetNextItemWidth(380);
    ImGui::InputTextWithHint("##sf", "GeneralUser GS (default)", sfBuf, sizeof sfBuf);
    ImGui::SameLine();
    if (ImGui::Button("Use SoundFont")) { lab.set.soundfont = sfBuf; lab.save_settings(); lab.load_soundfont(); }
    text_tooltip("The .sf2 that plays the parts other than the main part. Empty = GeneralUser GS. "
                 "If the file goes missing, GeneralUser GS plays instead.");
    ImGui::SeparatorText("Visuals");
    if (ImGui::Checkbox("Synth pictures", &lab.set.visuals)) lab.save_settings();
    if (ImGui::Checkbox("Mouse wheel changes values", &lab.set.wheelEdits)) lab.save_settings();
    text_tooltip("Off: the wheel only scrolls, even over a control. On: it turns a knob when the mouse is at the knob's centre, "
                 "steps a list over its box, and moves a slider anywhere over its bar.");
    text_tooltip("The live picture of each synth and the small pictures of its envelopes, filters and shapes. "
                 "Off: none is drawn and they cost nothing.");
    ImGui::SeparatorText("Performance");
    {
        static const char* kCores[] = {"Auto", "Off", "1 helper", "2 helpers", "3 helpers"};
        int pick = lab.set.synthCores + 1;
        ImGui::SetNextItemWidth(160);
        if (ImGui::Combo("Synth cores", &pick, kCores, 5)) { lab.set.synthCores = pick - 1; lab.save_settings(); lab.apply_cores(); }
        ImGui::SameLine();
        ImGui::TextDisabled("now %d", lab.engine->synthHelpers());
        text_tooltip("Synth voices render on spare CPU cores beside the audio thread, so one core carries less and more "
                     "voices fit before crackles. The sound is exactly the same: voices are mixed back in their usual order.\n"
                     "Kept on the audio thread: sampler voices, voices whose table has commands in it, and every voice "
                     "using the Mutable modules' shared noise generator (Elements, Rings and some Plaits and Braids "
                     "models), which keep one lane in their usual order so their noise stays the same.\n"
                     "Auto: up to 3 helpers. Never more than the chosen device has spare cores.");
    }
    ImGui::SeparatorText("Audio output");
    ImGui::SetNextItemWidth(380);
    if (ImGui::BeginCombo("Output device", lab.set.audioOut.empty() ? "System default" : lab.set.audioOut.c_str())) {
        if (ImGui::Selectable("System default", lab.set.audioOut.empty())) lab.set_audio_out("");
        for (int i = 0; i < SDL_GetNumAudioDevices(0); ++i) {
            const char* n = SDL_GetAudioDeviceName(i, 0);
            if (n && ImGui::Selectable(n, lab.set.audioOut == n)) lab.set_audio_out(n);
        }
        ImGui::EndCombo();
    }
    text_tooltip("Where the Lab plays. A device that is gone at the next start plays on the system's default instead.");
    ImGui::SeparatorText("Gamepad");
    ImGui::TextWrapped("Each job below is done by the button you choose (the Lab's own mapping, apart from TrackWerk's). "
                       "Hold L2 to play the piano: LEFT/RIGHT move the cursor a note, UP/DOWN an octave, A plays the note, "
                       "X picks it for your chord, Y plays the picked chord.");
    bool padChanged = false;
    if (ImGui::BeginTable("pad", 2, ImGuiTableFlags_SizingFixedFit)) {
        for (int f = 0; f < lab::kPadButtons; ++f) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(lab::pad_job(f));
            ImGui::TableNextColumn();
            ImGui::PushID(f);
            int& by = lab.set.pad[static_cast<size_t>(f)];
            ImGui::SetNextItemWidth(130);
            if (ImGui::BeginCombo("##by", lab::pad_label(by))) {
                for (int b = 0; b < lab::kPadButtons; ++b)
                    if (ImGui::Selectable(lab::pad_label(b), b == by)) { by = b; padChanged = true; }
                ImGui::EndCombo();
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if (ImGui::Button("Buttons as printed")) {
        for (int f = 0; f < lab::kPadButtons; ++f) lab.set.pad[static_cast<size_t>(f)] = f;
        padChanged = true;
    }
    if (padChanged) { apply_pad_map(lab.set); lab.save_settings(); }
    ImGui::End();
}

void midi_page(Lab& lab) {
    Player& p = lab.player;
    if (ImGui::Button("Load .mid")) {
        // shortcut: the owner's MIDI Library path, fixed; a Settings field if anyone else uses the Lab.
        const std::string dir = "H:/Semple Packs/MIDI Library";
        const bool haveDir = GetFileAttributesW(widen(dir).c_str()) != INVALID_FILE_ATTRIBUTES;
        const std::string path = file_dialog(false, haveDir ? dir : lab.fs->root(), "", true);
        if (!path.empty()) lab.load_midi(path);
    }
    ImGui::SameLine();
    const bool hasFile = !p.file.events.empty();
    ImGui::BeginDisabled(!hasFile);
    if (ImGui::Button(p.playing ? "Restart" : "Play")) { p.restart = true; p.playing = true; }
    ImGui::SameLine();
    if (ImGui::Button("Stop")) p.stop = true;
    ImGui::EndDisabled();
    ImGui::SameLine();
    bool loop = p.loop;
    if (ImGui::Checkbox("Loop", &loop)) p.loop = loop;
    if (hasFile) {
        ImGui::SameLine(0, 20);
        const double t = static_cast<double>(p.posFrames.load()) / lab.audio->sampleRate();
        const char* slash = std::strrchr(p.filePath.c_str(), '\\');
        ImGui::Text("%d:%02d / %d:%02d   %s", static_cast<int>(t) / 60, static_cast<int>(t) % 60,
                    static_cast<int>(p.file.length) / 60, static_cast<int>(p.file.length) % 60,
                    slash ? slash + 1 : p.filePath.c_str());
    }
    // The mixer: fade the other parts back to hear the instrument better, or the other way round.
    {
        static float mainDb = 0.f, otherDb = 0.f;
        auto fader = [](const char* label, float& db, std::atomic<float>& gain, const char* tip) {
            ImGui::SetNextItemWidth(200);
            bool moved = ImGui::SliderFloat(label, &db, -40.f, 0.f, db <= -40.f ? "off" : "%.0f dB");
            if (const int steps = wheel_steps(ImGui::IsItemHovered())) { db = std::clamp(db + steps, -40.f, 0.f); moved = true; }
            if (moved)
                gain = db <= -40.f ? 0.f : std::pow(10.f, db / 20.f);
            text_tooltip(tip);
        };
        fader("Main part", mainDb, p.mainGain,
              "The part your instrument plays, and the piano (the same sound). Ctrl+click to type a value.");
        ImGui::SameLine(0, 30);
        fader("Other parts", otherDb, p.otherGain, "Every part the SoundFont plays. Ctrl+click to type a value.");
    }
    if (!p.sfError.empty()) ImGui::TextColored(ImVec4(1, .5f, .4f, 1), "%s", p.sfError.c_str());
    else ImGui::TextDisabled("Other parts: %s", p.sfPath.c_str());

    ImGui::SeparatorText("Parts: pick the one the instrument under test plays");
    if (hasFile && (p.muteMask || p.soloMask)) {
        if (ImGui::SmallButton("Clear mutes and solos")) { p.muteMask = 0; p.soloMask = 0; }
    }
    if (!hasFile) { ImGui::TextDisabled("Load a .mid file (H:\\Semple Packs\\MIDI Library has a sorted collection)."); return; }
    // Each part's meter: jumps to the velocity of every note it starts and falls back over about half a
    // second; stays faintly lit while it holds notes. Smoothed here, per frame.
    static float level[16] = {};
    const float fall = std::exp(-ImGui::GetIO().DeltaTime * 6.f);
    for (int c = 0; c < 16; ++c) {
        level[c] *= fall;
        const int hit = p.chanHit[c].exchange(0, std::memory_order_relaxed);
        if (hit) level[c] = std::max(level[c], hit / 127.f);
        if (p.chanOn[c].load(std::memory_order_relaxed) > 0) level[c] = std::max(level[c], .3f);
        if (!p.playing) level[c] = 0.f;
    }
    if (ImGui::BeginTable("parts", 7, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
        ImGui::TableSetupColumn("Playing", ImGuiTableColumnFlags_WidthFixed, 90);
        ImGui::TableSetupColumn("Main", ImGuiTableColumnFlags_WidthFixed, 50);
        ImGui::TableSetupColumn("Mute", ImGuiTableColumnFlags_WidthFixed, 50);
        ImGui::TableSetupColumn("Solo", ImGuiTableColumnFlags_WidthFixed, 50);
        ImGui::TableSetupColumn("Channel", ImGuiTableColumnFlags_WidthFixed, 110);
        ImGui::TableSetupColumn("Instrument in the file");
        ImGui::TableSetupColumn("Notes", ImGuiTableColumnFlags_WidthFixed, 70);
        ImGui::TableHeadersRow();
        for (const auto& part : p.file.parts) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            {
                // A dot that lights with each note and a bar as loud as it; the main part's in orange.
                const float lv = level[part.channel & 15];
                const bool isMain = p.mainChannel == part.channel;
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 o = ImGui::GetCursorScreenPos();
                const float h = ImGui::GetTextLineHeight();
                const ImVec4 on = isMain ? ImVec4(1.f, .62f, .2f, 1.f) : ImVec4(.35f, .9f, .45f, 1.f);
                const ImVec4 off(.25f, .25f, .3f, 1.f);
                auto mix = [&](float t) {
                    return ImGui::GetColorU32(ImVec4(off.x + (on.x - off.x) * t, off.y + (on.y - off.y) * t,
                                                     off.z + (on.z - off.z) * t, 1.f));
                };
                dl->AddCircleFilled(ImVec2(o.x + h * .5f, o.y + h * .5f), h * .32f, mix(std::min(1.f, lv * 1.6f)), 16);
                const float bx = o.x + h * 1.2f, bw = 60.f;
                dl->AddRectFilled(ImVec2(bx, o.y + h * .3f), ImVec2(bx + bw, o.y + h * .7f), ImGui::GetColorU32(off), 2.f);
                if (lv > .01f)
                    dl->AddRectFilled(ImVec2(bx, o.y + h * .3f), ImVec2(bx + bw * lv, o.y + h * .7f), mix(1.f), 2.f);
                ImGui::Dummy(ImVec2(bx + bw - o.x, h));
            }
            ImGui::TableNextColumn();
            const bool main = p.mainChannel == part.channel;
            if (ImGui::RadioButton(fmt("##m%d", part.channel).c_str(), main))
                lab.with_player_stopped([&] { p.mainChannel = part.channel; });
            const int bit = 1 << part.channel;
            ImGui::TableNextColumn();
            bool muted = (p.muteMask & bit) != 0;
            if (ImGui::Checkbox(fmt("##mute%d", part.channel).c_str(), &muted)) p.muteMask ^= bit;
            text_tooltip("Mute this part. Any solo overrides the mutes.");
            ImGui::TableNextColumn();
            bool solo = (p.soloMask & bit) != 0;
            if (ImGui::Checkbox(fmt("##solo%d", part.channel).c_str(), &solo)) p.soloMask ^= bit;
            text_tooltip("Solo: only soloed parts play. Solo several to hear them together.");
            ImGui::TableNextColumn();
            ImGui::Text("%d%s", part.channel + 1, part.channel == 9 ? " (drums)" : "");
            ImGui::TableNextColumn();
            std::string name = "(no program)";
            if (p.sf) {
                const int idx = tsf_get_presetindex(p.sf, part.channel == 9 ? 128 : 0, part.program < 0 ? 0 : part.program);
                if (idx >= 0) name = tsf_get_presetname(p.sf, idx);
            }
            ImGui::Text("%s", main ? (name + "  ->  " + lab.ins().name).c_str() : name.c_str());
            ImGui::TableNextColumn();
            ImGui::Text("%d", part.notes);
        }
        ImGui::EndTable();
    }
}

void lab_frame(Lab& lab) {
    lab.poll_sounds();
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::Begin("Synth Lab", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                           ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoSavedSettings);
    top_bar(lab);
    ImGui::Separator();

    // A/B and presets.
    for (int i = 0; i < 2; ++i) {
        if (i) ImGui::SameLine();
        const bool on = lab.active == i;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::Button(fmt("%c: %s", 'A' + i, lab.project().instruments[static_cast<size_t>(i)].name.c_str()).c_str(), ImVec2(260, 0)))
            lab.set_active(i);
        if (on) ImGui::PopStyleColor();
    }
    text_tooltip("Two instruments side by side: the piano and MIDI keyboard play the lit one. Gamepad: X.");
    ImGui::SameLine();
    if (ImGui::Button("Copy to other")) {
        const int other = 1 - lab.active;
        Instrument& dst = lab.project().instruments[static_cast<size_t>(other)];
        Instrument copy = lab.ins();
        copy.id = other;
        copy.sampleId = dst.sampleId;
        const auto source = copy.sampleFilePath;
        copy.sampleFilePath = dst.sampleFilePath;   // apply_slot / load_sample bring the source over
        dst = copy;
        lab.slot[other] = lab.slot[lab.active];
        if (lab.slot[other].isSynth) lab.apply_slot(other);
        else if (lab.slot[other].isSound) lab.apply_sound(other, true);
        else if (dst.instrumentType == songcore::InstrumentType::SOUNDFONT) {   // your own file: loaded for the other one too
            lab.host->set_instrument_type(other, songcore::InstrumentType::SOUNDFONT);
            lab.sfAsk[other] = true;
            lab.sfStart[other] = SDL_GetTicks();
        }
        else if (source) lab.host->load_sample(other, *source);
        dst.name = lab.ins().name;
        lab.host->push_instrument(other);
    }
    text_tooltip("Copies the lit instrument over the other one, to compare a change.");
    ImGui::SameLine(0, 30);
    if (ImGui::Button("Load .pti")) {
        const std::string path = file_dialog(false, lab.fs->instruments_directory(), "");
        if (!path.empty()) {
            lab.all_off();
            if (lab.load_pti(lab.active, path)) lab.status = "Loaded " + path;
            else lab.status = "Could not load " + path;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Save .pti")) {
        const std::string path = file_dialog(true, lab.fs->instruments_directory(), lab.ins().name + ".pti");
        if (!path.empty())
            lab.status = pt::ui::save_instrument_preset(*lab.host, *lab.fs, lab.active, path) ? "Saved " + path : "Could not save " + path;
    }
    text_tooltip("TrackWerk's own .pti, so the app loads it from INSTRUMENT > LOAD.");
    ImGui::SameLine();
    if (ImGui::Button("Test note")) lab.test_note();
    text_tooltip("C-4 for one second, within the voice limit. Gamepad: Y.");
    ImGui::SameLine();
    if (ImGui::Button("Settings")) lab.showSettings = !lab.showSettings;
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(.1f, .6f, .85f, 1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(.2f, .72f, .95f, 1));
    if (ImGui::Button("SYNTH FOLDERS")) lab.showFolders = !lab.showFolders;
    ImGui::PopStyleColor(2);
    text_tooltip("Move synths into or out of TrackWerk, export a synth as a folder to share, import one.");
    ImGui::SameLine(0, 30);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(.75f, .18f, .18f, 1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(.9f, .25f, .25f, 1));
    if (ImGui::Button("  STOP  ")) lab.panic();
    ImGui::PopStyleColor(2);
    text_tooltip("Stops every sound at once: notes, held notes and the MIDI file. Keyboard: ESC. Gamepad: SELECT (BACK).");
    if (!lab.status.empty()) { ImGui::SameLine(0, 20); ImGui::TextDisabled("%s", lab.status.c_str()); }

    const float pianoH = lab.accordion() ? 380.f : 250.f;   // the accordion buttons need the room
    ImGui::BeginChild("list", ImVec2(260, -pianoH), ImGuiChildFlags_Borders);
    synth_list(lab);
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("pages", ImVec2(0, -pianoH), ImGuiChildFlags_Borders);
    if (ImGui::BeginTabBar("tabs")) {
        const int want = lab.showMidiTab ? 3 : lab.tabStep ? (lab.tab + lab.tabStep + 4) % 4 : -1;
        auto flags = [&](int i) { return want == i ? ImGuiTabItemFlags_SetSelected : 0; };
        const bool soundTab = lab.soundView >= 0 || lab.slot[lab.active].isSound ||
                              lab.ins().instrumentType == songcore::InstrumentType::SOUNDFONT;
        if (ImGui::BeginTabItem(soundTab ? "Sound###tab0" : "Synth###tab0", nullptr, flags(0))) {
            lab.tab = 0;
            if (soundTab) sounds_page(lab);
            else synth_page(lab);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Instrument", nullptr, flags(1))) { lab.tab = 1; instrument_page(lab); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Effects", nullptr, flags(2))) { lab.tab = 2; effects_page(lab); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("MIDI file", nullptr, flags(3))) { lab.tab = 3; midi_page(lab); ImGui::EndTabItem(); }
        lab.showMidiTab = false;
        lab.tabStep = 0;
        ImGui::EndTabBar();
    }
    ImGui::EndChild();
    ImGui::BeginChild("piano", ImVec2(0, 0), ImGuiChildFlags_Borders);
    piano(lab);
    ImGui::EndChild();
    ImGui::End();
    settings_window(lab);
    synth_folders_window(lab);
    key_map_window(lab);
}

void style() {
    ImGui::StyleColorsDark();
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 6; s.FrameRounding = 5; s.GrabRounding = 5; s.TabRounding = 5; s.ChildRounding = 6;
    s.FramePadding = ImVec2(8, 5); s.ItemSpacing = ImVec2(10, 8);
    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(.11f, .11f, .13f, 1);
    c[ImGuiCol_ChildBg] = ImVec4(.13f, .13f, .16f, 1);
    c[ImGuiCol_FrameBg] = ImVec4(.20f, .21f, .25f, 1);
    c[ImGuiCol_FrameBgHovered] = ImVec4(.27f, .29f, .35f, 1);
    c[ImGuiCol_SliderGrabActive] = ImVec4(.98f, .62f, .25f, 1);
    c[ImGuiCol_SliderGrab] = ImVec4(.90f, .55f, .20f, 1);
    c[ImGuiCol_Header] = ImVec4(.90f, .55f, .20f, .35f);
    c[ImGuiCol_HeaderHovered] = ImVec4(.90f, .55f, .20f, .55f);
    c[ImGuiCol_Button] = ImVec4(.22f, .23f, .28f, 1);
    c[ImGuiCol_ButtonHovered] = ImVec4(.32f, .34f, .40f, 1);
    c[ImGuiCol_ButtonActive] = ImVec4(.90f, .55f, .20f, .8f);
    c[ImGuiCol_Tab] = ImVec4(.18f, .19f, .23f, 1);
    c[ImGuiCol_TabSelected] = ImVec4(.90f, .55f, .20f, .7f);
    c[ImGuiCol_TabHovered] = ImVec4(.90f, .55f, .20f, .9f);
}

// ── the instrument effects rack (specs/instrument-effects.md) ──────────────────────────────────
struct CoresRender { std::vector<char> wav; double seconds = 0; };
}  // namespace
// `setup`: runs on the fresh engine before the song is made (the rack check attaches its racks there).
static CoresRender cores_render(const std::vector<int>& models, int helpers, const std::string& path,
                                const std::function<void(AudioEngine&)>& setup = {});
namespace {

// A test signal: a 0.1 s stereo saw chord at -6 dB, then `silence` seconds of nothing.
std::vector<float> rack_signal(double silence) {
    const int on = 4800, n = on + static_cast<int>(silence * 48000);
    std::vector<float> x(static_cast<size_t>(2 * n), 0.f);
    for (int i = 0; i < on; ++i) {
        const float a = static_cast<float>(std::fmod(i * 220.0 / 48000.0, 1.0)) - .5f;
        const float b = static_cast<float>(std::fmod(i * 330.0 / 48000.0, 1.0)) - .5f;
        x[static_cast<size_t>(2 * i)] = .5f * a + .2f * b;
        x[static_cast<size_t>(2 * i + 1)] = .2f * a + .5f * b;
    }
    return x;
}
// Through the rack in 256-frame blocks, as the engine calls it.
void rack_run(fxrack::Rack& r, std::vector<float>& x, size_t from = 0, size_t to = SIZE_MAX) {
    to = std::min(to, x.size() / 2);
    for (size_t i = from; i < to; i += 256) r.process(x.data() + 2 * i, static_cast<int>(std::min<size_t>(256, to - i)), 48000.f);
}
fxrack::Settings rack_of(std::initializer_list<fxrack::SlotSettings> slots) {
    fxrack::Settings s{};
    size_t k = 0;
    for (const auto& x : slots) s[k++] = x;
    return s;
}
fxrack::SlotSettings fx_slot(int effect, int mode = 0) {
    fxrack::SlotSettings s = fxrack::default_slot(effect);
    s.mode = mode;
    if (effect == fxrack::EQ) s.knob[0] = 220;   // a flat EQ would change nothing
    return s;
}

// `--check`: every effect in every mode processes the sound (changes it, stays finite); bypass (empty, off, off
// mid-sound) is bit-exact; the slots run in order and move() keeps that; a silent slot stops running and wakes on
// sound; settings out of range are clamped. Then in the engine: a song through empty (or all-off) racks is the
// same file as with none, a reverb rack changes it, and helper cores leave a racked song bit-identical.
bool check_rack(std::FILE* f) {
    bool ok = true;
    auto report = [&](bool pass, const std::string& what) { ok &= pass; if (f) std::fprintf(f, "%s: rack: %s\n", pass ? "PASS" : "FAIL", what.c_str()); };
    const std::vector<float> dry = rack_signal(1.0);
    std::string quiet;
    int tried = 0;
    for (int e = 1; e < fxrack::kInstrumentEffects; ++e)
        for (int m = 0; m < std::max(1, fxrack::mode_count(e)); ++m) {
            fxrack::Rack r;
            r.set(rack_of({fx_slot(e, m)}));
            std::vector<float> x = dry;
            rack_run(r, x);
            double diff = 0;
            bool finite = true;
            for (size_t i = 0; i < x.size(); ++i) { finite &= std::isfinite(x[i]); diff = std::max(diff, static_cast<double>(std::fabs(x[i] - dry[i]))); }
            ++tried;
            if (!finite || diff < 1e-3) quiet += fmt(" %s/%s(%.5f)", fxrack::effect_name(e), fxrack::mode_name(e, m), diff);
        }
    report(quiet.empty(), fmt("each of the 10 effects processes in every mode (%d tried)%s", tried, quiet.empty() ? "" : (", unchanged or not finite:" + quiet).c_str()));

    {   // bypass: empty, a slot that is off, and an effect switched off in the middle of its tail
        fxrack::Rack empty, off, mid;
        fxrack::SlotSettings rv = fx_slot(fxrack::REVERB), dl = fx_slot(fxrack::DELAY);
        rv.on = false; dl.on = false;
        off.set(rack_of({rv, {}, dl}));
        mid.set(rack_of({fx_slot(fxrack::DELAY)}));
        std::vector<float> a = dry, b = dry, c = dry;
        rack_run(empty, a);
        rack_run(off, b);
        const size_t half = 4800 + 9600;   // past the sound, while the echo rings
        rack_run(mid, c, 0, half);
        mid.set(rack_of({dl}));
        rack_run(mid, c, half);
        const bool tailCut = std::memcmp(c.data() + 2 * half, dry.data() + 2 * half, (c.size() - 2 * half) * sizeof(float)) == 0;
        report(a == dry && b == dry && tailCut && !empty.active() && !off.active(), "bypass (empty, off, off mid-tail) is bit-exact");
    }
    {   // order: distortion then a low filter is not the filter then distortion; move() turns one into the other
        fxrack::SlotSettings d = fx_slot(fxrack::DISTORTION, 2), lp = fx_slot(fxrack::FILTER, 0);
        d.knob[0] = 255;
        lp.knob[0] = 60;
        fxrack::Rack x, y, z;
        x.set(rack_of({d, lp}));
        y.set(rack_of({lp, d}));
        z.set(rack_of({d, lp}));
        z.move(0, 1);
        z.set(rack_of({lp, d}));
        std::vector<float> a = dry, b = dry, c = dry;
        rack_run(x, a); rack_run(y, b); rack_run(z, c);
        report(a != b && b == c, "slots run in order 1 to 4, and a moved slot runs where it was moved");
    }
    {   // a silent slot sleeps, then wakes on sound
        fxrack::Rack r;
        r.set(rack_of({fx_slot(fxrack::CHORUS)}));
        std::vector<float> x = rack_signal(2.0);
        rack_run(r, x);
        const bool slept = r.asleep(0);
        const long runs = r.runs(0);
        std::vector<float> silence(2 * 48000, 0.f);
        rack_run(r, silence);
        const bool still = r.runs(0) == runs;
        std::vector<float> again = rack_signal(0.0);
        rack_run(r, again);
        report(slept && still && !r.asleep(0) && r.runs(0) > runs, fmt("a silent slot stops running (%ld blocks over 2.1 s) and wakes on sound", runs));
    }
    {   // settings files are untrusted
        fxrack::SlotSettings bad;
        bad.effect = 99; bad.mode = -4; bad.mix = 999; bad.knob = {-1, 300, 7, 9999};
        const fxrack::SlotSettings c = fxrack::clamped(bad);
        fxrack::SlotSettings dly;
        dly.effect = fxrack::DELAY; dly.knob[3] = 50;
        report(c.effect == fxrack::REVERB && c.mode == 0 && c.mix == 255 && c.knob[0] == 0 && c.knob[1] == 255 &&
               fxrack::clamped(dly).knob[3] == 12, "out-of-range settings are clamped");
    }
    {   // in the engine
        const std::string tmp = pt::ui::default_app_root() + "/SynthLab/rack-check";
        const std::vector<int> models = {8, 0};
        std::array<fxrack::Rack, 8> racks;
        fxrack::SlotSettings offRv = fx_slot(fxrack::REVERB);
        offRv.on = false;
        auto attach = [&](AudioEngine& e) { for (int t = 0; t < 8; ++t) e.setTrackRack(t, &racks[static_cast<size_t>(t)]); };
        const CoresRender plain = cores_render(models, 0, tmp + "0.wav");
        const CoresRender empty = cores_render(models, 0, tmp + "1.wav", attach);
        for (auto& r : racks) r.set(rack_of({offRv}));
        const CoresRender allOff = cores_render(models, 0, tmp + "2.wav", attach);
        racks[0].set(rack_of({fx_slot(fxrack::REVERB)}));
        const CoresRender verb = cores_render(models, 0, tmp + "3.wav", attach);
        std::array<fxrack::Rack, 8> fresh;   // no tail left from the render before
        fresh[0].set(rack_of({fx_slot(fxrack::REVERB)}));
        const CoresRender verbHelpers = cores_render(models, 2, tmp + "4.wav", [&](AudioEngine& e) {
            for (int t = 0; t < 8; ++t) e.setTrackRack(t, &fresh[static_cast<size_t>(t)]);
        });
        for (int i = 0; i < 5; ++i) std::remove((tmp + std::to_string(i) + ".wav").c_str());
        report(!plain.wav.empty() && plain.wav == empty.wav && plain.wav == allOff.wav,
               "a song through empty or all-off racks is the same file as without racks");
        report(!verb.wav.empty() && verb.wav != plain.wav && verb.wav == verbHelpers.wav,
               "a reverb rack on track 1 changes the song, and helper cores leave it bit-identical");
    }
    return ok;
}

// `synthlab --check`: a custom synth saved as .pti through the app's writer and loaded into B
// through the app's reader comes back the same. Exit code 0 = passed; the log says what differed.
// SoundFont modulators (tsf.h, TrackWerk): a made-up bank whose 1 kHz tone sits behind a low-pass shut at 19 Hz,
// which only a preset modulator (velocity -> cutoff, +12000 cents) opens, as MS Basic's pianos do. At full velocity
// it must play as loud as the same tone with no filter (within 1 dB); at velocity 1 it must stay shut (20 dB down).
// Before tsf read modulators, both were silent.
std::vector<uint8_t> tiny_sf2(bool shut) {
    std::vector<uint8_t> out;
    auto u16 = [](std::vector<uint8_t>& b, int v) { b.push_back(uint8_t(v)); b.push_back(uint8_t(v >> 8)); };
    auto u32 = [&](std::vector<uint8_t>& b, uint32_t v) { u16(b, int(v & 0xFFFF)); u16(b, int(v >> 16)); };
    auto name = [](std::vector<uint8_t>& b, const char* n) { for (int i = 0; i < 20; ++i) b.push_back(uint8_t(i < int(std::strlen(n)) ? n[i] : 0)); };
    auto chunk = [&](std::vector<uint8_t>& b, const char* id, const std::vector<uint8_t>& body) {
        b.insert(b.end(), id, id + 4); u32(b, uint32_t(body.size())); b.insert(b.end(), body.begin(), body.end());
    };
    auto list = [&](std::vector<uint8_t>& b, const char* type, const std::vector<uint8_t>& body) {
        std::vector<uint8_t> l(type, type + 4); l.insert(l.end(), body.begin(), body.end()); chunk(b, "LIST", l);
    };
    std::vector<uint8_t> info, sdta, smpl, pdta, phdr, pbag, pmod, pgen, inst, ibag, imod, igen, shdr;
    u16(info, 2); u16(info, 1);
    for (int i = 0; i < 480 + 46; ++i) u16(smpl, i < 480 ? int(std::lround(16000 * std::sin(i * 2 * 3.14159265358979 / 48))) & 0xFFFF : 0);
    name(phdr, "Shut"); u16(phdr, 0); u16(phdr, 0); u16(phdr, 0); u32(phdr, 0); u32(phdr, 0); u32(phdr, 0);
    name(phdr, "EOP"); u16(phdr, 0); u16(phdr, 0); u16(phdr, 1); u32(phdr, 0); u32(phdr, 0); u32(phdr, 0);
    u16(pbag, 0); u16(pbag, 0); u16(pbag, 1); u16(pbag, shut ? 1 : 0);
    if (shut) { u16(pmod, 2); u16(pmod, 8); u16(pmod, 12000); u16(pmod, 0); u16(pmod, 0); }   // velocity -> initialFilterFc
    for (int i = 0; i < 5; ++i) u16(pmod, 0);
    u16(pgen, 41); u16(pgen, 0); u16(pgen, 0); u16(pgen, 0);
    name(inst, "Tone"); u16(inst, 0); name(inst, "EOI"); u16(inst, 1);
    u16(ibag, 0); u16(ibag, 0); u16(ibag, shut ? 3 : 2); u16(ibag, 0);
    for (int i = 0; i < 5; ++i) u16(imod, 0);
    if (shut) { u16(igen, 8); u16(igen, 1500); }   // initialFilterFc: 19 Hz
    u16(igen, 54); u16(igen, 1);                   // sampleModes: loop
    u16(igen, 53); u16(igen, 0);                   // sampleID
    u16(igen, 0); u16(igen, 0);
    name(shdr, "Sine"); u32(shdr, 0); u32(shdr, 480); u32(shdr, 0); u32(shdr, 480); u32(shdr, 48000);
    shdr.push_back(60); shdr.push_back(0); u16(shdr, 0); u16(shdr, 1);
    name(shdr, "EOS"); for (int i = 0; i < 5; ++i) u32(shdr, 0); shdr.push_back(0); shdr.push_back(0); u16(shdr, 0); u16(shdr, 0);
    chunk(sdta, "smpl", smpl);
    chunk(pdta, "phdr", phdr); chunk(pdta, "pbag", pbag); chunk(pdta, "pmod", pmod); chunk(pdta, "pgen", pgen);
    chunk(pdta, "inst", inst); chunk(pdta, "ibag", ibag); chunk(pdta, "imod", imod); chunk(pdta, "igen", igen); chunk(pdta, "shdr", shdr);
    std::vector<uint8_t> body = {'s', 'f', 'b', 'k'}, i2;
    chunk(i2, "ifil", info);
    list(body, "INFO", i2); list(body, "sdta", sdta); list(body, "pdta", pdta);
    chunk(out, "RIFF", body);
    return out;
}

bool check_sf_modulators(std::FILE* f) {
    auto peak = [](bool shut, float vel) {
        const std::vector<uint8_t> bank = tiny_sf2(shut);
        tsf* h = tsf_load_memory(bank.data(), int(bank.size()));
        if (!h) return -1.0;
        tsf_set_output(h, TSF_MONO, 48000, 0.f);
        tsf_note_on(h, 0, 60, vel);
        std::vector<float> buf(9600);
        tsf_render_float(h, buf.data(), int(buf.size()), 0);
        tsf_close(h);
        double p = 0;
        for (size_t i = 4800; i < buf.size(); ++i) p = std::max(p, double(std::fabs(buf[i])));   // after the attack
        return p;
    };
    const double open = peak(false, 1.f), full = peak(true, 1.f), soft = peak(true, 1.f / 127.f);
    const double fullDb = 20 * std::log10(std::max(full, 1e-9) / std::max(open, 1e-9)), softDb = 20 * std::log10(std::max(soft, 1e-9) / std::max(open, 1e-9));
    const bool ok = open > 0.1 && std::fabs(fullDb) < 1.0 && softDb < -20.0;
    if (f) std::fprintf(f, "%s: SoundFont modulators (velocity opens a shut filter: full velocity %.1f dB, velocity 1 %.1f dB, against the open tone)\n",
                        ok ? "PASS" : "FAIL", fullDb, softDb);
    return ok;
}

// The built-in sounds' index (builtin_sounds.h) on made-up lines: the good ones kept with their values, every bad one
// skipped and reported (a missing preset, an unknown group, values out of range, a broken field); then the shipped
// indexes against the banks there are, which must read without one problem.
bool check_sound_index(std::FILE* f, const std::string& root) {
    const std::vector<pt::SfPreset> presets = {{0, 0, "Piano"}, {0, 73, "Flute"}, {128, 0, "Standard"}};
    const std::string text =
        "# comment\n"
        "tag | T1\n"
        "Winds | Flute | 0:73 | 100 128 200\n"           // good
        "Percussion | Kit | 128:0 | 128 128 128 # end\n" // good, with a comment after it
        "Synth & FX | All patches | all | 128 128 128\n" // good
        "Winds | Alto Sax | 0:65 | 128 128 128\n"        // the bank has no 0:65
        "Woodwinds | Flute | 0:73 | 128 128 128\n"       // no such group
        "Winds | Flute | 0:73 | 128 128 256\n"           // out of range
        "Winds | Flute | 0:73 | 128 128\n"               // two values
        "Winds | Flute | 0:999 | 128 128 128\n"          // preset past 127
        "Winds | Flute | -1:73 | 128 128 128\n"          // not a number
        "Winds | | 0:73 | 128 128 128\n"                 // no name
        "Winds | Flute | 0:73\n"                         // too few fields
        "Winds | Flute | 0:73 | 128 128 128 | 300\n";    // order past 255
    std::vector<lab::Sound> sounds;
    std::vector<std::string> problems;
    const std::string tag = lab::parse_sound_index(text, "t.sounds.txt", "t.sf2", presets, sounds, problems);
    bool ok = tag == "T1" && sounds.size() == 3 && problems.size() == 9 && sounds[0].group == 5 && sounds[0].name == "Flute" &&
              sounds[0].sfPreset == 73 && sounds[0].macro[0] == 100 && sounds[0].macro[2] == 200 && sounds[0].order == 73 &&
              sounds[1].order == 128 && sounds[2].all && sounds[2].order == 1000 &&
              problems[0].find("t.sounds.txt:6: preset 0:65 is not in t.sf2") == 0;
    if (f) {
        std::fprintf(f, "%s: sound index (%d kept, %d skipped)\n", ok ? "PASS" : "FAIL", static_cast<int>(sounds.size()),
                     static_cast<int>(problems.size()));
        for (const std::string& p : problems) std::fprintf(f, "      %s\n", p.c_str());
    }
    // The macros' mapping comes back from the values it writes (a loaded song shows its knobs where they were).
    bool back = true;
    for (int v = 0; v < 256; ++v) {
        const lab::SoundShape s = lab::shape_of(v, v, v);
        int m[3];
        lab::macros_of(s.filterType, s.filterCut, s.attack, s.release, m);
        const lab::SoundShape t = lab::shape_of(m[0], m[1], m[2]);
        back = back && std::strcmp(t.filterType, s.filterType) == 0 && t.filterCut == s.filterCut && t.attack == s.attack && t.release == s.release;
    }
    const lab::SoundShape mid = lab::shape_of(128, 128, 128);
    back = back && std::strcmp(mid.filterType, "off") == 0 && mid.attack == -1 && mid.release == -1;
    if (f) std::fprintf(f, "%s: sound macros (128 = as the bank plays it; every position read back from its values)\n", back ? "PASS" : "FAIL");
    // The shipped indexes, for the banks this computer has.
    const lab::SoundCatalog c = lab::scan_sounds(root + "/" + songcore::BUILTIN_SOUNDS_FOLDER);
    bool shipped = true;
    for (const std::string& p : c.problems) shipped = shipped && p.find(".sounds.txt:") == std::string::npos;
    if (f) {
        std::fprintf(f, "%s: built-in indexes (%d banks, %d sounds)\n", shipped ? "PASS" : "FAIL", static_cast<int>(c.banks.size()),
                     static_cast<int>(c.sounds.size()));
        for (const std::string& p : c.problems) std::fprintf(f, "      %s\n", p.c_str());
    }
    // Ordered by instrument: in every group, the same sound from every bank sits together (all the flutes, then the recorders).
    bool together = true;
    std::string apart;
    for (int g = 0; g < lab::kSoundGroups; ++g) {
        std::set<std::string> done;
        std::string last;
        for (const lab::ListedSound& l : lab::group_list(c, g)) {
            if (l.sound->name == last) continue;
            if (done.count(l.sound->name)) { together = false; apart = l.sound->name; }
            done.insert(last);
            last = l.sound->name;
        }
    }
    if (f) std::fprintf(f, "%s: built-in lists ordered by instrument (same sounds together%s%s)\n", together ? "PASS" : "FAIL",
                        apart.empty() ? "" : ", apart: ", apart.c_str());
    return ok && back && shipped && together;
}

// The /@sounds/ reference (specs/built-in-sounds.md, Saving): bank names that leave the folder refused; a .pti and a
// song keep naming the sound, not a path; a missing bank loads as MISSING SOUND; a present one plays its preset.
bool check_sound_ref(Lab& lab, std::FILE* f, const std::string& root) {
    using songcore::builtin_sound_name_ok;
    const bool names = builtin_sound_name_ok("GeneralUser-GS.sf2") && builtin_sound_name_ok("a b.SF3") &&
                       !builtin_sound_name_ok("../x.sf2") && !builtin_sound_name_ok("a/b.sf2") && !builtin_sound_name_ok("a\\b.sf2") &&
                       !builtin_sound_name_ok("C:x.sf2") && !builtin_sound_name_ok(".sf2") && !builtin_sound_name_ok("..x.sf2") &&
                       !builtin_sound_name_ok("x.wav") && !builtin_sound_name_ok("") && !builtin_sound_name_ok(std::string(200, 'a') + ".sf2") &&
                       songcore::builtin_sound_bank("/@sounds/../../secret.sf2").empty() &&
                       songcore::resolve_media_path("/@sounds/../x.sf2", "", root) == "/@sounds/../x.sf2" &&
                       songcore::resolve_media_path("/@sounds/x.sf2", lab.host->media_roots()) == songcore::resolve_case_insensitive(root + "/Sounds/Built-in/x.sf2");
    // A missing bank: picked, saved, loaded into A, and through a song.
    const int abc[3] = {40, 200, 90};
    lab.active = 1;
    lab.pick_sound("check-missing-bank.sf2", 0, 73, abc, "Flute");
    const std::string pti = root + "/SynthLab/check-sound.pti";
    bool missing = pt::ui::save_instrument_preset(*lab.host, *lab.fs, 1, pti) && lab.load_pti(0, pti);
    const Slot& a = lab.slot[0];
    const Instrument& ia = lab.project().instruments[0];
    missing = missing && a.isSound && a.missing && a.bank == "check-missing-bank.sf2" && a.sfPreset == 73 && a.macro[0] == 40 &&
              a.macro[1] == 200 && a.macro[2] == 90 && ia.soundfontPath && *ia.soundfontPath == "/@sounds/check-missing-bank.sf2" &&
              !lab.sound_loading(0);
    // A present bank (the first there is): its first preset round trips, still a reference, read through it.
    std::string present = "no bank in Sounds/Built-in, not tried";
    bool presentOk = true;
    if (!lab.sounds.banks.empty()) {
        const lab::SoundBank& b = lab.sounds.banks[0];
        const pt::SfPreset& p = b.presets.back();
        lab.active = 1;
        lab.pick_sound(b.file, p.bank, p.preset, abc, p.name);
        for (int i = 0; i < 3000 && lab.sound_loading(1); ++i) { lab.poll_sounds(); SDL_Delay(5); }
        const Uint32 ms = SDL_GetTicks() - lab.sfStart[1];
        presentOk = !lab.sound_loading(1) && pt::ui::save_instrument_preset(*lab.host, *lab.fs, 1, pti) && lab.load_pti(0, pti);
        for (int i = 0; i < 3000 && lab.sound_loading(0); ++i) { lab.poll_sounds(); SDL_Delay(5); }
        const Instrument& i0 = lab.project().instruments[0];
        presentOk = presentOk && lab.slot[0].isSound && !lab.slot[0].missing && i0.soundfontPath &&
                    *i0.soundfontPath == "/@sounds/" + b.file && i0.sfPreset == p.preset && lab.host->sf_preset_name(0) == p.name;
        present = fmt("%s %d:%d \"%s\" loaded in %u ms, read back as \"%s\"", b.file.c_str(), p.bank, p.preset, p.name.c_str(), ms,
                      lab.host->sf_preset_name(0).c_str());
    }
    // A song naming the missing bank: it keeps the reference, and the instrument shows MISSING SOUND.
    lab.active = 1;
    lab.pick_sound("check-missing-bank.sf2", 0, 73, abc, "Flute");
    const std::string song = songcore::serialize_project(lab.project());
    lab.host->load_project_blob(song, root + "/SynthLab/check-sound.twx", root + "/SynthLab");
    lab.read_slot(1);
    const Instrument& i1 = lab.project().instruments[1];
    const bool songOk = lab.slot[1].isSound && lab.slot[1].missing && i1.soundfontPath && *i1.soundfontPath == "/@sounds/check-missing-bank.sf2" &&
                        i1.sfPreset == 73 && lab.slot[1].macro[1] == 200;
    const bool ok = names && missing && presentOk && songOk;
    if (f) std::fprintf(f, "%s: built-in sound reference (names %d, missing bank via .pti %d, song %d; present bank %d: %s)\n",
                        ok ? "PASS" : "FAIL", names, missing, songOk, presentOk, present.c_str());
    return ok;
}

// Whether ImGui gets an event. With the accordion layout on and no text being typed, the keys are the
// instrument's: no key-down reaches ImGui, so Tab can't switch the Lab's tabs or move the focus, Esc and
// Enter can't close or press anything, and the held Shift, Ctrl and Alt (Sustain, Colour, Melody up) can't
// turn a click into Ctrl+click. Key-ups still go, without modifiers, so nothing ImGui saw stays held.
// (SDL keeps a held Alt from opening the window menu: SDL_HINT_WINDOWS_ENABLE_MENU_MNEMONICS is off.)
bool imgui_gets(SDL_Event& e, bool accordion, bool typing) {
    if ((e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) || !accordion || typing) return true;
    e.key.keysym.mod = KMOD_NONE;
    return e.type == SDL_KEYUP;
}

// `--check`: the accessible accordion (specs/accessible-accordion.md), without real keys. Function keys go
// through Lab::accordion_key as the board's keys would; the settings they save go to a check file.
bool check_accordion(Lab& lab, const std::string& root, std::FILE* f) {
    const lab::Settings savedSet = lab.set;
    const std::string savedPath = lab.settingsPath;
    const int savedRoot = lab.scaleRoot, savedScale = lab.scale, savedBpm = lab.seq.bpm;
    const std::string iniPath = root + "/SynthLab/check-accordion.ini";
    lab.settingsPath = iniPath;
    auto report = [&](const std::string& what, bool ok) {
        if (f) std::fprintf(f, "%s: accordion %s\n", ok ? "PASS" : "FAIL", what.c_str());
        return ok;
    };
    auto fresh = [&]() {
        lab.all_off();
        lab.set.layout = 1;
        lab.set.octave = 3;
        lab.set.accSplit = true;
        lab.set.accRightFollow = lab.set.accChords = lab.set.accLatch = lab.set.accColour = false;
        lab.set.accStrum = 0;
        lab.set.accChordOct = 0;
        lab.set.accMelodyOct = 4;
        lab.sustainHeld = lab.colourHeld = lab.melodyUp = false;
        lab.haveChord = false;
        lab.scaleRoot = 0;
        lab.scale = 0;
        lab.now = 1000;
        lab.useSet = false;
        lab.chordSet = lab::ChordSet{};
        lab.set.accChordSet.clear();
        lab.set.accPage = 0;
    };
    const std::string savedSetsDir = lab.setsDir;
    lab.setsDir = root + "/SynthLab/check-chord-sets";
    fresh();
    const std::vector<int>& major = Lab::scales()[0].steps;
    const int nScales = static_cast<int>(Lab::scales().size());
    // Buttons: col * 3 + row (row 0 bottom, 1 home, 2 top). Left c2 home = 4 (A), c3 home = 7 (S); right c5 home = 16 (G).
    const int kA = 4, kS = 7, kG = 16, kMel0 = 15;   // kMel0: the right index finger's bottom button (6), the melody's first

    // The grid, home / top / bottom rows, c2..c5.
    auto names = [&](int key, int scale, bool colour) {
        std::string s;
        for (int row : {1, 2, 0})
            for (int col = 0; col < 4; ++col)
                s += lab::chord_name(lab::grid_chord(Lab::chord_steps_of(scale), key, row, col, colour)) + " ";
        return s;
    };
    const std::string cMajor = names(0, 0, false), aMinor = names(9, 1, false);
    const lab::Chord g7 = lab::grid_chord(major, 0, 0, 2, false);
    bool ok = report("chord grid in C major (" + cMajor + ") and A minor (" + aMinor + ")",
                     cMajor == "C F G Am Dm Em B\xC2\xB0 Bb Cmaj7 Fmaj7 G7 Am7 " &&
                     aMinor == "Am Dm Em F B\xC2\xB0 C G E Am7 Dm7 Em7 Fmaj7 " &&
                     g7.root == 7 && g7.iv == std::vector<int>{0, 4, 7, 10} &&
                     names(0, 5, false) == cMajor && names(9, 7, false) == aMinor);   // pentatonic, blues: the parent's chords
    // The scales added later keep the old ones' places (saved settings); their chords are their parent's.
    const bool newScales = Lab::scales().size() == 14 && std::strcmp(Lab::scales()[8].name, "Chromatic") == 0 &&
                           std::strcmp(Lab::scales()[13].name, "Hirajoshi") == 0 && names(9, 9, false) == aMinor &&
                           names(0, 10, false) == cMajor && names(0, 11, false) == cMajor && names(9, 12, false) == aMinor &&
                           names(9, 13, false) == aMinor;
    ok = report("new scales (melodic minor, Phrygian dominant, whole tone, diminished, Hirajoshi) at the end, parent chords",
                newScales) && ok;

    // Every button lands in the scale (chords: in the chord scale; the borrowed 12th chord is out of it on purpose).
    bool inScale = true;
    for (int sc = 0; sc < nScales; ++sc)
        for (int key = 0; key < 12; ++key)
            for (int mode = 0; mode < 3; ++mode)
                for (int colour = 0; colour < 2; ++colour) {
                    lab.scale = sc;
                    lab.scaleRoot = key;
                    lab.set.accSplit = mode == 0;
                    lab.set.accChords = mode == 2;
                    lab.set.accColour = colour == 1;
                    const std::vector<int>& steps = Lab::scales()[static_cast<size_t>(sc)].steps;
                    const std::vector<int> parent = lab::chord_scale(Lab::chord_steps_of(sc));
                    auto has = [](const std::vector<int>& v, int pc) { return std::find(v.begin(), v.end(), (pc + 120) % 12) != v.end(); };
                    int playing = 0;
                    for (int k = 0; k < lab::kAccordionKeys; ++k) {
                        lab::Chord c;
                        if (lab.button_chord(k, &c, nullptr)) {
                            ++playing;
                            if (!c.borrowed) for (int i : c.iv) inScale = inScale && has(parent, c.root + i - key);
                        } else if (lab.button_note(k) >= 0) {
                            ++playing;
                            inScale = inScale && has(steps, lab.button_note(k) - key);
                        }
                    }
                    if (mode == 1)   // Both hands: every row's tonic on the right index column (6, G, T)
                        for (int r = 0; r < 3; ++r) inScale = inScale && lab.button_note(15 + r) == 12 * (lab.set.octave + 1 + r) + key;
                    inScale = inScale && playing == (mode == 2 ? 24 : 27);   // Both hands' chords: the right pinky is silent
                }
    fresh();
    ok = report("every Split and Both-hands button in the scale (27 buttons, 24 with Both hands' chords), Both hands' tonic on "
                "the right index", inScale) && ok;

    // Voice leading: consecutive chords move little, the bass is the root an octave below the voiced root.
    {
        static const int kOrder[][2] = {{1, 0}, {1, 3}, {1, 1}, {1, 2}, {1, 0}, {2, 0}, {0, 2}, {0, 0}, {2, 1}, {1, 3},
                                        {2, 3}, {2, 2}, {0, 1}, {0, 3}, {1, 2}, {1, 0}};
        std::vector<int> prev;
        int worst = 0;
        bool shapeOk = true;
        for (int scale : {0, 1})
            for (const auto& rc : kOrder) {
                const lab::Chord c = lab::grid_chord(Lab::scales()[static_cast<size_t>(scale)].steps, 0, rc[0], rc[1], false);
                std::vector<int> voiced;
                const std::vector<int> out = lab::voice_chord(c, prev, 43, &voiced);
                shapeOk = shapeOk && out.size() == voiced.size() + 1 && voiced.back() - voiced.front() < 12 &&
                          (out[0] + 120) % 12 == c.root && out[0] + 12 > voiced.front() - 1 && out[0] < voiced.front() &&
                          voiced.front() >= 43 && voiced.front() < 55;
                for (int a : voiced) {
                    int d = 99;
                    for (int b : prev) d = std::min(d, std::abs(a - b));
                    if (!prev.empty()) worst = std::max(worst, d);
                }
                prev = voiced;
            }
        ok = report(fmt("voice leading (largest move %d semitones)", worst), shapeOk && worst <= 4) && ok;
    }

    // Latch keeps a chord after its key; the next chord replaces it; Sustain holds notes; Stop clears everything.
    {
        fresh();
        lab.accordion_key(SDL_SCANCODE_Z, true);   // Latch on
        lab.key_down(SDL_SCANCODE_A, kA);          // C: bass C2, C3 E3 G3
        const int c = lab.sounding;
        lab.key_up(SDL_SCANCODE_A);
        const bool kept = lab.set.accLatch && c == 4 && lab.sounding == 4 && lab.refs[52] > 0 && lab.chordKey == kA;
        lab.key_down(SDL_SCANCODE_S, kS);          // F: voiced near C, E gone
        lab.key_up(SDL_SCANCODE_S);
        const bool next = lab.sounding == 4 && lab.refs[52] == 0 && lab.refs[53] > 0 && lab.chordKey == kS && lab.down.count(Lab::kLatch);
        lab.accordion_key(SDL_SCANCODE_Z, true);   // Latch off lets it go
        const bool off = lab.sounding == 0 && !lab.set.accLatch;
        lab.accordion_key(SDL_SCANCODE_LSHIFT, true);   // Sustain
        lab.key_down(SDL_SCANCODE_G, kG);
        lab.key_up(SDL_SCANCODE_G);
        const bool sus = lab.sounding == 1;
        lab.accordion_key(SDL_SCANCODE_LSHIFT, false);
        const bool susOff = lab.sounding == 0;
        lab.accordion_key(SDL_SCANCODE_Z, true);
        lab.set.accStrum = 2;
        lab.key_down(SDL_SCANCODE_A, kA);
        lab.key_up(SDL_SCANCODE_A);
        lab.key_down(SDL_SCANCODE_G, kG);   // a melody note held, an arpeggio latched
        lab.accordion_key(SDL_SCANCODE_ESCAPE, true);   // STOP, on the Esc thumb
        const bool stop = lab.sounding == 0 && lab.down.empty() && lab.pending.empty() && lab.arp.owner < 0 &&
                          lab.chordKey < 0 && lab.set.accLatch;
        lab.key_up(SDL_SCANCODE_G);
        ok = report(fmt("latch (kept %d, next %d, off %d), sustain (%d, %d), stop %d", kept, next, off, sus, susOff, stop),
                    kept && next && off && sus && susOff && stop) && ok;
    }

    // The hands are independent: a latched chord holding C4 and the melody's C4 are two copies (channels 1
    // and 2); letting go of the melody's stops only its own.
    {
        fresh();
        lab.set.accChordOct = 1;   // high: the chord voiced around C4 (bass C3, C4 E4 G4), the melody's first button C4
        lab.accordion_key(SDL_SCANCODE_Z, true);
        lab.key_down(SDL_SCANCODE_A, kA);
        lab.key_up(SDL_SCANCODE_A);
        const bool chordC = lab.refs[60] == 1 && lab.sounding == 4;
        lab.key_down(SDL_SCANCODE_6, kMel0);
        const bool both = lab.refs[60] == 1 && lab.refs[Lab::kMelody + 60] == 1 && lab.sounding == 5;
        lab.key_up(SDL_SCANCODE_6);
        const bool apart = lab.refs[Lab::kMelody + 60] == 0 && lab.refs[60] == 1 && lab.sounding == 4;
        ok = report(fmt("hands apart (chord C %d, both %d, melody stops alone %d)", chordC, both, apart), chordC && both && apart) && ok;
    }

    // Octaves. Split: the melody's (C / Space) leaves the chords alone, the chords' (Enter: low / middle /
    // high) leaves the melody alone. Both hands: one octave moves every button; each mode keeps its own.
    {
        fresh();
        auto chordNotes = [&](int key) {   // what a chord button sounds, from a fresh start
            lab.all_off();
            lab.key_down(SDL_SCANCODE_A, key);
            std::vector<int> v;
            for (int n = 0; n < Lab::kMelody; ++n) if (lab.refs[n]) v.push_back(n);
            lab.key_up(SDL_SCANCODE_A);
            return v;
        };
        auto melody = [&]() {
            std::vector<int> v;
            for (int k = 0; k < lab::kAccordionKeys; ++k) v.push_back(lab.button_note(k));
            return v;
        };
        auto moved = [](const std::vector<int>& a, const std::vector<int>& b, int by) {
            bool any = false;
            for (size_t i = 0; i < a.size(); ++i) {
                if ((a[i] < 0) != (b[i] < 0) || (a[i] >= 0 && b[i] != a[i] + by)) return false;
                any = any || a[i] >= 0;
            }
            return any;
        };
        const std::vector<int> c0 = chordNotes(kA), m0 = melody();
        lab.octave_step(1);   // what C / Space do
        const std::vector<int> c1 = chordNotes(kA), m1 = melody();
        bool splitOk = c0 == std::vector<int>{36, 48, 52, 55} && c1 == c0 && moved(m0, m1, 12) && lab.set.octave == 3;
        lab.octave_step(-1);
        lab.accordion_key(SDL_SCANCODE_5, true);   // chords: middle to high
        const std::vector<int> cHigh = chordNotes(kA);
        splitOk = splitOk && lab.set.accChordOct == 1 && cHigh == std::vector<int>{48, 60, 64, 67} && melody() == m0;
        lab.accordion_key(SDL_SCANCODE_5, true);   // high to low: the bass at C1, never lower
        const std::vector<int> cLow = chordNotes(kA);
        splitOk = splitOk && lab.set.accChordOct == -1 && cLow == std::vector<int>{24, 36, 40, 43} && melody() == m0;
        lab.accordion_key(SDL_SCANCODE_5, true);
        splitOk = splitOk && lab.set.accChordOct == 0 && lab.set.accSplit && lab.set.accPage == 0 &&
                  chordNotes(kA) == c0;   // 5 is no longer Split / Both; low back to middle plays middle again
        for (int o = 0; o < 10; ++o) lab.octave_step(1);   // held to the top: every melody note stays in range
        bool inRange = lab.set.accMelodyOct == lab::kMelodyOctMax;
        lab.melodyUp = true;
        for (int sc = 0; sc < static_cast<int>(Lab::scales().size()); ++sc)
            for (int key = 0; key < 12; ++key) {
                lab.scale = sc;
                lab.scaleRoot = key;
                for (int k = 0; k < lab::kAccordionKeys; ++k)
                    if (!lab.button_chord(k, nullptr, nullptr)) inRange = inRange && lab.button_note(k) >= 0 == (Lab::note_col(k) >= 4);
            }
        lab.melodyUp = false;
        lab.scale = lab.scaleRoot = 0;
        for (int o = 0; o < 10; ++o) lab.octave_step(-1);
        inRange = inRange && lab.set.accMelodyOct == lab::kMelodyOctMin && lab.button_note(kMel0) == 36;
        lab.set.accMelodyOct = 4;
        // Both hands: one keyboard, one octave; 5 does nothing; Split's octaves are kept.
        lab.set.accSplit = false;
        const std::vector<int> b0 = melody();
        lab.octave_step(1);
        const std::vector<int> b1 = melody();
        lab.set.accChords = true;
        const std::vector<int> bc1 = chordNotes(kA);
        lab.octave_step(-1);
        const std::vector<int> bc0 = chordNotes(kA);
        lab.accordion_key(SDL_SCANCODE_5, true);
        const bool bothOk = moved(b0, b1, 12) && bc0 == std::vector<int>{36, 48, 52, 55} &&
                            bc1 == std::vector<int>{48, 60, 64, 67} && lab.set.octave == 3 && lab.set.accChordOct == 0 &&
                            lab.set.accMelodyOct == 4;
        ok = report(fmt("octaves (Split hands apart %d, range %d, Both hands one %d)", splitOk, inRange, bothOk),
                    splitOk && inRange && bothOk) && ok;
    }

    // The right hand's Follow, chord-scale theory: over every grid chord in C major and A minor the right hand
    // is the key scale's own mode from the chord's root, in Scale's positions; Bb (borrowed) in C major is Bb
    // Ionian; major pentatonic over Dm is D minor pentatonic; the root within -6..+5 of the melody's C; with
    // no chord, Scale. Then every scale x key x page x chord x Colour: every chord tone is in the Follow scale;
    // C harmonic minor's G and G7 give G Phrygian dominant (F, never F#).
    {
        fresh();
        bool followOk = true;
        std::vector<int> scaleNotes;
        for (int k = 0; k < lab::kAccordionKeys; ++k) scaleNotes.push_back(lab.button_note(k));
        lab.set.accRightFollow = true;
        for (int k = 0; k < lab::kAccordionKeys; ++k) followOk = followOk && lab.button_note(k) == scaleNotes[static_cast<size_t>(k)];
        const std::vector<int> kMajor = {0, 2, 4, 5, 7, 9, 11}, kMinor = {0, 2, 3, 5, 7, 8, 10}, kMinPent = {0, 3, 5, 7, 10};
        int placed = 0, chords = 0;
        auto expect = [&](const lab::Chord& ch, const std::vector<int>& want) {
            lab.lastChord = ch;
            lab.haveChord = true;
            const int n = static_cast<int>(want.size()), c = lab.melody_c() + (lab.melodyUp ? 12 : 0);
            auto at = [&](int i) { return lab.button_note((5 + i % 5) * 3 + i / 5); };   // in fill order
            const int root = at(0);
            bool good = root >= 0 && (root - ch.root + 120) % 12 == 0;
            for (int i = 0; i < 15; ++i) good = good && at(i) == root + 12 * (i / n) + want[static_cast<size_t>(i % n)];
            if (root + 36 <= 127) {   // within reach of MIDI's top: beside the melody's C
                good = good && root - c >= -6 && root - c <= 5;
                ++placed;
            }
            return good;
        };
        for (int scale : {0, 1})
            for (int oct = lab::kMelodyOctMin; oct <= lab::kMelodyOctMax; ++oct)
                for (int up = 0; up < 2; ++up)
                    for (int row = 0; row < 3; ++row)
                        for (int col = 0; col < 4; ++col) {
                            if (row == 2 && col == 3) continue;   // the borrowed chord: below
                            lab.scale = scale;
                            lab.scaleRoot = scale == 0 ? 0 : 9;
                            lab.set.accMelodyOct = oct;
                            lab.melodyUp = up == 1;
                            const lab::Chord ch = lab::grid_chord(Lab::chord_steps_of(scale), lab.scaleRoot, row, col, false);
                            const std::vector<int>& s = scale == 0 ? kMajor : kMinor;
                            const int d = (ch.root - lab.scaleRoot + 12) % 12;
                            std::vector<int> mode;   // the key scale from the chord's root
                            for (int x : s) mode.push_back((x - d + 12) % 12);
                            std::sort(mode.begin(), mode.end());
                            followOk = followOk && expect(ch, mode);
                            ++chords;
                        }
        lab.melodyUp = false;
        lab.set.accMelodyOct = 4;
        lab.scale = 0;
        lab.scaleRoot = 0;
        followOk = followOk && expect(lab::grid_chord(Lab::chord_steps_of(0), 0, 2, 3, false), kMajor) &&   // Bb in C major: Bb major
                   lab.lastChord.root == 10;
        lab.scale = 5;   // major pentatonic over Dm: D minor pentatonic, the root on the first column of every row
        followOk = followOk && expect(lab::grid_chord(Lab::chord_steps_of(5), 0, 2, 0, false), kMinPent) &&
                   lab.button_note(15) % 12 == 2 && lab.button_note(16) % 12 == 2 && lab.button_note(17) % 12 == 2;
        lab.scale = 13;   // Hirajoshi over Fm: its minor shape from F
        followOk = followOk && expect(lab::grid_chord(Lab::chord_steps_of(13), 0, 1, 1, false), {0, 2, 3, 7, 8});
        lab.scale = 4;   // the user's case: C harmonic minor, G (home row) and G7 (bottom row): G Phrygian dominant
        const std::vector<int> kPhrygDom = {0, 1, 4, 5, 7, 8, 10};
        bool noFSharp = true;
        for (int row : {1, 0}) {
            followOk = followOk && expect(lab::grid_chord(Lab::chord_steps_of(4), 0, row, 2, false), kPhrygDom);
            for (int k = 15; k < 30; ++k) noFSharp = noFSharp && lab.button_note(k) % 12 != 6;
        }
        // Every chord tone in the Follow scale, for every scale, key, page, chord and Colour.
        int combos = 0, missing = 0;
        for (int sc = 0; sc < static_cast<int>(Lab::scales().size()); ++sc)
            for (int key = 0; key < 12; ++key)
                for (int page = 0; page < 2; ++page)
                    for (int row = 0; row < 3; ++row)
                        for (int col = 0; col < 4; ++col)
                            for (int colour = 0; colour < 2; ++colour) {
                                lab::Chord ch = lab::grid_chord(Lab::chord_steps_of(sc), key, row, col, false);
                                if (page) ch = lab::flip_quality(ch);
                                if (colour) lab::add_colour(ch);
                                const std::vector<int> m = lab::follow_scale(Lab::scales()[static_cast<size_t>(sc)].steps, key, ch);
                                for (int iv : ch.iv)
                                    if (std::find(m.begin(), m.end(), (iv % 12 + 12) % 12) == m.end()) {
                                        if (f && missing < 5)
                                            std::fprintf(f, "  missing: scale %d key %d page %d %s\n", sc, key, page + 1, lab::chord_name(ch).c_str());
                                        ++missing;
                                    }
                                ++combos;
                            }
        lab.melodyUp = false;
        ok = report(fmt("Follow: chord-scale theory (%d chords in C major and A minor, Bb, pentatonic over Dm, Hirajoshi, "
                        "harmonic minor's G7 without F# %d; %d beside the melody C; %d chords of every scale on both pages, "
                        "%d tones missing), Scale with no chord", chords, noFSharp, placed, combos, missing),
                    followOk && noFSharp && missing == 0) && ok;
    }

    // Strum: 30 ms between notes, low to high. Arp: one note at a time, a sixteenth at SEQ's BPM.
    {
        fresh();
        lab.set.accStrum = 1;
        lab.key_down(SDL_SCANCODE_A, kA);
        int s[5];
        s[0] = lab.refs[36] > 0 && lab.sounding == 1;
        lab.now = 1029; lab.tick(); s[1] = lab.sounding == 1;
        lab.now = 1030; lab.tick(); s[2] = lab.sounding == 2 && lab.refs[48] > 0;
        lab.now = 1095; lab.tick(); s[3] = lab.sounding == 4;
        lab.key_up(SDL_SCANCODE_A);
        lab.now = 2000;
        lab.key_down(SDL_SCANCODE_A, kA);
        lab.key_up(SDL_SCANCODE_A);   // let go before the strum ends: the rest never starts
        lab.now = 2100; lab.tick(); s[4] = lab.sounding == 0 && lab.pending.empty();
        const bool strumOk = s[0] && s[1] && s[2] && s[3] && s[4];
        lab.set.accStrum = 2;
        lab.seq.bpm = 120;   // 125 ms
        lab.now = 3000;
        lab.key_down(SDL_SCANCODE_A, kA);
        const std::vector<int> notes = lab.arp.notes;
        bool arpOk = notes == std::vector<int>{36, 48, 52, 55} && lab.sounding == 1 && lab.refs[36] > 0;
        lab.now = 3124; lab.tick(); arpOk = arpOk && lab.refs[36] > 0 && lab.sounding == 1;
        lab.now = 3125; lab.tick(); arpOk = arpOk && lab.refs[48] > 0 && lab.refs[36] == 0 && lab.sounding == 1;
        lab.now = 3250; lab.tick(); arpOk = arpOk && lab.refs[52] > 0;
        lab.now = 3375; lab.tick(); lab.now = 3500; lab.tick(); arpOk = arpOk && lab.refs[36] > 0;   // round again
        lab.key_up(SDL_SCANCODE_A);
        arpOk = arpOk && lab.sounding == 0 && lab.arp.owner < 0;
        lab.seq.bpm = 60;    // 250 ms
        lab.now = 5000;
        lab.key_down(SDL_SCANCODE_A, kA);
        lab.now = 5249; lab.tick(); arpOk = arpOk && lab.refs[36] > 0;
        lab.now = 5250; lab.tick(); arpOk = arpOk && lab.refs[48] > 0;
        lab.accordion_key(SDL_SCANCODE_Z, true);   // with Latch it keeps going after the key
        lab.key_up(SDL_SCANCODE_A);
        lab.now = 5500; lab.tick(); arpOk = arpOk && lab.refs[52] > 0 && lab.sounding == 1;
        ok = report(fmt("strum (%d %d %d %d %d) and arp with the tempo", s[0], s[1], s[2], s[3], s[4]), strumOk && arpOk) && ok;
    }

    // Colour: add9 on major and minor chords, sus4 on V and V7; held (Ctrl) or switched (Tab).
    {
        fresh();
        const std::string colour = names(0, 0, true);
        bool colourOk = colour == "Cadd9 Fadd9 Gsus4 Amadd9 Dmadd9 Esus4 B\xC2\xB0 Bbadd9 Cmaj9 Fmaj9 G7sus4 Am9 ";
        lab.accordion_key(SDL_SCANCODE_LCTRL, true);
        lab.key_down(SDL_SCANCODE_A, kA);
        colourOk = colourOk && lab.refs[50] > 0 && lab.sounding == 5;   // C D E G and the bass
        lab.key_up(SDL_SCANCODE_A);
        lab.accordion_key(SDL_SCANCODE_LCTRL, false);
        lab.key_down(SDL_SCANCODE_A, kA);
        colourOk = colourOk && lab.refs[50] == 0;
        lab.key_up(SDL_SCANCODE_A);
        lab.accordion_key(SDL_SCANCODE_TAB, true);
        lab.key_down(SDL_SCANCODE_A, kA);
        colourOk = colourOk && lab.set.accColour && lab.refs[50] > 0;
        lab.key_up(SDL_SCANCODE_A);
        ok = report("colour (" + colour + ")", colourOk) && ok;
    }

    // The keys are the instrument's: with the layout on and nothing typed, Tab, Esc and Enter never reach
    // ImGui (key-ups do, without modifiers); Enter does nothing; typing in a field still works.
    {
        auto key = [](Uint32 type, SDL_Scancode sc, SDL_Keycode kc, Uint16 mod) {
            SDL_Event e{};
            e.type = type;
            e.key.keysym.scancode = sc;
            e.key.keysym.sym = kc;
            e.key.keysym.mod = mod;
            return e;
        };
        SDL_Event tab = key(SDL_KEYDOWN, SDL_SCANCODE_TAB, SDLK_TAB, KMOD_LCTRL), esc = key(SDL_KEYDOWN, SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 0),
                  ret = key(SDL_KEYDOWN, SDL_SCANCODE_RETURN, SDLK_RETURN, 0), up = key(SDL_KEYUP, SDL_SCANCODE_TAB, SDLK_TAB, KMOD_LSHIFT),
                  typed = key(SDL_KEYDOWN, SDL_SCANCODE_TAB, SDLK_TAB, 0), piano = key(SDL_KEYDOWN, SDL_SCANCODE_TAB, SDLK_TAB, 0);
        fresh();
        const bool keysOk = !imgui_gets(tab, true, false) && !imgui_gets(esc, true, false) && !imgui_gets(ret, true, false) &&
                            imgui_gets(up, true, false) && up.key.keysym.mod == KMOD_NONE && imgui_gets(typed, true, true) &&
                            imgui_gets(piano, false, false) && lab.accordion_key(SDL_SCANCODE_RETURN, true) && lab.sounding == 0 &&
                            lab.accordion_key(SDL_SCANCODE_TAB, true) && lab.set.accColour;
        ok = report("keys stay with the instrument (Tab, Esc, Enter)", keysOk) && ok;
    }

    // Chord sets: every preset reads; a few resolve right in C major and A minor; the fill order (home row, top,
    // bottom); a blank button is silent; a user set's round trip and a bad file; a missing set is In key; Follow
    // over a set chord (D7 in C major: D major from D).
    {
        fresh();
        int unread = 0;
        for (const lab::ChordSet& p : lab::chord_presets()) {
            std::istringstream in(p.numerals);
            std::string tok;
            while (in >> tok) { lab::SetChord c; if (!lab::parse_numeral(tok, c)) ++unread; }
        }
        bool setsOk = lab::chord_presets().size() >= 50 && unread == 0;
        auto chords = [&](const std::string& id, int key, int scale) {
            lab.scaleRoot = key;
            lab.scale = scale;
            if (!lab.pick_set(id)) return std::string("missing");
            std::string out;
            for (int row : {1, 2, 0})
                for (int col = 0; col < 4; ++col) {
                    lab::Chord c;
                    lab.button_chord((col + 1) * 3 + row, &c, nullptr);
                    out += (c.iv.empty() ? std::string("-") : lab::chord_name(c)) + " ";
                }
            return out;
        };
        const std::string blank8 = "- - - - - - - - ";
        std::vector<std::string> got = {
            chords("preset:Axis (I-V-vi-IV)", 0, 0), chords("preset:12-bar blues (I7-IV7-V7)", 0, 0),
            chords("preset:ii-V-I (ii7-V7-Imaj7)", 0, 0), chords("preset:Hijaz (I-bII-iv-bvii)", 0, 0),
            chords("preset:Andalusian cadence (i-bVII-bVI-V)", 9, 1), chords("preset:Minor axis (i-bVI-bIII-bVII)", 9, 1),
            chords("preset:Jazz blues (I7-IV7-#iv\xC2\xB0" "7-vi7-ii7-V7)", 0, 0)};
        const std::vector<std::string> want = {
            "C G Am F " + blank8, "C7 F7 G7 - " + blank8, "Dm7 G7 Cmaj7 - " + blank8, "C Db Fm Bbm " + blank8,
            "Am G F E " + blank8, "Am F C G " + blank8, "C7 F7 F#\xC2\xB0" "7 Am7 Dm7 G7 - - - - - - "};
        for (size_t i = 0; i < want.size(); ++i) setsOk = setsOk && got[i] == want[i];
        // A blank button (the top row's first, with the axis) is silent; a set chord plays and is voice-led.
        chords("preset:Axis (I-V-vi-IV)", 0, 0);
        lab.key_down(Lab::kMouse, 5);
        const bool blankSilent = lab.sounding == 0 && !lab.haveChord;
        lab.key_up(Lab::kMouse);
        lab.key_down(Lab::kMouse, 7);   // home row, second finger: G
        const bool played = lab.sounding == 4 && lab.haveChord && lab::chord_name(lab.lastChord) == "G";
        lab.key_up(Lab::kMouse);
        lab.all_off();
        setsOk = setsOk && blankSilent && played;
        // A user set: saved, listed, read back the same; Follow over its D7.
        lab::ChordSet mine;
        mine.name = "Check set";
        mine.slots[0] = {2, lab::chord_type_of("7"), false};
        mine.slots[5] = {10, lab::chord_type_of("maj"), true};
        mine.slots[11] = {9, lab::chord_type_of("m7b5"), false};
        mine.slots[12] = {7, lab::chord_type_of("9"), false};    // page 2's first (home row, A)
        mine.slots[23] = {3, lab::chord_type_of("dim7"), true};  // page 2's last
        mine.slots[2] = {0, lab::kCustomType, false, {0, 3, 7, 11}};   // a chord built note by note: Cm(maj7)
        const std::string file = lab.save_set(mine);
        lab.scan_sets();
        bool listed = false;
        for (const Lab::UserSet& u : lab.userSets) listed = listed || (u.file == file && u.name == "Check set");
        bool same = file == "Check set.txt" && lab.useSet && lab.set.accChordSet == "user:Check set.txt" && lab.chordSet.name == "Check set" &&
                    lab.setProblems.empty();
        for (int k = 0; k < lab::kSetSlots; ++k)
            same = same && lab.chordSet.slots[k].root == mine.slots[k].root && lab.chordSet.slots[k].flat == mine.slots[k].flat &&
                   (mine.slots[k].root < 0 || (lab.chordSet.slots[k].type == mine.slots[k].type && lab.chordSet.slots[k].iv == mine.slots[k].iv));
        lab::Chord built;
        same = same && lab.button_chord(10, &built, nullptr) && lab::chord_name(built) == "Cm(maj7)";   // home row, third finger
        lab.set.accPage = 1;
        lab::Chord p2;
        same = same && lab.button_chord(4, &p2, nullptr) && lab::chord_name(p2) == "G9";
        lab.set.accPage = 0;
        lab.set.accRightFollow = true;
        lab.key_down(Lab::kMouse, 4);   // A: D7
        lab.key_up(Lab::kMouse);
        const bool follows = lab::chord_name(lab.lastChord) == "D7" && lab.button_note(15) == 62 && lab.button_note(18) == 64 &&
                             lab.button_note(21) == 66 && lab.button_note(16) == 62 + 9;   // the home row goes on: B
        lab.all_off();
        lab.set.accRightFollow = false;
        // A bad file: every bad line skipped with its reason, the good one kept.
        std::vector<std::string> problems;
        const lab::ChordSet bad = lab::parse_chord_set("name  Bad\x01 set\nchord 0 2 maj\nchord 3 12 maj\nchord 4 2 weird\nchord 5 2\n"
                                                       "chord 6 2 maj extra\nblah\nchord 2 7 7\n# a comment\nchord 3 -1 min\n"
                                                       "chord 7 0 custom:0,4,13\nchord 8 0 custom:4,7\nchord 9 0 custom\n"
                                                       "chord 10 0 custom:0,x\nchord 11 0 custom:0,7,4\n", &problems);
        bool badOk = problems.size() == 12 && bad.name == "Bad set" && bad.slots[1].root == 7 && bad.slots[1].type == lab::chord_type_of("7");
        for (int k = 0; k < lab::kSetSlots; ++k) badOk = badOk && (k == 1 || bad.slots[k].root < 0);
        {
            std::ofstream out(lab.set_path("Bad.txt"), std::ios::trunc);
            out << "chord 1 0 maj\nchord 25 0 maj\n";
        }
        badOk = badOk && lab.pick_set("user:Bad.txt") && lab.setProblems.size() == 1 && lab.chordSet.name == "Bad" &&
                !lab.pick_set("user:Gone.txt") && !lab.useSet && lab.set.accChordSet.empty() && !lab.pick_set("user:../synthlab.ini") &&
                !lab.pick_set("preset:No such preset");
        {   // the setting: kept, and a bad value is In key
            lab::Settings a, b, c;
            a.accChordSet = "user:Check set.txt";
            badOk = badOk && lab::save_settings(iniPath, a) && lab::load_settings(iniPath, b) && b.accChordSet == a.accChordSet;
            std::ofstream junk(iniPath, std::ios::trunc);
            junk << "chord_set ../../windows\n";
            junk.close();
            badOk = badOk && lab::load_settings(iniPath, c) && c.accChordSet.empty();
        }
        std::error_code ec;
        std::filesystem::remove_all(std::filesystem::path(widen(lab.setsDir)), ec);   // the check's own folder
        ok = report(fmt("chord sets (%d presets, %d numerals unread; resolve %d, blank silent %d, plays %d, user set %d%d, "
                        "Follow over D7 %d, bad file %d)", static_cast<int>(lab::chord_presets().size()), unread,
                        setsOk && blankSilent && played, blankSilent, played, listed, same, follows, badOk),
                    setsOk && listed && same && follows && badOk) && ok;
        fresh();
    }

    // Chord pages: Enter turns page 2 (the grid's chords with the opposite quality, Colour on top) and back; the
    // page is saved; the map's HANDS button switches Split and Both hands.
    {
        fresh();
        auto page = [&](int key, int scale) {
            lab.scaleRoot = key;
            lab.scale = scale;
            std::string out;
            for (int row : {1, 2, 0})
                for (int col = 0; col < 4; ++col) {
                    lab::Chord c;
                    lab.button_chord((col + 1) * 3 + row, &c, nullptr);
                    out += lab::chord_name(c) + " ";
                }
            return out;
        };
        const std::string major1 = page(0, 0);
        const bool entered = lab.accordion_key(SDL_SCANCODE_RETURN, true) && lab.set.accPage == 1;
        const std::string major2 = page(0, 0), minor2 = page(9, 1);
        lab.set.accColour = true;
        const std::string colour2 = page(0, 0);
        lab.set.accColour = false;
        lab::Settings saved;
        const bool kept = lab::load_settings(iniPath, saved) && saved.accPage == 1;
        lab.accordion_key(SDL_SCANCODE_RETURN, true);
        const bool back = lab.set.accPage == 0 && page(0, 0) == major1;
        lab.key_down(Lab::kMouse, 4);   // page 1 plays C, and the page turned while it is held leaves it sounding
        lab.accordion_key(SDL_SCANCODE_RETURN, true);
        const bool held = lab.sounding == 4;
        lab.key_up(Lab::kMouse);
        lab.key_down(Lab::kMouse, 4);   // page 2's C minor
        const bool plays = lab::chord_name(lab.lastChord) == "Cm" && lab.sounding == 4;
        lab.key_up(Lab::kMouse);
        lab.all_off();
        lab.set.accPage = 0;
        const bool split0 = lab.set.accSplit;
        lab.toggle_split();
        const bool split1 = lab.set.accSplit;
        lab.toggle_split();
        const bool hands = split0 && !split1 && lab.set.accSplit;
        const bool pageOk = major1 == "C F G Am Dm Em B\xC2\xB0 Bb Cmaj7 Fmaj7 G7 Am7 " &&
                            major2 == "Cm Fm Gm A D E B Bbm C7 F7 Gm7 A7 " &&
                            minor2 == "A D E Fm B Cm Gm Em A7 D7 E7 F7 " &&
                            colour2 == "Cmadd9 Fmadd9 Gmadd9 Aadd9 Dadd9 Eadd9 Badd9 Bbmadd9 C7sus4 F7sus4 Gm7 A7sus4 ";
        if (f && !pageOk) std::fprintf(f, "  page 1 [%s] page 2 [%s] minor [%s] colour [%s]\n", major1.c_str(), major2.c_str(),
                                       minor2.c_str(), colour2.c_str());
        ok = report(fmt("chord pages (grid page 2 %d, Enter %d %d, saved %d, held across %d, plays %d, HANDS %d)", pageOk, entered,
                        back, kept, held, plays, hands),
                    pageOk && entered && back && kept && held && plays && hands) && ok;
    }

    // The settings round trip, and bad values left at their defaults or clamped.
    {
        lab::Settings a;
        a.accSplit = false;
        a.accRightFollow = a.accChords = a.accLatch = a.accColour = true;
        a.accStrum = 2;
        a.scaleRoot = 11;
        a.scale = 7;
        a.octave = 5;
        a.accChordOct = -1;
        a.accMelodyOct = 5;
        lab::Settings b;
        bool setOk = lab::save_settings(iniPath, a) && lab::load_settings(iniPath, b) && !b.accSplit && b.accRightFollow &&
                     b.accChords && b.accLatch && b.accColour && b.accStrum == 2 && b.scaleRoot == 11 && b.scale == 7 && b.octave == 5 &&
                     b.accChordOct == -1 && b.accMelodyOct == 5;
        {
            std::ofstream bad(iniPath, std::ios::trunc);
            bad << "accordion 7 -1 1 x 1 1\nscale 99 -4\noctave 50\n";
        }
        lab::Settings c;
        setOk = setOk && lab::load_settings(iniPath, c) && c.accSplit && !c.accRightFollow && c.accChords && !c.accLatch &&
                !c.accColour && c.accStrum == 0 && c.scaleRoot == 11 && c.scale == 0 && c.octave == 6;
        {
            std::ofstream bad(iniPath, std::ios::trunc);
            bad << "accordion 1 0 0 1 1 9\naccordion_octaves 7 9\n";
        }
        lab::Settings d;
        setOk = setOk && lab::load_settings(iniPath, d) && d.accLatch && d.accColour && d.accStrum == 0 && d.accChordOct == 0 &&
                d.accMelodyOct == 4;
        {
            std::ofstream bad(iniPath, std::ios::trunc);
            bad << "accordion_octaves -1 1\n";
        }
        lab::Settings e;
        setOk = setOk && lab::load_settings(iniPath, e) && e.accChordOct == -1 && e.accMelodyOct == 4;
        {   // a file saved with the right hand's old Strum on: it loads as Follow
            std::ofstream old(iniPath, std::ios::trunc);
            old << "accordion 1 1 0 0 0 0\n";
        }
        lab::Settings g;
        setOk = setOk && lab::load_settings(iniPath, g) && g.accSplit && g.accRightFollow;
        ok = report(fmt("settings round trip and bad values (b %d%d%d%d%d %d %d %d %d, c %d%d%d%d%d %d %d %d %d)", b.accSplit, b.accRightFollow,
                        b.accChords, b.accLatch, b.accColour, b.accStrum, b.scaleRoot, b.scale, b.octave, c.accSplit, c.accRightFollow,
                        c.accChords, c.accLatch, c.accColour, c.accStrum, c.scaleRoot, c.scale, c.octave), setOk) && ok;
    }

    lab.all_off();
    lab.set = savedSet;
    lab.settingsPath = savedPath;
    lab.setsDir = savedSetsDir;
    lab.pick_set(lab.set.accChordSet);
    lab.scaleRoot = savedRoot;
    lab.scale = savedScale;
    lab.seq.bpm = savedBpm;
    lab.sustainHeld = lab.colourHeld = lab.melodyUp = lab.haveChord = false;
    lab.now = 0;
    return ok;
}

int run_check(Lab& lab, const std::string& root) {
    const std::string path = root + "/SynthLab/check.pti";
    lab.active = 0;
    lab.pick_model(8, 1);
    Slot& a = lab.slot[0];
    a.custom = true;
    a.macro[0] = 40; a.macro[1] = 200; a.macro[2] = 90;
    a.params[0] = 33;
    if (!lab.apply_slot(0)) return 2;
    lab.ins().filterType = "lp";
    lab.ins().filterCut = 0x70;
    if (!pt::ui::save_instrument_preset(*lab.host, *lab.fs, 0, path)) return 3;
    if (!lab.host->load_instrument_preset(1, path)) return 4;
    lab.read_slot(1);
    const Slot& b = lab.slot[1];
    const Instrument& ib = lab.project().instruments[1];
    std::FILE* f = std::fopen((root + "/SynthLab/check.txt").c_str(), "w");
    const bool same = b.isSynth && b.model == 8 && b.custom && b.macro[0] == 40 && b.macro[1] == 200 &&
                      b.macro[2] == 90 && b.params[0] == 33 && ib.filterType == "lp" && ib.filterCut == 0x70;
    if (f) {
        std::fprintf(f, "%s: model %d custom %d macros %d %d %d param0 %d filter %s %02X\n", same ? "PASS" : "FAIL",
                     b.model, b.custom, b.macro[0], b.macro[1], b.macro[2], b.params[0], ib.filterType.c_str(), ib.filterCut);
    }
    // The MIDI reader on a tiny file: tempo, a program, a note and its end by running status.
    const std::vector<uint8_t> smf = {'M','T','h','d',0,0,0,6, 0,0, 0,1, 0,96,
        'M','T','r','k',0,0,0,19, 0,0xFF,0x51,3,0x07,0xA1,0x20, 0,0xC0,5, 0,0x90,60,100, 96,60,0, 0,0xFF,0x2F,0};
    lab::MidiFile mf;
    const bool midiOk = lab::parse_midi(smf, mf) && mf.events.size() == 3 && mf.parts.size() == 1 &&
                        mf.parts[0].program == 5 && mf.parts[0].notes == 1 && std::fabs(mf.length - 0.5) < 1e-9;
    if (f) std::fprintf(f, "%s: MIDI reader (%d events, length %.3f)\n", midiOk ? "PASS" : "FAIL",
                        static_cast<int>(mf.events.size()), mf.length);
    // Purpose groups (studio/synth_groups.h): 29 EXTRA SYNTHS, every other synth with a label, and an extra still plays.
    int extras = 0, unlabeled = 0;
    for (int i = 0; i < studio::model_count() + studio::folder_built_count(); ++i) {
        const int m = i < studio::model_count() ? i : studio::folder_built_model(i - studio::model_count());
        extras += studio::synth_is_extra(m);
        unlabeled += studio::synth_label(m) == nullptr;
    }
    bool groupsOk = extras == 29 && unlabeled == 0;
    {
        studio::Synth x;   // P DX BANK A, an extra: a song made with it plays
        const int code = studio::preset_code(2, 0);
        x.start(code);
        x.update(code, studio::default_synth_params());
        float peak = 0.f;
        for (int i = 0; i < 4800; ++i) peak = std::max(peak, std::fabs(x.next(220.f, 48000.f)));
        groupsOk = groupsOk && peak > 0.f && std::isfinite(peak);
    }
    if (f) std::fprintf(f, "%s: synth groups (%d extras, %d without a label)\n", groupsOk ? "PASS" : "FAIL", extras, unlabeled);

    // Live notes on a synth that holds its note (VIRTUAL ANALOG): a let-go key ends it, a picked
    // chord plays all its notes, STOP silences HOLD.
    auto settle = [&](int ms) {
        for (int i = 0; i < ms / 10; ++i) { lab.host->set_midi_in_play(0, 0, 8); lab.host->poll(); SDL_Delay(10); }
        return lab.engine->getActiveVoiceCount();
    };
    // In sound time, not wall time: the disk driver of a silent check runs faster than real time.
    auto settle_audio = [&](int ms) {
        const int64_t until = lab.engine->getCurrentFrame() + int64_t(ms) * 48;
        for (int i = 0; i < 20000 && lab.engine->getCurrentFrame() < until; ++i) { lab.host->set_midi_in_play(0, 0, 8); lab.host->poll(); SDL_Delay(1); }
        return lab.engine->getActiveVoiceCount();
    };
    const int liveLayout = lab.set.layout;
    lab.set.layout = 0;   // the piano, whatever layout the owner last used
    lab.active = 0;
    lab.pick_model(8, 0);
    lab.ins().modSlots = std::vector<songcore::ModSlot>(4);   // no envelope: the case that used to ring for ever
    lab.host->push_instrument(0);
    settle(100);
    lab.key_down(1, 12);
    const int onCount = settle(300);
    lab.key_up(1);
    const int offCount = settle_audio(400);   // in sound time: a slow moment must not count
    lab.picked.fill(false);
    lab.picked[12] = lab.picked[16] = lab.picked[19] = true;
    lab.chord_down(2);
    const int chordCount = settle(300);
    lab.key_up(2);
    lab.hold = true;
    lab.key_down(3, 12);
    lab.key_up(3);
    const int heldCount = settle(300);
    lab.panic();
    const int stopCount = settle_audio(400);
    const bool liveOk = onCount == 1 && offCount == 0 && chordCount == 3 && heldCount == 1 && stopCount == 0;
    if (f) {
        std::fprintf(f, "%s: live notes (key %d, released %d, chord %d, held %d, after STOP %d)\n", liveOk ? "PASS" : "FAIL",
                     onCount, offCount, chordCount, heldCount, stopCount);
    }

    // Voice cap: a 12-note chord sounds only TrackWerk's 8; a key pressed on top is not played.
    lab.hold = false;
    lab.set.device = 0;
    lab.apply_cores();
    lab.picked.fill(false);
    for (int k = 0; k < 12; ++k) lab.picked[static_cast<size_t>(k * 2)] = true;
    lab.chord_down(4);
    lab.key_down(5, 30);
    const int capNotes = lab.sounding.load(), capVoices = settle(300);
    lab.panic();
    settle(300);
    const bool capOk = capNotes == lab::kAppVoices && capVoices <= lab::kAppVoices && lab.sounding.load() == 0;
    if (f) std::fprintf(f, "%s: voice cap (notes %d, engine voices %d, limit %d)\n", capOk ? "PASS" : "FAIL", capNotes, capVoices,
                        lab::kAppVoices);
    // Release tails count too: twelve quick notes with a long volume release (each rings on after its key is up)
    // never sound more than TrackWerk's 8 voices at once, as on its 8 tracks.
    lab.pick_model(8, 0);
    {
        songcore::ModSlot env;
        env.type = songcore::ModType::ADSR;
        env.dest = songcore::ModDest::VOLUME;
        env.sustain = 0xFF;
        env.release = 0xFF;
        lab.ins().modSlots = std::vector<songcore::ModSlot>(4);
        lab.ins().modSlots[0] = env;
        lab.host->push_instrument(0);
    }
    settle(100);
    int ringMax = 0;
    for (int k = 0; k < 12; ++k) {
        lab.key_down(9, k * 2);
        ringMax = std::max(ringMax, settle_audio(40));
        lab.key_up(9);
        ringMax = std::max(ringMax, settle_audio(40));
    }
    lab.panic();
    lab.ins().modSlots = std::vector<songcore::ModSlot>(4);
    lab.host->push_instrument(0);
    settle(300);
    const bool ringCapOk = ringMax <= lab::kAppVoices;
    if (f) std::fprintf(f, "%s: release-tail voice cap (12 quick notes, long release: at most %d engine voices, limit %d)\n",
                        ringCapOk ? "PASS" : "FAIL", ringMax, lab::kAppVoices);

    // The note-off through the engine: a SID with its Release set keeps ringing after its key is let go, then
    // its voice is freed once it has fallen silent.
    lab.pick_model(studio::kSidChipModel, 0);
    lab.slot[0].params[static_cast<size_t>(studio::kHiddenSlot0 + 4)] = (9 * 256 + 128) / 16;   // Release 750 ms
    lab.apply_slot(0);
    settle(100);
    lab.key_down(6, 24);
    const int heldVoices = settle(300);
    lab.key_up(6);
    const int ringVoices = settle_audio(100), freedVoices = settle_audio(3500);
    const bool releaseOk = ringVoices >= 1 && freedVoices == 0;
    lab.panic();
    lab.slot[0].params = studio::default_synth_params();
    lab.pick_model(8, 0);
    settle(100);
    if (f) std::fprintf(f, "%s: synth note-off (SID release: %d voice held, %d ringing after the key, %d after 3.6 s of sound)\n",
                        releaseOk ? "PASS" : "FAIL", heldVoices, ringVoices, freedVoices);

    // A held note whose VOL envelope has ended at full AMT is silent for good: its voice stops rendering
    // (ROADMAP Optimisation 15), while the key is still down. At AMT 50 % it keeps playing, which also shows
    // notes sound here. (AHD times are tempo tics, so how long the full one sounds first depends on the tempo.)
    auto held_after_env = [&](int amount) {
        songcore::ModSlot env;
        env.type = songcore::ModType::AHD;
        env.dest = songcore::ModDest::VOLUME;
        env.amount = amount;
        env.decay = 0x60;
        lab.ins().modSlots = std::vector<songcore::ModSlot>(4);
        lab.ins().modSlots[0] = env;
        lab.host->push_instrument(0);
        settle(100);
        lab.key_down(9, 12);
        int during = 0;   // the most voices in the first 100 ms: the note-on can take a few blocks to land
        for (int k = 0; k < 4; ++k) during = std::max(during, settle_audio(25));
        const int after = settle_audio(2500);
        lab.key_up(9);
        lab.panic();
        settle(200);
        return std::make_pair(during, after);
    };
    lab.pick_model(8, 0);
    lab.panic();
    settle(300);
    const auto envFull = held_after_env(0xFF), envHalf = held_after_env(0x80);
    lab.ins().modSlots = std::vector<songcore::ModSlot>(4);
    lab.host->push_instrument(0);
    settle(200);
    lab.set.layout = liveLayout;   // the piano until here: an accordion button may be a blank chord-set slot
    const bool envStopOk = envFull.second == 0 && envHalf.first >= 1 && envHalf.second >= 1;
    if (f) std::fprintf(f, "%s: ended VOL envelope frees a held voice (full AMT: %d then %d; half AMT: %d then %d)\n",
                        envStopOk ? "PASS" : "FAIL", envFull.first, envFull.second, envHalf.first, envHalf.second);


    // Voice pictures: a three-note chord on GRAVITY BOUNCE publishes three balls from the engine, each dropped
    // from its height and striking bells as it bounces; a granular cloud publishes its live grains.
    auto read_voices = [&](int model, int kind, studio::SynthVisual* out) {
        int count = 0;
        for (int v = 0; v < MAX_VOICES; ++v) {
            studio::SynthVisual sv;
            uint32_t seen = 0;
            if (lab.engine->readStudioVisual(v, sv, seen) && sv.model == model && sv.kind == kind &&
                lab.engine->getCurrentFrame() - sv.frame < 4800 && count < 8)
                out[count++] = sv;
        }
        return count;
    };
    lab.pick_model(studio::kGravityFirstModel, 0);
    settle(100);
    lab.picked.fill(false);
    lab.picked[12] = lab.picked[16] = lab.picked[19] = true;
    lab.chord_down(7);
    settle_audio(30);
    studio::SynthVisual first[8], later[8];
    const int balls = read_voices(studio::kGravityFirstModel, studio::SynthVisual::BOUNCE, first);
    settle_audio(800);
    const int ballsLater = read_voices(studio::kGravityFirstModel, studio::SynthVisual::BOUNCE, later);
    bool fell = balls == 3, struckAll = ballsLater == 3;
    // In sound time the first look may land after a bounce, so: on the floor or above, never over the drop height,
    // and more strikes later than at the first look (the same voice slots, by `voice`).
    for (int i = 0; i < balls; ++i) fell = fell && first[i].events >= 1 && first[i].v[0] >= 0.f && first[i].v[0] <= 1.01f;
    for (int i = 0; i < ballsLater; ++i) {
        bool more = false;
        for (int j = 0; j < balls; ++j) more = more || (first[j].voice == later[i].voice && later[i].events > first[j].events);
        struckAll = struckAll && more && later[i].v[0] >= 0.f && later[i].v[0] <= 1.01f;
    }
    lab.key_up(7);
    lab.panic();
    int grainVoices = 0, liveGrains = 0;
    for (int m = 0; m < studio::model_count(); ++m)
        if (std::strcmp(studio::model_name(m), "G TAPE CLOUD") == 0) {
            lab.pick_model(m, 0);
            settle(100);
            lab.key_down(8, 24);
            settle_audio(300);
            studio::SynthVisual g[8];
            grainVoices = read_voices(m, studio::SynthVisual::GRAINS, g);
            for (int k = 0; grainVoices && k < 16; ++k) liveGrains += g[0].v[3 * k + 2] > 0.f;
            lab.key_up(8);
            lab.panic();
        }
    lab.pick_model(8, 0);
    settle(100);
    const bool picturesOk = fell && struckAll && grainVoices == 1 && liveGrains > 0;
    if (f) std::fprintf(f, "%s: voice pictures (GRAVITY BOUNCE: %d balls dropped, %d still bouncing with strikes; G TAPE CLOUD: %d voice, %d grains)\n",
                        picturesOk ? "PASS" : "FAIL", balls, ballsLater, grainVoices, liveGrains);

    // The SEQ tab: the one-bar chords starter at 120 BPM (2 s) plays through the player, goes round exactly at its
    // length, and Stop ends it.
    lab.pick_model(8, 0);
    settle(100);
    lab.seq.steps = 16;
    lab.seq.bpm = 120;
    lab.seq.low = 48;
    lab.seq_starter(2);   // held chords: something always sounds
    const int seqNotes = static_cast<int>(lab.seq.notes.size());
    lab.seq_play();
    const int seqVoices = settle_audio(300);
    settle_audio(2200);   // past the loop's end
    const int seqPos = lab.player.posFrames.load();
    const bool seqRound = lab.player.playing && seqPos < 2 * lab.audio->sampleRate();   // went round at 2 s, not after the tails
    lab.seq_stop();
    const int seqAfter = settle_audio(400);
    lab.seq.notes.clear();
    const bool seqOk = seqNotes == 6 && seqVoices >= 1 && seqRound && seqAfter == 0;
    if (f) std::fprintf(f, "%s: SEQ loop (%d notes, %d sounding, looped back to %.2f s, %d after Stop)\n", seqOk ? "PASS" : "FAIL",
                        seqNotes, seqVoices, static_cast<double>(seqPos) / lab.audio->sampleRate(), seqAfter);

    // Layouts: the split keyboard is the gaming layer's plain keys (4 = first button; Z and held Shift play nothing); the default plays C on Z.
    lab::Settings ls;
    ls.layout = 1;
    const bool splitOk = lab::piano_key_for(ls, SDL_SCANCODE_Z) == -1 && lab::piano_key_for(ls, SDL_SCANCODE_LSHIFT) == -1 &&
                         lab::piano_key_for(ls, SDL_SCANCODE_4) == 3 && lab::piano_key_for(ls, SDL_SCANCODE_A) == 4 &&
                         lab::piano_key_for(ls, SDL_SCANCODE_I) == 29 && lab::piano_key_for(ls, SDL_SCANCODE_P) == 27 &&
                         lab::piano_key_for(ls, SDL_SCANCODE_K) == 25 && ls.keys().octaveUp == SDL_SCANCODE_SPACE;
    ls.layout = 0;
    // Mute and solo: a mute leaves its channel out; any solo plays only the soloed channels.
    lab.player.muteMask = 1 << 2;
    bool muteOk = !(lab.player.audible() & (1 << 2)) && (lab.player.audible() & (1 << 3));
    lab.player.soloMask = 1 << 2;
    muteOk = muteOk && lab.player.audible() == (1 << 2);
    lab.player.muteMask = 0;
    lab.player.soloMask = 0;
    if (f) std::fprintf(f, "%s: mute and solo\n", muteOk ? "PASS" : "FAIL");
    // The mixer: the main gain scales what TrackWerk played, across chunks, and glides to a new value.
    {
        Player& pl = lab.player;
        lab.audio->set_external_audio(nullptr, nullptr);
        std::vector<float> buf(2 * 1200, 1.f);
        const float savedOut = pl.outGain.load();   // the owner's Output setting; put back after
        pl.outGain = 1.f;
        pl.gOut = 1.f;
        pl.mainGain = .5f;
        pl.gMain = .5f;
        pl.render(buf.data(), 1200, 48000);
        bool mixOk = std::all_of(buf.begin(), buf.end(), [](float v) { return std::fabs(v - .5f) < 1e-6f; });
        std::fill(buf.begin(), buf.end(), 1.f);
        pl.mainGain = 0.f;
        pl.render(buf.data(), 1200, 48000);
        mixOk = mixOk && buf[0] > .49f && buf[0] < .5f && std::fabs(buf.back()) < 1e-4f;
        // Output: boosts the whole sound, and holds it inside full scale.
        std::fill(buf.begin(), buf.end(), .25f);
        pl.mainGain = 1.f;
        pl.gMain = 1.f;
        pl.outGain = 2.f;
        pl.gOut = 2.f;
        pl.clipped = false;
        pl.render(buf.data(), 1200, 48000);
        mixOk = mixOk && std::fabs(buf[0] - .5f) < 1e-6f && !pl.clipped.load();
        std::fill(buf.begin(), buf.end(), .75f);
        pl.render(buf.data(), 1200, 48000);
        mixOk = mixOk && buf.back() == 1.f && pl.clipped.load();
        pl.outGain = savedOut;
        pl.gOut = savedOut;
        pl.clipped = false;
        lab.audio->set_external_audio(&Player::hook, &pl);
        muteOk = muteOk && mixOk;
        if (f) std::fprintf(f, "%s: main and other parts faders, output boost\n", mixOk ? "PASS" : "FAIL");
    }
    // The main part's sustain pedal: a note let go under the pedal sounds on until the pedal comes up.
    {
        Player& pl = lab.player;
        lab.audio->set_external_audio(nullptr, nullptr);   // dispatch by hand, off the audio thread
        pl.mainChannel = 0;
        pl.lastAudible = 0xFFFF;
        pl.dispatch({0, 0xB0, 64, 127});
        pl.dispatch({0, 0x90, 60, 100});
        pl.dispatch({0, 0x80, 60, 0});
        const bool heldOn = pl.mainOn[60];
        pl.dispatch({0, 0xB0, 64, 0});
        muteOk = muteOk && heldOn && !pl.mainOn[60] && pl.mainCount.load() == 0;
        if (f) std::fprintf(f, "%s: sustain pedal on the main part\n", heldOn && !pl.mainOn[60] ? "PASS" : "FAIL");
        // The main part's pitch wheel reaches TrackWerk's MIDI input; stopping puts it back.
        pl.dispatch({0, 0xE0, 0, 0x60});
        for (int i = 0; i < 5; ++i) { lab.host->poll(); SDL_Delay(10); }
        const float bent = lab.host->midi_in_router().wheel_semitones(0);
        pl.silence();
        for (int i = 0; i < 5; ++i) { lab.host->poll(); SDL_Delay(10); }
        const float rest = lab.host->midi_in_router().wheel_semitones(0);
        const bool bendOk = bent > .5f && rest == 0.f;
        muteOk = muteOk && bendOk;
        if (f) std::fprintf(f, "%s: pitch wheel on the main part (bent %.2f st, after stop %.2f)\n", bendOk ? "PASS" : "FAIL",
                            bent, rest);
        lab.audio->set_external_audio(&Player::hook, &pl);
    }
    // The accordion; Both hands' single notes: C major rows F G A B | C D E F G, the right index (6 = 15) C3,
    // the left ring finger (4 = 3) F2, A (row above) F3, P (27) G3.
    bool chordsOk = check_accordion(lab, root, f);
    {
        const lab::Settings saved = lab.set;
        lab.set.octave = 3;
        lab.set.layout = 1;
        lab.set.accSplit = lab.set.accChords = lab.set.accRightFollow = false;
        lab.set.accMelodyOct = 4;   // Split's melody from C4
        lab.scaleRoot = 0;
        lab.scale = 0;
        bool scaleOk = lab.button_note(3) == 41 && lab.button_note(4) == 53 && lab.button_note(6) == 43 && lab.button_note(12) == 47 &&
                       lab.button_note(15) == 48 && lab.button_note(16) == 60 && lab.button_note(0) == -1 && lab.button_note(27) == 55;
        lab.scale = 5;   // major pentatonic: D E G A | C D E G A
        scaleOk = scaleOk && lab.button_note(3) == 38 && lab.button_note(12) == 45 && lab.button_note(15) == 48 && lab.button_note(27) == 57;
        lab.scale = 8;   // chromatic: G# A A# B | C C# D D# E
        scaleOk = scaleOk && lab.button_note(3) == 44 && lab.button_note(15) == 48 && lab.button_note(27) == 52;
        // Split: C major from C4 on the right hand's bottom row, index (6 = 15) to pinky (P = 27): C D E F G;
        // home row (G = 16) goes on at A4; the top pinky (I = 29) is C6, two octaves and the top tonic.
        lab.set.accSplit = true;
        lab.scale = 0;
        scaleOk = scaleOk && lab.button_note(15) == 60 && lab.button_note(18) == 62 && lab.button_note(27) == 67 &&
                  lab.button_note(16) == 69 && lab.button_note(29) == 84 && lab.button_note(3) == -1;
        lab.scale = 5;   // major pentatonic: three octaves, each row starting on C (6 = C4, G = C5, T = C6)
        scaleOk = scaleOk && lab.button_note(15) == 60 && lab.button_note(16) == 72 && lab.button_note(17) == 84 &&
                  lab.button_note(29) == 84 + 9;
        lab.set = saved;
        lab.scaleRoot = lab.set.scaleRoot;
        lab.scale = lab.set.scale;
        chordsOk = chordsOk && scaleOk;
        if (f) std::fprintf(f, "%s: accordion single notes\n", scaleOk ? "PASS" : "FAIL");
    }
    // A split-layout edit survives save and load.
    ls.layouts[1].keys[2] = SDL_SCANCODE_P;
    ls.scaleRoot = 7;
    ls.scale = 6;
    ls.audioOut = "Speakers (Test Device)";
    ls.pad[2] = 3;
    const std::string iniPath = root + "/SynthLab/check.ini";
    lab::Settings back;
    bool roundOk = lab::save_settings(iniPath, ls) && lab::load_settings(iniPath, back) &&
                   back.layouts[1].keys[2] == SDL_SCANCODE_P && back.scaleRoot == 7 && back.scale == 6 &&
                   back.audioOut == ls.audioOut && back.pad[2] == 3 && back.pad[3] == 3;
    // The audio output: a device that will not open falls back to the default and keeps playing.
    {
        const std::string savedOut = lab.set.audioOut;
        const bool reopened = lab.set_audio_out("No such device") && lab.set_audio_out(savedOut);
        roundOk = roundOk && reopened;
        if (f) std::fprintf(f, "%s: audio output reopens (a missing device falls back)\n", reopened ? "PASS" : "FAIL");
    }
    const bool layoutOk = splitOk && roundOk && chordsOk && lab::piano_key_for(ls, SDL_SCANCODE_Z) == 0 &&
                          lab::piano_key_for(ls, SDL_SCANCODE_Q) == 12;
    if (f) std::fprintf(f, "%s: key layouts\n", layoutOk ? "PASS" : "FAIL");

    // Folder synths: a built one sounds; a registered one whose folder is gone is MISSING SYNTH and silent.
    auto peak = [](int code, const studio::SynthParams& params) {
        studio::Synth syn;
        syn.start(code);
        syn.update(code, params);
        float p = 0.f;
        for (int i = 0; i < 24000; ++i) p = std::max(p, std::fabs(syn.next(220.f, 48000.f)));
        return p;
    };
    bool folderOk = true;
    const int md = studio::kFirstFolderModel;
    if (studio::folder_synth(md))
        folderOk = std::string(studio::model_name(md)) == "MD MINI" &&
                   studio::synth_control_count(md) > studio::kSynthParamsWrittenAlways;
    // Every built folder synth: its first sound plays at a sane level, every preset value is a byte (a table built
    // wrong points at random memory), and its last knob (hidden when it has any; past the 16 slots upstream reads
    // when it has that many) survives a .pti save and load.
    // ROM synths (specs/rom-files.md): without their files each says which are missing, garbage under the files'
    // names is refused without a crash, and the voice stays silent. Loaded from the user's set, they are checked
    // below like every synth.
    lab.roms.join();
    {
        std::error_code ec;
        const fs::path tmp = fs::temp_directory_path(ec) / "synthlab-rom-check";
        for (int n = 0; n < studio::folder_built_count(); ++n) {
            const int m = studio::folder_built_model(n);
            const auto* fi = studio::folder_synth(m);
            if (!fi->rom) continue;
            fs::remove_all(tmp, ec);
            fs::create_directories(tmp, ec);
            studio::RomReport none, junk;
            fi->rom->load(tmp.u8string(), none);
            // Every needed file reads as missing (an optional one, as D5's SysEx banks, may say "none").
            bool ok = none.error.rfind("ROM missing: ", 0) == 0 && !none.files.empty();
            for (const studio::RomFile& file : none.files)
                ok = ok && (!file.found || file.name.find("optional") != std::string::npos);
            // Noise under every plain file name the synth asks for, plus loose .bin / .syx / .rom files of the usual sizes.
            uint32_t seed = 12345;
            auto noise = [&](const fs::path& p, size_t bytes, bool sysex) {
                std::ofstream o(p, std::ios::binary);
                for (size_t i = 0; i < bytes; ++i) {
                    seed = seed * 1664525u + 1013904223u;
                    char c = static_cast<char>(seed >> 24);
                    if (sysex) c = i == 0 ? '\xF0' : i == 1 ? '\x42' : i == 2 ? '\x30' : i == 3 ? '\x19' : i == 4 ? '\x50' : i + 1 == bytes ? '\xF7' : static_cast<char>(c & 0x7F);
                    o.put(c);
                }
            };
            for (const studio::RomFile& file : none.files) {
                const std::string name = file.name.substr(0, file.name.find(' '));
                if (name.find('.') != std::string::npos && name.find('*') == std::string::npos) noise(tmp / fs::u8path(name), 65536, false);
            }
            for (size_t sz : {size_t(8192), size_t(65536), size_t(131072), size_t(262144), size_t(1u << 20)}) {
                noise(tmp / fs::u8path("junk" + std::to_string(sz) + "a.bin"), sz, false);
                noise(tmp / fs::u8path("junk" + std::to_string(sz) + "b.rom"), sz, false);
            }
            noise(tmp / "junk.syx", 40000, true);
            fi->rom->load(tmp.u8string(), junk);
            ok = ok && !junk.error.empty();
            const float p = fi->rom->ready() ? -1.f : peak(studio::preset_code(m, 0), studio::default_synth_params());
            ok = ok && p <= 0.f;
            folderOk = folderOk && ok;
            if (fi->rom->bench && f) {
                const double cpu = fi->rom->bench();
                std::fprintf(f, "%s: ROM synth %d %s on synthetic tables: one voice %.3f %% of a core\n", cpu > 0 ? "PASS" : "FAIL", m, fi->name, cpu);
                folderOk = folderOk && cpu > 0;
            }
            if (f) std::fprintf(f, "%s: ROM synth %d %s without its ROMs (\"%s\"; noise refused: \"%s\"; %s)\n", ok ? "PASS" : "FAIL", m,
                                fi->name, none.error.c_str(), junk.error.c_str(), p < 0.f ? "user's set loaded" : "silent");
        }
        fs::remove_all(tmp, ec);
    }
    // The user's own set (Documents\TrackWerk\ROMS): every ROM synth reports every file found and plays; then LOAD
    // ROMS' import into a temp ROMS root (from that folder, a junk file beside it, and, when SYNTHLAB_ROM_ZIP names
    // one, that zip) fills a fresh folder per synth. Skipped (PASS) when the user has no set.
    {
        std::error_code ec;
        bool have = false;
        for (const lab::RomSynth& r : lab.roms.list()) have = have || fs::exists(studio::rom::path(r.dir), ec) && !studio::rom::files(r.dir).empty();
        if (!have) {
            if (f) std::fprintf(f, "PASS: user ROMs: no user ROMs, skipped\n");
        } else {
            bool ok = true;
            std::string what;
            for (const lab::RomSynth& r : lab.roms.list()) {
                int found = 0;
                for (const studio::RomFile& file : r.report.files) found += file.found;
                const bool all = found == static_cast<int>(r.report.files.size()) && r.info->rom->ready();
                what += fmt(" %s %d of %d", r.info->rom->folder, found, static_cast<int>(r.report.files.size()));
                ok = ok && all;
            }
            if (f) std::fprintf(f, "%s: user ROMs found:%s\n", ok ? "PASS" : "FAIL", what.c_str());
            const fs::path tr = fs::temp_directory_path(ec) / "synthlab-rom-import";
            fs::remove_all(tr, ec);
            fs::create_directories(tr / "src", ec);
            { std::ofstream j(tr / "src" / "notes.txt"); j << "not a rom"; }
            { std::ofstream j(tr / "src" / "junk.bin", std::ios::binary); j << std::string(65536, 'x'); }
            std::vector<std::string> src = {lab.roms.root(), (tr / "src").u8string()};
            if (const char* z = std::getenv("SYNTHLAB_ROM_ZIP")) { src = {z, (tr / "src").u8string()}; }
            const lab::RomImport imp = lab::import_roms(src, (tr / "roms").u8string());
            const lab::RomImport again = lab::import_roms(src, (tr / "roms").u8string());
            bool iok = imp.error.empty() && imp.copied > 0 && again.copied == 0 && again.present == imp.copied;
            std::string got;
            for (int n = 0; n < studio::folder_built_count(); ++n) {
                const auto* fi = studio::folder_synth(studio::folder_built_model(n));
                if (!fi || !fi->rom) continue;
                studio::RomReport rep;
                fi->rom->load((tr / "roms" / fi->rom->folder).u8string(), rep);
                int found = 0;
                for (const studio::RomFile& file : rep.files) found += file.found;
                iok = iok && found == static_cast<int>(rep.files.size());
                got += fmt(" %s %d of %d", fi->rom->folder, found, static_cast<int>(rep.files.size()));
            }
            for (const auto& e : fs::recursive_directory_iterator(tr / "roms", ec))   // junk never copied
                iok = iok && e.path().filename() != "junk.bin" && e.path().filename() != "notes.txt";
            if (f) std::fprintf(f, "%s: LOAD ROMS import into a temp folder (%d copied, %d not used; again: %d copied):%s\n",
                                iok ? "PASS" : "FAIL", imp.copied, imp.ignored, again.copied, got.c_str());
            folderOk = folderOk && ok && iok;
            fs::remove_all(tr, ec);
            // ROM banks (specs/rom-banks.md): the knob shows bank A's names; a second dump (the factory one, its first
            // sound renamed "Z...") loads at once as bank B with its own names; the same dump again adds nothing.
            for (const lab::RomSynth& r : lab.roms.list()) {
                const studio::FolderSynthInfo* fi = r.info;
                const std::string folder = fi->rom->folder;
                const fs::path factory = studio::rom::find(r.dir, folder == "D5" ? "PND50-00.syx" : "M1preld.syx");
                std::vector<uint8_t> d;
                if (!fi->rom->ready() || !fi->choiceName || !studio::rom::read(factory, d, 9, 1u << 20)) continue;
                const int m = r.model;
                const int bankAt = fi->controlCount - 1, choices = fi->controls[bankAt].choices;
                auto value = [&](int choice) { return (2 * choice + 1) * 128 / choices; };
                int nBanks = 0;   // the banks loaded now: the first choice without a name past its letter
                while (nBanks < choices && studio::synth_param_value(m, bankAt, value(nBanks)).size() > 1) ++nBanks;
                if (folder == "D5") {   // patch 11's first name character, at 02 03 00 (byte 0x8000 + 384), checksum redone
                    for (size_t i = 0; i + 10 < d.size(); ++i) {
                        if (d[i] != 0xF0 || d[i + 1] != 0x41 || d[i + 3] != 0x14 || d[i + 4] != 0x12) continue;
                        size_t e = i;
                        while (e < d.size() && d[e] != 0xF7) ++e;
                        const size_t addr = d[i + 5] * 16384u + d[i + 6] * 128u + d[i + 7], want = 0x8000 + 384;
                        if (e >= d.size() || want < addr || want >= addr + (e - i - 10)) continue;
                        d[i + 8 + want - addr] = 26;   // 'Z'
                        int sum = 0;
                        for (size_t k = i + 5; k + 1 < e; ++k) sum += d[k];
                        d[e - 1] = static_cast<uint8_t>((128 - sum % 128) % 128);
                    }
                } else {   // program 00's first name byte, unpacked offset 13261, in the 7-in-8 packing
                    const size_t off = 13261, at = 8 + off / 7 * 8;
                    if (at + 8 < d.size()) { d[at + 1 + off % 7] = 'Z'; d[at] &= static_cast<uint8_t>(~(1u << (off % 7))); }
                }
                const fs::path tb = fs::temp_directory_path(ec) / "synthlab-rom-banks";
                fs::remove_all(tb, ec);
                fs::create_directories(tb, ec);
                { std::ofstream o(tb / "second.syx", std::ios::binary); o.write(reinterpret_cast<const char*>(d.data()), static_cast<std::streamsize>(d.size())); }
                studio::RomReport rep1, rep2;
                studio::SynthParams params = studio::default_synth_params();
                const std::string a0 = studio::synth_param_value(m, 0, params[0], params.data());
                fi->rom->load(tb.u8string(), rep1);
                fi->rom->load(tb.u8string(), rep2);
                params[static_cast<size_t>(bankAt)] = value(nBanks);
                const std::string label = studio::synth_param_value(m, bankAt, value(nBanks));
                const std::string b0 = studio::synth_param_value(m, 0, params[0], params.data());
                const std::string after = nBanks + 1 < choices ? studio::synth_param_value(m, bankAt, value(nBanks + 1)) : "";
                const bool bok = a0.find(' ') != std::string::npos && label.size() > 2 && b0.size() > 3 && b0[3] == 'Z' &&
                                 after.size() == 1;
                if (f) std::fprintf(f, "%s: ROM banks %s: A plays \"%s\"; a second dump loads at once as \"%s\", playing \"%s\"; "
                                       "again: none added (\"%s\")\n", bok ? "PASS" : "FAIL", folder.c_str(), a0.c_str(),
                                    label.c_str(), b0.c_str(), after.c_str());
                folderOk = folderOk && bok;
                fs::remove_all(tb, ec);
            }
        }
    }
    for (int n = 0; n < studio::folder_built_count(); ++n) {
        const int m = studio::folder_built_model(n);
        const auto* fi = studio::folder_synth(m);
        if (studio::folder_missing(m)) continue;   // silent without the user's ROMs (checked above) or data file (ptfolder-synths-check)
        const float p = peak(studio::preset_code(m, 0), studio::default_synth_params());
        bool ok = p > .01f && p < 4.f && fi->controlCount > 0;
        for (int pr = 0; pr < fi->presetCount; ++pr)
            for (int i = 0; fi->presets[pr].controls && i < fi->controlCount; ++i)
                ok = ok && fi->presets[pr].controls[i] >= 0 && fi->presets[pr].controls[i] <= 255;
        const int knob = fi->controlCount - 1, var = fi->presetCount > 2 ? 2 : fi->presetCount - 1;
        lab.active = 0;
        lab.pick_model(m, var);
        lab.slot[0].params[knob] = 77;
        lab.apply_slot(0);
        ok = ok && pt::ui::save_instrument_preset(*lab.host, *lab.fs, 0, path) && lab.host->load_instrument_preset(1, path);
        lab.read_slot(1);
        ok = ok && lab.slot[1].model == m && lab.slot[1].variation == var && lab.slot[1].params[knob] == 77;
        folderOk = folderOk && ok;
        if (f) std::fprintf(f, "%s: folder synth %d %s (peak %.3f, %s knob %d back %d; model %d var %d)\n", ok ? "PASS" : "FAIL",
                            m, fi->name, p, knob >= fi->shownControls ? "hidden" : "shown", knob, lab.slot[1].params[knob],
                            lab.slot[1].model, lab.slot[1].variation);
        // A second note restarts the sound: after 2 s, a new note (another pitch, as in an arpeggio) starts as loud
        // as on a fresh voice, for every preset (a chip that keys on only at the edge faded note after note).
        for (int pr = 0; pr < fi->presetCount; ++pr) {
            studio::Synth syn;
            const int code = studio::preset_code(m, pr);
            syn.start(code);
            syn.update(code, studio::default_synth_params());
            float p1 = 0.f, p2 = 0.f;   // p1: the fresh voice's
            // A stereo synth by its mid: PICO D5's split output modes put the Lower tone left and the Upper right.
            const auto mid = [](studio::Synth& x, float hz) { const float l = x.next(hz, 48000.f); return x.stereo() ? .5f * (l + x.right()) : l; };
            for (int i = 0; i < 96000; ++i) mid(syn, 220.f);
            syn.start(code);
            syn.update(code, studio::default_synth_params());
            // A struck synth's note sounds the same whatever played before it (no state left from the last note).
            studio::Synth fresh;
            fresh.start(code);
            fresh.update(code, studio::default_synth_params());
            // variesPerNote: its noise is seeded by the voice's note count, so the fresh voice plays a short first note
            // too; its second note then has the same seed and must match this one (a shake's loudness itself varies).
            if (fi->variesPerNote) {
                for (int i = 0; i < 480; ++i) fresh.next(220.f, 48000.f);
                fresh.start(code);
                fresh.update(code, studio::default_synth_params());
            }
            float d = 0.f;
            for (int i = 0; i < 12000; ++i) {
                const float v = mid(syn, 330.f);
                p2 = std::max(p2, std::fabs(v));
                const float w = mid(fresh, 330.f);
                p1 = std::max(p1, std::fabs(w));
                d = std::max(d, std::fabs(v - w));
            }
            // Free-running oscillators beat slowly (OB POLY's Psy Pow 2): a quiet start gets 2 s to reach its level.
            for (int i = 12000; i < 96000 && p2 <= p1 * .5f; ++i) p2 = std::max(p2, std::fabs(mid(syn, 330.f)));
            const bool again = (fi->variesPerNote || p1 < .01f || p2 > p1 * .5f) && (!fi->struck || d < .01f);
            folderOk = folderOk && again;
            if (f && !again) std::fprintf(f, "FAIL: folder synth %d %s preset %d: second note %.3f, on a fresh voice %.3f, off it by %.4f\n",
                                          m, fi->name, pr, p2, p1, d);
        }
    }
    if (!studio::folder_synth(md) && studio::folder_registered(md)) {
        const float p = peak(studio::preset_code(md, 0), studio::default_synth_params());
        folderOk = p == 0.f && std::string(studio::model_name(md)) == "MISSING SYNTH";
        if (f) std::fprintf(f, "%s: missing folder synth is silent (peak %.3f)\n", folderOk ? "PASS" : "FAIL", p);
    }
    // Plaits' hidden knobs: unset plays as before; set, they change the sound.
    {
        const int code = studio::preset_code(2, 0);
        studio::SynthParams pp = studio::default_synth_params();
        studio::Synth s1, s2;
        s1.start(code);
        s1.update(code, pp);
        pp[studio::kPlaitsEnvTimbreSlot] = 255;
        s2.start(code);
        s2.update(code, pp);
        double diff = 0;
        for (int i = 0; i < 24000; ++i) diff += std::fabs(s1.next(220.f, 48000.f) - s2.next(220.f, 48000.f));
        const bool hiddenOk = diff > 1.0;
        folderOk = folderOk && hiddenOk;
        if (f) std::fprintf(f, "%s: Plaits hidden knob changes the sound (diff %.2f)\n", hiddenOk ? "PASS" : "FAIL", diff);
    }
    // Synth visuals: every synth's animation draws, inside the budget, and MD's knobs name their pictures.
    bool visualsOk = true;
    {
        namespace vis = pt::ui::visuals;
        pt::ui::Canvas canvas;
        const pt::ui::Theme theme = pt::ui::theme_default();
        canvas.set_appearance(theme, 0);
        float wave[620];
        for (int i = 0; i < 620; ++i) wave[i] = .5f * std::sin(i * .2f) * (i % 97 < 5 ? 2.f : 1.f);
        std::vector<int> models;
        for (int m = 0; m < studio::model_count(); ++m) models.push_back(m);
        for (int i = 0; i < studio::folder_built_count(); ++i) models.push_back(studio::folder_built_model(i));
        double worst = 0;
        for (int m : models) {
            vis::SceneState st;
            vis::SceneInput in;
            in.model = m;
            in.name = studio::model_name(m);
            in.wave = wave;
            in.waveCount = 620;
            const Uint64 t0 = SDL_GetPerformanceCounter();
            for (int frame = 0; frame < 10; ++frame) {
                in.ms = 1000 + frame * 33u;
                vis::draw_scene(canvas, 0, 0, vis::kSceneW, vis::kSceneH, in, st, theme);   // no AppState: the frog falls back
            }
            worst = std::max(worst, 100.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0) / static_cast<double>(SDL_GetPerformanceFrequency()));
        }
        const Uint64 t0 = SDL_GetPerformanceCounter();
        vis::draw_envelope(canvas, 0, 160, vis::kSmallW, vis::kSmallH, vis::Envelope{.2f, 0, .4f, .6f, .5f, true}, .3f, "ENV", theme);
        vis::draw_filter(canvas, 160, 160, vis::kSmallW, vis::kSmallH, 1, .5f, .7f, "FILTER", theme);
        vis::draw_lfo(canvas, 320, 160, vis::kSmallW, vis::kSmallH, 1, .25f, "LFO", theme);
        vis::draw_wave(canvas, 0, 230, vis::kSmallW, vis::kSmallH, vis::Wave::SAW, "WAVE", theme);
        vis::draw_shaper(canvas, 160, 230, vis::kSmallW, vis::kSmallH, .5f, false, "DRIVE", theme);
        const double small = 1000.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0) / static_cast<double>(SDL_GetPerformanceFrequency());
        // REAL INSTRUMENTS: its live wave, envelope and filter (sound_pictures), from the macros as the page sets them.
        // Each position's three pictures inside the budget; the filter follows Tone and the envelope Attack and Release.
        double soundWorst = 0;
        bool soundShapes = true;
        {
            const int tones[3] = {70, 128, 200}, times[2] = {40, 220};
            SoundPictures got[3][2];
            for (int ti = 0; ti < 3; ++ti)
                for (int ai = 0; ai < 2; ++ai) {
                    Slot sl;
                    sl.isSound = true;
                    sl.macro[0] = tones[ti];
                    sl.macro[1] = sl.macro[2] = times[ai];
                    Instrument ins;
                    ins.name = "Flute GU";
                    Lab::shape_sound(ins, sl);
                    got[ti][ai] = sound_pictures(ins);
                    const SoundPictures& sp = got[ti][ai];
                    vis::SceneState st;
                    vis::SceneInput in;
                    in.model = kSoundSceneModel;
                    in.name = sp.name;
                    in.wave = wave;
                    in.waveCount = 620;
                    const Uint64 s0 = SDL_GetPerformanceCounter();
                    for (int frame = 0; frame < 10; ++frame) {
                        in.ms = 1000 + frame * 33u;
                        vis::draw_scene(canvas, 0, 0, vis::kSceneW, vis::kSceneH, in, st, theme);
                        vis::draw_envelope(canvas, 0, 160, vis::kSmallW, vis::kSmallH, sp.env, .3f, "AMP", theme);
                        vis::draw_filter(canvas, 160, 160, vis::kSmallW, vis::kSmallH, sp.filterType, sp.cut, sp.res, "TONE", theme);
                    }
                    soundWorst = std::max(soundWorst, 100.0 * static_cast<double>(SDL_GetPerformanceCounter() - s0) /
                                                          static_cast<double>(SDL_GetPerformanceFrequency()));
                }
            soundShapes = got[0][0].filterType == 1 && got[1][0].filterType == 0 && got[2][0].filterType == 2 &&
                          got[1][0].env.attack < got[1][1].env.attack && got[1][0].env.release < got[1][1].env.release &&
                          got[1][0].bankTimes;   // DEC and SUS are left at the bank's own: drawn as a typical shape
        }
        visualsOk = worst < 1.0 && small < 1.0 && soundWorst < 1.0 && soundShapes && vis::wave_from_name("Wide pulse") == vis::Wave::PULSE &&
                    studio::control_role_from_name("Filter attack") == studio::ControlRole::ENV_ATTACK &&
                    studio::control_role_from_name("Emphasis") == studio::ControlRole::FILTER_RES &&
                    studio::control_role_from_name("Decay switch") == studio::ControlRole::NONE;
        if (studio::folder_synth(studio::kFirstFolderModel))
            visualsOk = visualsOk && studio::synth_macro_role(studio::kFirstFolderModel, 0) == studio::ControlRole::FILTER_CUTOFF;
        if (f) std::fprintf(f, "%s: synth visuals (worst animation %.3f ms a frame, five small pictures %.3f ms; REAL INSTRUMENTS' "
                               "wave, envelope and filter %.3f ms a frame, shapes follow the macros %d)\n",
                            visualsOk ? "PASS" : "FAIL", worst, small, soundWorst, soundShapes);
    }
    bool knobsOk = true;
    {   // The new hidden knobs (specs/synth-envelopes-and-mods.md) each change the sound once set.
        struct Probe { int model, slot, value; float hz; };
        const Probe probes[] = {
            {2, studio::kHiddenSlot0, 192, 220.f},                        // DX gate: held
            {studio::kAcidBoxModel, studio::kHiddenSlot0, 200, 110.f},    // filter attack
            {studio::kAcidBoxModel, studio::kHiddenSlot0 + 1, 30, 110.f}, // sweep depth
            {studio::kSidChipModel, studio::kHiddenSlot0, 200, 220.f},    // attack (the ADSR on)
            {studio::kSidChipModel, studio::kHiddenSlot0 + 2, 40, 220.f}, // sustain low
            {studio::kDcoPolyModel, studio::kHiddenSlot0, 230, 220.f},    // filter attack
            {30, studio::kHiddenSlot0 + 1, 255, 220.f},                   // Braids signature 4
            {studio::kDubSirenModel, studio::kHiddenSlot0, 250, 220.f},   // ping length
        };
        std::string bad;
        for (const Probe& pr : probes) {
            const int code = studio::preset_code(pr.model, 0);
            studio::SynthParams pp = studio::default_synth_params();
            if (pr.model == studio::kDubSirenModel) pp[8] = 255;          // the ping on, to hear its length
            studio::Synth a, b;
            a.start(code); a.update(code, pp);
            pp[static_cast<size_t>(pr.slot)] = pr.value;
            b.start(code); b.update(code, pp);
            double diff = 0;
            for (int i = 0; i < 48000; ++i) diff += std::fabs(a.next(pr.hz, 48000.f) - b.next(pr.hz, 48000.f));
            if (!(diff > 1.0)) bad += fmt(" %s/%d", studio::model_name(pr.model), pr.slot);
        }
        {   // The note-off: the SID's release rings after release() and then falls silent; a held DX patch too.
            auto rms = [](studio::Synth& sy, int n) { double e = 0; for (int i = 0; i < n; ++i) { const float v = sy.next(220.f, 48000.f); e += v * v; } return std::sqrt(e / n); };
            studio::SynthParams pp = studio::default_synth_params();
            pp[studio::kHiddenSlot0 + 4] = (9 * 256 + 128) / 16;   // Release 750 ms
            const int sid = studio::preset_code(studio::kSidChipModel, 0);
            studio::Synth a;
            a.start(sid); a.update(sid, pp);
            const double held = rms(a, 24000);
            const bool owns = a.owns_release();
            a.release();
            const double ringing = rms(a, 4800), after = (rms(a, 96000), rms(a, 4800));
            if (!owns || !(ringing > held * .1) || !(after < held * .01)) bad += fmt(" SID release (%.3f %.3f %.4f)", held, ringing, after);
            studio::SynthParams dx = studio::default_synth_params();
            dx[studio::kHiddenSlot0] = 192;                         // DX gate: held
            const int dxCode = studio::preset_code(2, 0);
            studio::Synth d;
            d.start(dxCode); d.update(dxCode, dx);
            const double dxHeld = (rms(d, 24000), rms(d, 4800));
            const bool dxOwns = d.owns_release();
            d.release();
            const double dxAfter = (rms(d, 96000), rms(d, 4800));
            if (!dxOwns || !(dxHeld > 1e-3) || !(dxAfter < dxHeld * .5)) bad += fmt(" DX release (%.4f %.4f)", dxHeld, dxAfter);
            // Folder synths with their own release: they still sound after the note-off, then fall silent.
            for (int n = 0; n < studio::folder_built_count(); ++n) {
                const int m = studio::folder_built_model(n);
                const auto* fi = studio::folder_synth(m);
                const int code = studio::preset_code(m, 0);
                studio::Synth s;
                s.start(code); s.update(code, studio::default_synth_params());
                if (s.owns_release() != fi->ownsRelease) bad += fmt(" folder %d owns_release", m);
                if (!fi->ownsRelease || fi->struck || studio::folder_missing(m)) continue;
                const double on = rms(s, 24000);
                s.release();
                const double tail = rms(s, 480), end = (rms(s, 480000), rms(s, 4800));
                if (!(tail > on * .05) || !(end < on * .01)) bad += fmt(" folder %d release (%.3f %.3f %.4f)", m, on, tail, end);
            }
            studio::Synth plain;   // untouched knobs: no note-off of its own, as before
            plain.start(sid); plain.update(sid, studio::default_synth_params());
            if (plain.owns_release()) bad += " SID owns release unset";
        }
        {   // PLAITS Pluck and the BRAIDS envelope (specs/plaits-braids.md): each changes the sound, and Decay acts
            // only with Pluck on (and is reported so).
            auto diff = [](int model, const studio::SynthParams& x, const studio::SynthParams& y) {
                const int code = studio::preset_code(model, 0);
                studio::Synth a, b;
                a.start(code); a.update(code, x);
                b.start(code); b.update(code, y);
                double d = 0;
                for (int i = 0; i < 48000; ++i) d += std::fabs(a.next(220.f, 48000.f) - b.next(220.f, 48000.f));
                return d;
            };
            studio::SynthParams base = studio::default_synth_params(), pluck = base;
            pluck[studio::kHiddenSlot0] = 192;                      // Trigger: Pluck
            studio::SynthParams pluckShort = pluck;
            pluckShort[0] = 0;                                      // Decay at its shortest
            studio::SynthParams sustainShort = base;
            sustainShort[0] = 0;
            if (!(diff(8, base, pluck) > 1.0)) bad += " PLAITS pluck";
            if (!(diff(8, pluck, pluckShort) > 1.0)) bad += " PLAITS decay with pluck";
            if (diff(8, base, sustainShort) > 1.0) bad += " PLAITS decay without pluck acts";
            if (studio::synth_control_active(8, 0, base) || !studio::synth_control_active(8, 0, pluck)) bad += " PLAITS decay active flag";
            studio::SynthParams env = base;
            env[studio::kHiddenSlot0 + 4] = 255;                    // Env to timbre 15
            if (!(diff(24, base, env) > 1.0)) bad += " BRAIDS envelope";
            if (studio::synth_macro_help(8, 1).empty() || studio::synth_control_help(24, studio::kHiddenSlot0 + 4).empty()) bad += " help text";
        }
        knobsOk = bad.empty();
        if (f) std::fprintf(f, "%s: new synth knobs change the sound%s\n", knobsOk ? "PASS" : "FAIL", bad.empty() ? "" : (":" + bad).c_str());
    }
    bool kindsOk = false;
    {   // Control kinds: lists, switches and words are drawn as such, and Plaits' DX patch and chord are named lists.
        using studio::ControlKind;
        int values[studio::kMaxChoices];
        const int dx = studio::synth_macro_choices(2, 0, values);
        const std::string dx1 = studio::synth_macro_choice_name(2, 0, 0), chord = studio::synth_macro_choice_name(14, 0, 10);
        const int polyphony = studio::synth_control_choices(72, 1, values);
        kindsOk = studio::synth_control_kind(studio::kSidChipModel, 3) == ControlKind::SWITCH &&
                  studio::synth_control_kind(studio::kSidChipModel, 2) == ControlKind::LIST &&
                  studio::synth_control_kind(studio::kSidChipModel, 5) == ControlKind::CONTINUOUS &&
                  studio::synth_control_kind(studio::kSingFrogModel, studio::kSingLyricParam) == ControlKind::TEXT &&
                  studio::synth_control_kind(8, 0) == ControlKind::CONTINUOUS && polyphony == 3 &&
                  dx == 32 && dx1.size() > 2 && chord == "M" && studio::synth_macro_choices(8, 0, values) == 0 &&
                  // Braids' ATT: the module's 16 clicks, a notched knob
                  studio::synth_control_kind(24, studio::synth_param_count(24) + 2) == ControlKind::NOTCHED &&
                  studio::synth_control_choices(24, studio::synth_param_count(24) + 2, values) == 16;
        if (f) std::fprintf(f, "%s: control kinds (DX patch 1 \"%s\", %d patches; Rings polyphony %d choices)\n",
                            kindsOk ? "PASS" : "FAIL", dx1.c_str(), dx, polyphony);
    }
    bool fmOk = false;
    {   // FM SYSEX's operator knobs: at Patch the voice plays as stored; Algorithm, an Op level and an Op switch
        // change the voice it plays (what the picture draws) and its sound.
        const int m = studio::kFmSysexModel, code = studio::preset_code(m, 0), at = studio::synth_param_count(m);
        const studio::SynthParams p = studio::default_synth_params();
        const auto bv = studio::fm_preset_voice(0);
        uint8_t stored[128], playing[128];
        studio::fm_builtin_voice(bv[0], bv[1], stored);
        studio::fm_playing_voice(code, p, nullptr, playing);
        const bool patchSame = std::memcmp(stored, playing, sizeof(stored)) == 0;
        const auto sound = [&](const studio::SynthParams& q) {
            studio::Synth synth;
            synth.start(code);
            synth.update(code, q);
            uint64_t h = 1469598103934665603ull;
            for (int i = 0; i < 12000; ++i) {
                const float v = synth.next(220.f, 48000.f);
                uint32_t bits;
                std::memcpy(&bits, &v, 4);
                h = (h ^ bits) * 1099511628211ull;
            }
            return h;
        };
        int values[studio::kMaxChoices];
        studio::SynthParams alg = p, off = p, lvl = p;
        const int algChoices = studio::synth_control_choices(m, at, values);
        alg[size_t(studio::kHiddenSlot0)] = values[32];                   // algorithm 32
        studio::synth_control_choices(m, at + 8, values);
        int lit = 0;                                                     // the first operator the voice plays
        while (lit < 5 && stored[(5 - lit) * 17 + 14] == 0) ++lit;
        off[size_t(studio::kHiddenSlot0 + 8 + lit)] = values[1];          // switched off
        lvl[size_t(studio::kHiddenSlot0 + 2)] = studio::synth_control_adjust(m, at + 2, -1, 1, true);   // Op 1 level 9
        studio::fm_playing_voice(code, alg, nullptr, playing);
        const bool algByte = playing[110] == 31;
        studio::fm_playing_voice(code, off, nullptr, playing);
        const bool offByte = playing[(5 - lit) * 17 + 14] == 0 && stored[(5 - lit) * 17 + 14] > 0;
        const std::string lvlText = studio::synth_control_value(m, at + 2, lvl[size_t(studio::kHiddenSlot0 + 2)]);
        studio::SynthParams picked = alg;   // another voice picked: the knobs back to Patch
        picked[size_t(studio::kHiddenSlot0 + 2)] = 40;
        picked[size_t(studio::kHiddenSlot0 + 13)] = 192;
        studio::fm_reset_operator_knobs(picked);
        const uint64_t base = sound(p);
        fmOk = picked == p && patchSame && algChoices == 33 && algByte && offByte && lvlText == "9" &&
               studio::synth_control_value(m, at + 2, -1) == "Patch" &&
               sound(alg) != base && sound(off) != base && sound(lvl) != base &&
               !studio::synth_control_help(m, studio::kHiddenSlot0).empty() && !studio::synth_control_help(m, studio::kHiddenSlot0 + 8).empty();
        if (f) std::fprintf(f, "%s: FM SYSEX operator knobs (Patch as stored %d, algorithm byte %d, op %d off %d, level text \"%s\", %d choices, sound moved %d %d %d)\n",
                            fmOk ? "PASS" : "FAIL", patchSame, algByte, lit + 1, offByte, lvlText.c_str(), algChoices,
                            sound(alg) != base, sound(off) != base, sound(lvl) != base);
    }
    bool moveOk = true;
    {   // Synth folders: every built folder synth is listed where the build took it from; md exports with its
        // number and imports into a scratch checkout: a taken number is noted, a free one kept, a second copy refused.
        const fs::path root = fs::u8path(PT_SOURCE_ROOT);
        const auto list = synth_folders(root);
        std::string where;
        for (int i = 0; i < studio::folder_built_count(); ++i) {
            const int m = studio::folder_built_model(i);
            const bool found = std::any_of(list.begin(), list.end(), [&](const SynthFolder& x) {
                return x.number == m && x.inApp != studio::folder_is_candidate(m);
            });
            moveOk = moveOk && found;
            where += fmt(" %d%s", m, found ? "" : " (not found)");
        }
        std::error_code ec;
        const fs::path tmp = fs::temp_directory_path(ec) / "synthlab-folder-check";
        fs::remove_all(tmp, ec);
        fs::create_directories(tmp / "out", ec);
        fs::create_directories(tmp / "root/native/studio/synths", ec);
        { std::ofstream(tmp / "root/native/studio/synths/registry.txt") << "128 other\n"; }
        const auto md = std::find_if(list.begin(), list.end(), [](const SynthFolder& x) { return x.name == "md"; });
        bool shared = false;
        if (md != list.end()) {
            std::string note, note2, note3;
            const bool exported = synth_folder_export(root, *md, tmp / "out").empty() && fs::exists(tmp / "out/md/synth.h");
            fs::copy(tmp / "out/md", tmp / "out/md_two", fs::copy_options::recursive, ec);
            { std::ofstream(tmp / "out/md_two/synth-number.txt") << "200\n"; }
            const bool taken = synth_folder_import(tmp / "root", tmp / "out/md", note).empty() && !note.empty();   // 128 is "other" there
            const bool kept = synth_folder_import(tmp / "root", tmp / "out/md_two", note2).empty() && note2.empty() &&
                              registry_number(tmp / "root", "md_two") == 200 &&
                              !fs::exists(tmp / "root/synthlab/candidates/md_two/synth-number.txt");
            const bool refused = !synth_folder_import(tmp / "root", tmp / "out/md", note3).empty();
            shared = exported && taken && kept && refused;
            where += fmt("; export %d, taken number noted %d, free number kept %d, second copy refused %d", exported, taken, kept, refused);
        }
        fs::remove_all(tmp, ec);
        moveOk = moveOk && shared;
        if (f) std::fprintf(f, "%s: synth folders (listed:%s)\n", moveOk ? "PASS" : "FAIL", where.c_str());
    }
    bool dx7Ok = false;
    {   // The DX7 voice editor: every factory voice unpacks and packs back to the same bytes; an edit of the
        // instrument's copy changes the DX7's sound; a named sound plays its built-in voice again. TEST.syx
        // (a copy of ROM1A's E.PIANO 1) loads in DX7 and FM SYSEX alike.
        using studio::fm_sysex::PackedVoice;
        int roundTrip = 0, voices = 0;
        for (int model : {studio::kDx7Model, studio::kFmSysexModel})
            for (int b = 0; b < studio::fm_factory_banks(model); ++b)
                for (int k = 0; k < 32; ++k) {
                    PackedVoice pv{};
                    uint8_t one[155];
                    studio::fm_factory_voice(model, b, k, pv.data());
                    studio::fm_sysex::unpack_voice(pv.data(), one);
                    // Every parameter comes back (a few ROM voices carry unused bits, which no engine reads).
                    uint8_t again[155];
                    studio::fm_sysex::unpack_voice(studio::fm_sysex::pack_voice(one).data(), again);
                    roundTrip += std::memcmp(one, again, sizeof(one)) == 0;
                    ++voices;
                }
        PackedVoice epiano{};
        studio::fm_factory_voice(studio::kDx7Model, 0, 10, epiano.data());
        uint8_t one[155];
        studio::fm_sysex::unpack_voice(epiano.data(), one);
        one[134] = 31;   // algorithm 32: six carriers
        const PackedVoice edited = studio::fm_sysex::pack_voice(one);
        const int code = studio::preset_code(studio::kDx7Model, 0);   // E.Piano 1
        const auto sound = [&](const uint8_t* voice) {
            studio::Synth synth;
            synth.set_fm_voice(voice);
            synth.start(code);
            synth.update(code, studio::default_synth_params());
            uint64_t h = 1469598103934665603ull;
            for (int i = 0; i < 12000; ++i) {
                const float x = synth.next(220.f, 48000.f);
                uint32_t bits;
                std::memcpy(&bits, &x, 4);
                h = (h ^ bits) * 1099511628211ull;
            }
            return h;
        };
        const bool editHeard = sound(edited.data()) != sound(nullptr) && sound(epiano.data()) == sound(nullptr);
        lab.active = 0;
        lab.pick_model(studio::kDx7Model, 0);
        lab.set_fm_voice(&edited);
        const bool kept = lab.ins().fmVoice && (*lab.ins().fmVoice)[110] == 31;
        lab.pick_model(studio::kDx7Model, 0);
        const bool reset = !lab.ins().fmVoice;
        pt::ui::fm_library_scan(lab.fmLib, *lab.fs);
        bool testDx7 = false, testFm = false;
        for (int model : {studio::kDx7Model, studio::kFmSysexModel})
            for (int b = studio::fm_factory_banks(model); b < pt::ui::fm_library_bank_count(lab.fmLib, model); ++b) {
                PackedVoice t{};
                if (!pt::ui::fm_library_voice(lab.fmLib, b, 0, t, model) || studio::fm_sysex::voice_name(t) != "TEST") continue;
                PackedVoice same = epiano;
                for (int i = 0; i < 10; ++i) same[size_t(118 + i)] = static_cast<uint8_t>("TEST      "[i]);
                (model == studio::kDx7Model ? testDx7 : testFm) = t == same;
            }
        dx7Ok = roundTrip == voices && editHeard && kept && reset;   // TEST.syx is the owner's file: reported, not required
        if (f) std::fprintf(f, "%s: DX7 voice editor (every parameter of %d of %d voices comes back, edit heard %d, kept %d, named sound resets %d; "
                               "TEST.syx in DX7 %d, in FM SYSEX %d)\n",
                            dx7Ok ? "PASS" : "FAIL", roundTrip, voices, editHeard, kept, reset, testDx7, testFm);
    }
    const bool indexOk = check_sound_index(f, root) & check_sf_modulators(f);
    const bool rackOk = check_rack(f);
    const bool soundsOk = check_sound_ref(lab, f, root) && indexOk;   // last: it loads a song
    if (f) std::fclose(f);
    return rackOk && soundsOk && dx7Ok && moveOk && fmOk && same && midiOk && groupsOk && liveOk && capOk && layoutOk && muteOk && folderOk && visualsOk && kindsOk && knobsOk && releaseOk && picturesOk && ringCapOk && seqOk && envStopOk ? 0 : 1;
}

}  // namespace

// `synthlab --dump-synths <file>`: for every built-in model, a hash of one second of its first preset with every
// knob unset, one line each. Two builds' files match when a change left every default sound as it was.
// moving: macros A and B sweep as in --bench (a new value every 64 samples), to prove an optimisation keeps
// the moving sound bit for bit too.
// `synthlab --fm-compare <file.syx> <log>`: the file's first voice on FM SYSEX and on DX7, same macros, same
// notes: each one's render time (best of 5, 10 s of sound), level and brightness (the RMS frequency of the sound,
// sqrt(mean d^2 / mean x^2), a stand-in for the spectral centroid).
int fm_compare(const char* syx, const char* path) {
    std::ifstream in(std::filesystem::u8path(syx), std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const studio::fm_sysex::Bank bank = studio::fm_sysex::parse(bytes.data(), bytes.size());
    FILE* f = std::fopen(path, "w");
    if (!f || bank.count < 1) { if (f) std::fclose(f); return 1; }
    const auto& voice = bank.voices[0];
    for (int model : {studio::kFmSysexModel, studio::kDx7Model}) {
        const int code = studio::custom_code(model, 128, 128, 200);
        double best = 1e9, sum2 = 0, diff2 = 0, peak = 0;
        for (int run = 0; run < 5; ++run) {
            studio::Synth synth;
            synth.set_fm_voice(voice.data());
            const auto t0 = std::chrono::steady_clock::now();
            float prev = 0;
            for (int note = 0; note < 10; ++note) {   // ten one-second notes, A2 to C#5 in fourths
                const float hz = 110.f * std::exp2(note * 5.f / 12.f);
                synth.start(code);
                synth.update(code, studio::default_synth_params());
                for (int i = 0; i < 48000; ++i) {
                    const float x = synth.next(hz, 48000.f);
                    if (run == 0) { sum2 += double(x) * x; diff2 += double(x - prev) * (x - prev); peak = std::max(peak, double(std::fabs(x))); }
                    prev = x;
                }
            }
            best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        }
        const double rms = std::sqrt(sum2 / 480000.0), hz = 48000.0 / (2 * 3.14159265358979) * std::sqrt(diff2 / std::max(sum2, 1e-30));
        std::fprintf(f, "%-9s render %.1f ms for 10 s (%.2f %% of one core), level %.1f dB RMS (peak %.1f dB), brightness %.0f Hz\n",
                     studio::model_name(model), best, best / 100.0, 20 * std::log10(std::max(rms, 1e-9)), 20 * std::log10(std::max(peak, 1e-9)), hz);
    }
    std::fclose(f);
    return 0;
}

// Every model the dumps and the bench cover: the built-in ones, then the built folder synths.
std::vector<int> every_model() {
    std::vector<int> models;
    for (int m = 0; m < studio::model_count(); ++m) models.push_back(m);
    for (int i = 0; i < studio::folder_built_count(); ++i) models.push_back(studio::folder_built_model(i));
    return models;
}

// `synthlab --audit <file> [<ROMS folder>]`: port-fault numbers for every folder synth's presets, at A2, A5 and A6: peak and RMS
// level, DC (mean / RMS), the biggest step in the first 32 samples (an attack click) and the share of energy away
// from the note's harmonics (aliasing, for a pitched synth; noise in a drum is expected) and above 16 kHz (an engine
// run at 32 kHz or less has none of its own there: images), from a Hann-windowed FFT.
int audit_synths(const char* path, const char* roms_root) {
    FILE* f = std::fopen(path, "w");
    if (!f) return 1;
    constexpr int kN = 16384, kStart = 4800;
    std::vector<float> buf(kStart + kN);
    std::vector<double> re(kN), im(kN);
    std::fprintf(f, "# model preset hz: peak dB, rms dB, dc, click, inharmonic %%\n");
    for (int i = 0; i < studio::folder_built_count(); ++i) {
        const int m = studio::folder_built_model(i);
        if (const auto* fs = studio::folder_synth(m); fs && fs->rom && roms_root && *roms_root) {   // the user's ROMs, if any
            studio::RomReport rep;
            fs->rom->load(std::string(roms_root) + "/" + fs->rom->folder, rep);
        }
        for (int p = 0; p < studio::variation_count(m); ++p) {
            const int code = studio::preset_code(m, p);
            if (code < 0 || (p > 0 && studio::preset_model(code) != m)) break;
            for (float hz : {110.f, 880.f, 1760.f}) {
                studio::Synth synth;
                synth.start(code);
                synth.update(code, studio::default_synth_params());
                double sum = 0, sum2 = 0, peak = 0, click = 0;
                for (int s = 0; s < int(buf.size()); ++s) {
                    buf[s] = synth.next(hz, 48000.f);
                    if (s < 32) click = std::max(click, double(std::fabs(buf[s] - (s ? buf[s - 1] : 0.f))));
                }
                for (int s = 0; s < kN; ++s) {
                    const double x = buf[kStart + s];
                    sum += x; sum2 += x * x; peak = std::max(peak, std::fabs(x));
                    re[s] = x * (0.5 - 0.5 * std::cos(6.283185307179586 * s / kN)); im[s] = 0;
                }
                for (int a = 1, b = 0; a < kN; ++a) {   // radix-2 FFT
                    int bit = kN >> 1;
                    for (; b & bit; bit >>= 1) b ^= bit;
                    b ^= bit;
                    if (a < b) { std::swap(re[a], re[b]); std::swap(im[a], im[b]); }
                }
                for (int len = 2; len <= kN; len <<= 1) {
                    const double ang = -6.283185307179586 / len;
                    for (int a = 0; a < kN; a += len)
                        for (int k = 0; k < len / 2; ++k) {
                            const double wr = std::cos(ang * k), wi = std::sin(ang * k);
                            const double xr = re[a + k + len / 2] * wr - im[a + k + len / 2] * wi;
                            const double xi = re[a + k + len / 2] * wi + im[a + k + len / 2] * wr;
                            re[a + k + len / 2] = re[a + k] - xr; im[a + k + len / 2] = im[a + k] - xi;
                            re[a + k] += xr; im[a + k] += xi;
                        }
                }
                double total = 0, harm = 0, high = 0;
                const double binHz = 48000.0 / kN;
                for (int k = 1; k < kN / 2; ++k) {
                    const double e = re[k] * re[k] + im[k] * im[k];
                    const double h = k * binHz / hz, d = std::fabs(h - std::round(h)) * hz / binHz;
                    total += e;
                    if (k * binHz > 16000.0) high += e;
                    if (std::round(h) >= 1 && d <= 4) harm += e;
                }
                const double rms = std::sqrt(sum2 / kN);
                std::fprintf(f, "%3d %-14s p%-2d %5.0f: peak %6.1f rms %6.1f dc %5.2f click %5.3f inharm %5.1f above16k %6.1f dB\n", m,
                             studio::model_name(m), p, hz, 20 * std::log10(std::max(peak, 1e-9)),
                             20 * std::log10(std::max(rms, 1e-9)), rms > 1e-9 ? sum / kN / rms : 0.0, click,
                             total > 0 ? 100 * (1 - harm / total) : 0.0, 10 * std::log10(std::max(high / std::max(total, 1e-30), 1e-12)));
            }
        }
    }
    std::fclose(f);
    return 0;
}

int dump_synths(const char* path, bool moving = false) {
    FILE* f = std::fopen(path, "w");
    if (!f) return 1;
    for (int m : every_model()) {
        const int code = studio::preset_code(m, 0);
        if (code < 0) continue;
        const auto def = studio::preset_macros(code);
        studio::Synth synth;
        synth.start(code);
        synth.update(code, studio::default_synth_params());
        uint64_t h = 1469598103934665603ull;
        for (int i = 0; i < 48000; ++i) {
            if (moving && i % 64 == 0) {
                const double ph = static_cast<double>(i) / 48000.0;
                synth.update(studio::custom_code(m, static_cast<int>(127.5 + 127.5 * std::sin(6.283185307179586 * ph)),
                                                 static_cast<int>(127.5 + 127.5 * std::cos(6.283185307179586 * ph)), def[2]),
                             studio::default_synth_params());
            }
            const float v = synth.next(i < 24000 ? 220.f : 330.f, 48000.f);
            uint32_t bits;
            std::memcpy(&bits, &v, 4);
            h = (h ^ bits) * 1099511628211ull;
        }
        std::fprintf(f, "%3d %-22s %016llx\n", m, studio::model_name(m), static_cast<unsigned long long>(h));
    }
    std::fclose(f);
    return 0;
}

// `synthlab --dump-held <file> [first model] [last model]` (specs/free-savings.md item 5): every held sound that falls
// silent for good. Each preset held 10 s, then preset 0 with each macro and control at 0 and at 255. A sound that was
// heard and then stayed under -80 dBFS for 1.5 s is played on for 30 s more: "revives" if anything came back. "kept"
// where Synth::decayed() leaves it running. A line with "revives" and no "kept" is a lost sound; their count is the exit code.
int dump_held(const char* path, int first, int last) {
    FILE* f = std::fopen(path, "w");
    if (!f) return 1;
    int lost = 0;
    const auto hold = [&](int code, const studio::SynthParams& params, const char* what) {
        studio::Synth synth;
        synth.start(code);
        synth.update(code, params);
        bool heard = false;
        int quiet = 0, stop = -1, back = -1;
        float peak = 0;
        bool reported = false;
        for (int i = 0; i < (stop < 0 ? 480000 : stop + 1440000) && back < 0; ++i) {
            const float v = std::max(std::fabs(synth.next(220.f, 48000.f)), std::fabs(synth.right()));
            if (v >= 1e-4f) { heard = true; quiet = 0; if (stop >= 0) { back = i; peak = v; } else peak = std::max(peak, v); }
            else if (heard && ++quiet >= 72000 && stop < 0) stop = i;
            reported = reported || synth.decayed();
        }
        if (stop < 0 && !reported) return;
        const int m = studio::preset_model(code);
        std::fprintf(f, "%3d %-18s %-22s", m, studio::model_name(m), what);
        if (stop >= 0) std::fprintf(f, " stops %5.2f s", stop / 48000.0);
        if (back >= 0) std::fprintf(f, " revives %5.2f s", back / 48000.0);
        if (!reported) std::fprintf(f, " kept");
        if (reported && (back >= 0 || stop < 0)) { std::fprintf(f, " LOST"); ++lost; }
        std::fprintf(f, "\n");
        std::fflush(f);
    };
    for (int m : every_model()) {
        if (m < first || m > last || studio::synth_needs_strike(m)) continue;
        const auto* fs = studio::folder_synth(m);
        const studio::SynthParams base = studio::default_synth_params();
        char what[64];
        for (int p = 0; p < (fs ? fs->presetCount : 16); ++p) {
            const int code = studio::preset_code(m, p);
            if (code < 0) continue;
            std::snprintf(what, sizeof what, "preset %d", p);
            hold(code, base, what);
        }
        const int code = studio::preset_code(m, 0);
        if (code < 0) continue;
        const auto mac = studio::preset_macros(code);
        for (int v : {0, 255}) {
            for (int i = 0; i < studio::macro_count(m); ++i) {
                int mm[3] = {mac[0], mac[1], mac[2]};
                mm[i] = v;
                std::snprintf(what, sizeof what, "%.14s=%d", studio::macro_name(m, i), v);
                hold(studio::custom_code(m, mm[0], mm[1], mm[2]), base, what);
            }
            for (int i = 0; i < studio::synth_control_count(m); ++i) {
                const studio::SynthControl c = studio::synth_control(m, i);
                studio::SynthParams pp = base;
                pp[static_cast<size_t>(c.slot)] = v;
                std::snprintf(what, sizeof what, "%.14s=%d", c.name, v);
                hold(code, pp, what);
            }
        }
    }
    std::fprintf(f, "models %d-%d done, %d lost\n", first, last, lost);
    std::fclose(f);
    return lost ? 1 : 0;
}

// `synthlab --loudness <file> [<ROMS folder>]`: how loud each model plays at the default volume (synth-build-notes.md, Loudness).
// Its first four sounds, each C3 then C4 held 1 s (then 0.5 s of its own release, if it owns one), one voice at
// 48 kHz, every knob unset. Integrated loudness as ITU-R BS.1770 (K-weighted, 400 ms blocks every 100 ms, gated at
// -70 LUFS and 10 LU under the ungated mean), and the sample peak over every sound. Loudest first.
// One model's integrated LUFS and sample peak dBFS, as --loudness measures them; false when it has no sound.
bool model_loudness(int m, const char* roms_root, double& lufsOut, double& peakOut) {
    {
        const auto* fs = studio::folder_synth(m);
        if (fs && fs->rom && roms_root && *roms_root) {   // the user's ROMs, if any (as --audit)
            studio::RomReport rep;
            fs->rom->load(std::string(roms_root) + "/" + fs->rom->folder, rep);
        }
        std::vector<float> x;
        double peak = 0;   // over every sound, not only the four measured
        for (int p = 0; p < (fs ? fs->presetCount : 16); ++p) {
            const int code = studio::preset_code(m, p);
            if (code < 0) continue;
            for (const float hz : {130.81f, 261.63f}) {
                studio::Synth synth;
                synth.start(code);
                synth.update(code, studio::default_synth_params());
                const size_t from = x.size();
                for (int i = 0; i < 48000; ++i) x.push_back(synth.next(hz, 48000.f));
                synth.release();
                if (synth.owns_release())
                    for (int i = 0; i < 24000; ++i) x.push_back(synth.next(hz, 48000.f));
                for (size_t i = from; i < x.size(); ++i) peak = std::max(peak, double(std::fabs(x[i])));
                if (p >= 4) x.resize(from);
            }
        }
        if (x.empty()) return false;
        // K-weighting at 48 kHz (BS.1770-4): the head shelf, then the RLB high-pass.
        const double s[2][5] = {{1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585},
                                {1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621}};
        std::vector<double> k(x.size());
        double z[2][2] = {};
        for (size_t i = 0; i < x.size(); ++i) {
            double v = x[i];
            for (int st = 0; st < 2; ++st) {   // transposed direct form II
                const double y = s[st][0] * v + z[st][0];
                z[st][0] = s[st][1] * v - s[st][3] * y + z[st][1];
                z[st][1] = s[st][2] * v - s[st][4] * y;
                v = y;
            }
            k[i] = v * v;
        }
        std::vector<double> blocks;
        for (size_t b = 0; b + 19200 <= k.size(); b += 4800) {
            double sum = 0;
            for (size_t i = b; i < b + 19200; ++i) sum += k[i];
            blocks.push_back(sum / 19200);
        }
        auto lufs = [](double ms) { return -0.691 + 10 * std::log10(std::max(ms, 1e-30)); };
        auto gated_mean = [&](double gate) {
            double sum = 0; int n = 0;
            for (double b : blocks) if (lufs(b) > gate) { sum += b; ++n; }
            return n ? sum / n : 0.0;
        };
        const double rel = lufs(gated_mean(-70)) - 10;
        lufsOut = lufs(gated_mean(std::max(-70.0, rel)));
        peakOut = 20 * std::log10(std::max(peak, 1e-9));
    }
    return true;
}

int loudness(const char* path, const char* roms_root) {
    FILE* f = std::fopen(path, "w");
    if (!f) return 1;
    struct Row { double lufs, peak; int m; };
    std::vector<Row> rows;
    for (int m : every_model()) {
        Row r{0, 0, m};
        if (model_loudness(m, roms_root, r.lufs, r.peak)) rows.push_back(r);
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.lufs > b.lufs; });
    std::fprintf(f, "# synthlab --loudness: model, name, integrated LUFS (BS.1770, one voice), sample peak dBFS\n");
    for (const Row& r : rows)
        std::fprintf(f, "%3d %-22s %7.1f LUFS %6.1f dBFS\n", r.m, studio::model_name(r.m), r.lufs, r.peak);
    std::fclose(f);
    return 0;
}

// `synthlab --dump-model <model> <file>`: one model in depth, to prove an upgrade leaves its old sounds alone: a
// hash of every named sound (still, then macros moving as in --dump-moving), and, when its first two controls are
// choices (DX7: Bank x Voice), of every pair of them on the first sound.
int dump_model(int m, const char* path) {
    FILE* f = std::fopen(path, "w");
    if (!f) return 1;
    auto hash = [&](int code, const studio::SynthParams& params, bool moving) {
        const auto def = studio::preset_macros(code);
        studio::Synth synth;
        synth.start(code);
        synth.update(code, params);
        uint64_t h = 1469598103934665603ull;
        for (int i = 0; i < 48000; ++i) {
            if (moving && i % 64 == 0) {
                const double ph = static_cast<double>(i) / 48000.0;
                synth.update(studio::custom_code(m, static_cast<int>(127.5 + 127.5 * std::sin(6.283185307179586 * ph)),
                                                 static_cast<int>(127.5 + 127.5 * std::cos(6.283185307179586 * ph)), def[2]),
                             params);
            }
            const float v = synth.next(i < 24000 ? 220.f : 330.f, 48000.f);
            uint32_t bits;
            std::memcpy(&bits, &v, 4);
            h = (h ^ bits) * 1099511628211ull;
        }
        return static_cast<unsigned long long>(h);
    };
    const auto* fs = studio::folder_synth(m);
    const int presets = fs ? fs->presetCount : 16;
    for (int p = 0; p < presets; ++p) {
        const int code = studio::preset_code(m, p);
        if (code < 0) continue;
        std::fprintf(f, "preset %2d %016llx %016llx\n", p, hash(code, studio::default_synth_params(), false),
                     hash(code, studio::default_synth_params(), true));
    }
    if (fs && fs->controlCount >= 2 && fs->controls[0].choices > 0 && fs->controls[1].choices > 0) {
        const int a = fs->controls[0].choices, b = fs->controls[1].choices;
        for (int i = 0; i < a; ++i)
            for (int j = 0; j < b; ++j) {
                studio::SynthParams params = studio::default_synth_params();
                params[0] = (i * 256 + 128) / a;   // the middle of choice i
                params[1] = (j * 256 + 128) / b;
                std::fprintf(f, "choice %2d %2d %016llx\n", i, j, hash(studio::preset_code(m, 0), params, false));
            }
    }
    // Every control at its default, at its far end and at its middle, on the first sound: two notes (220 Hz, then 330 Hz struck
    // at 0.5 s), so a control that acts between notes (a glide, a legato) shows too. "same" marks a dead one.
    if (fs) {
        auto two_notes = [&](const studio::SynthParams& params, float& peak) {
            const int code = studio::preset_code(m, 0);
            studio::Synth synth;
            synth.start(code);
            synth.update(code, params);
            uint64_t h = 1469598103934665603ull;
            peak = 0.f;
            for (int i = 0; i < 48000; ++i) {
                if (i == 24000) { synth.start(code); synth.update(code, params); }
                const float v = synth.next(i < 24000 ? 220.f : 330.f, 48000.f);
                peak = std::max(peak, std::fabs(v));
                uint32_t bits;
                std::memcpy(&bits, &v, 4);
                h = (h ^ bits) * 1099511628211ull;
            }
            return static_cast<unsigned long long>(h);
        };
        float peak = 0.f;
        const unsigned long long ref = two_notes(studio::default_synth_params(), peak);
        std::fprintf(f, "default %016llx peak %.3f\n", ref, peak);
        for (int c = 0; c < fs->controlCount; ++c)
            for (const int value : {fs->controls[c].def >= 128 ? 0 : 255, 128}) {
                if (value == fs->controls[c].def) continue;
                studio::SynthParams params = studio::default_synth_params();
                params[static_cast<size_t>(c)] = value;
                const unsigned long long h = two_notes(params, peak);
                std::fprintf(f, "control %2d %-16s %3d %016llx peak %.3f%s\n", c, fs->controls[c].name, value, h, peak,
                             h == ref ? " same" : "");
            }
    }
    std::fclose(f);
    return 0;
}

// `synthlab --bench <file>`: the CPU reference for the optimisation work (ROADMAP Optimisation 13-16). Every built-in
// model's first preset, one voice at 220 Hz, as a percentage of one core at 48 kHz: "still" (macros parked) and
// "moving" (macros A and B sweeping end to end every 2 s, the way a MOD or an XY drag moves them). The best of three
// half seconds, so a busy moment on the computer doesn't count. Then each device of the CPU limiter: its load for one
// voice and how many of the app's 8 voices fit under 100 % (the limiter's own estimate: the PC's time x cpuFactor).
// ── Synth voices on spare cores (specs/synth-cores.md) ──
// One offline render of an 8-track song, one synth model per track, four notes a bar for four bars, with `helpers`
// helper threads. A fresh thread, engine and host each time, and stmlib's shared generator reseeded, so every render
// starts from the same state. Returns the WAV's bytes (empty on failure) and the render's wall time.
static CoresRender cores_render(const std::vector<int>& models, int helpers, const std::string& path,
                                const std::function<void(AudioEngine&)>& setup) {
    CoresRender out;
    std::thread([&] {
        stmlib::Random::Seed(0x21);   // its value at program start
        auto engine = std::make_unique<AudioEngine>();
        engine->setSynthHelpers(helpers);
        if (setup) setup(*engine);
        {
            SongcoreHost host(engine.get(), 48000);
            host.new_project();
            songcore::Project& p = host.edit_project();
            for (int t = 0; t < 8 && t < static_cast<int>(models.size()); ++t) {
                if (!host.load_sample(t, studio::uri(studio::preset_code(models[static_cast<size_t>(t)], 0)))) return;
                songcore::Phrase& ph = p.phrases[static_cast<size_t>(t)];
                static const int kPitches[4] = {0, 7, 3, 10};
                for (int s = 0; s < 4; ++s) {
                    songcore::PhraseStep& st = ph.steps[static_cast<size_t>(s * 4)];
                    st.note = songcore::Note{kPitches[(s + t) % 4], 3 + t % 2};
                    st.instrument = t;
                }
                p.chains[static_cast<size_t>(t)].phraseRefs[0] = t;
                p.tracks[static_cast<size_t>(t)].chainRefs = {t, t, t, t};
            }
            const auto t0 = std::chrono::steady_clock::now();
            const songcore::RenderStats st = host.render_song_to_wav(path);
            out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            if (!st.ok) return;
        }
        engine->setSynthHelpers(0);
        if (FILE* f = std::fopen(path.c_str(), "rb")) {
            char buf[65536];
            size_t n;
            while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.wav.insert(out.wav.end(), buf, buf + n);
            std::fclose(f);
        }
    }).join();
    return out;
}

// `synthlab --cores <log>`: three 8-track songs (own synths with Mutable ones, own synths only, Mutable only), each
// rendered with 0, 1, 2 helpers and as many as there are spare cores; every render must equal the first bit for bit.
// Logs each render's time and the speed against no helpers. Also proves the rule the split rests on: rendering any
// of our own models leaves stmlib's generator untouched (studio::uses_shared_random). Exit code 1 on any failure.
int cores_test(const char* path) {
    FILE* f = std::fopen(path, "w");
    if (!f) return 1;
    bool ok = true;
    // The rule: every model counted as not sharing (at factory settings, where Braids' DRIFT is off) must never move
    // the generator, still or with macros moving.
    int freeModels = 0;
    for (int m = 0; m < studio::model_count(); ++m) {
        const int code = studio::preset_code(m, 0);
        if (code < 0 || studio::draws_shared_random(code, studio::default_synth_params())) continue;
        ++freeModels;
        const auto def = studio::preset_macros(code);
        studio::Synth synth;
        const uint32_t before = stmlib::Random::state();
        synth.start(code);
        synth.update(code, studio::default_synth_params());
        for (int i = 0; i < 96000; ++i) {
            if (i % 64 == 0) {
                const double ph = static_cast<double>(i) / 48000.0;
                synth.update(studio::custom_code(m, static_cast<int>(127.5 + 127.5 * std::sin(6.283185307179586 * ph)),
                                                 static_cast<int>(127.5 + 127.5 * std::cos(6.283185307179586 * ph)), def[2]),
                             studio::default_synth_params());
            }
            synth.next(i < 48000 ? 110.f : 440.f, 48000.f);
        }
        if (stmlib::Random::state() != before) {
            std::fprintf(f, "FAIL %3d %s draws on stmlib::Random: correct studio::draws_shared_random\n", m, studio::model_name(m));
            ok = false;
        }
    }
    std::fprintf(f, "%s: the %d models counted free leave stmlib::Random alone\n", ok ? "PASS" : "FAIL", freeModels);

    const int spare = std::clamp(pt::HelperPool::cores() - 1, 1, MAX_VOICES - 1);
    std::fprintf(f, "# %d cores reported; renders of 4 bars at 128 BPM, offline, wall time\n", pt::HelperPool::cores());
    struct Song { const char* name; std::vector<int> models; };
    const Song songs[] = {
        {"mixed", {94, 118, 119, 102, studio::kDcoPolyModel, 78, 72, 0}},   // clouds, SP MORPH, CHOIR, SUPER SAW, DCO, E, R, P
        {"own synths only", {94, 118, 119, 102, studio::kDcoPolyModel, studio::kSidChipModel, 113, 101}},
        {"Mutable only", {78, 72, 0, 2, 24, 79, 73, 19}},       // E, R, Plaits VCF free, DX, Braids CSAW free, E, R, P STRING
        {"Plaits/Braids", {0, 8, 10, 13, 24, 25, 33, 39}},     // engines and shapes that never draw on it
    };
    const std::string tmp = std::filesystem::temp_directory_path().u8string() + "/synthlab-cores";
    for (const Song& s : songs) {
        std::vector<int> counts = {0, 1, 2};
        if (spare > 2) counts.push_back(spare);
        CoresRender ref;
        for (int h : counts) {
            double best = 1e9;
            CoresRender r;
            for (int run = 0; run < 3; ++run) {   // the best of three: the machine's other work is noise
                r = cores_render(s.models, h, tmp + std::to_string(h) + ".wav");
                best = std::min(best, r.seconds);
            }
            if (r.wav.empty()) { std::fprintf(f, "FAIL %s: no render with %d helpers\n", s.name, h); ok = false; continue; }
            if (h == 0) { ref = r; ref.seconds = best; }
            const bool same = r.wav == ref.wav;
            ok = ok && same;
            std::fprintf(f, "%s %-16s helpers %d: %.3f s  x%.2f  %s\n", same ? "PASS" : "FAIL", s.name, h, best,
                         ref.seconds > 0 ? ref.seconds / best : 0.0, same ? "bit-identical" : "DIFFERS from no helpers");
        }
    }
    std::fprintf(f, "%s\n", ok ? "ALL PASS" : "FAILED");
    std::fclose(f);
    return ok ? 0 : 1;
}

// The instrument effects rack's cost (specs/instrument-effects.md): one rack (one track) running each effect in each
// mode on a sound that never stops, as % of one PC core at 48 kHz (the best of three half seconds), with the
// estimates for an RG505 and a Miyoo Mini; then all 4 slots full. An instrument on 8 tracks runs 8 racks.
void bench_rack(FILE* f) {
    std::vector<float> loop(2 * 24000);
    for (int i = 0; i < 24000; ++i) {
        const float a = static_cast<float>(std::fmod(i * 220.0 / 48000.0, 1.0)) - .5f;
        loop[static_cast<size_t>(2 * i)] = .5f * a;
        loop[static_cast<size_t>(2 * i + 1)] = .4f * a;
    }
    auto cost = [&](const fxrack::Settings& set) {
        fxrack::Rack r;
        r.set(set);
        std::vector<float> x = loop;
        rack_run(r, x);   // warm-up: the first blocks' set-up
        double best = 1e9;
        for (int k = 0; k < 3; ++k) {
            x = loop;
            const auto t0 = std::chrono::steady_clock::now();
            rack_run(r, x);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        return best / 0.5 * 100.0;
    };
    std::fprintf(f, "# instrument effects rack: one rack (one track), %% of one PC core at 48 kHz; RG505 PERFORMANCE x%.0f, Miyoo Mini x%.0f (estimates)\n",
                 lab::device(3).cpuFactor, lab::device(8).cpuFactor);
    std::fprintf(f, "%-14s %-12s %8s %8s %8s\n", "effect", "mode", "pc%", "rg505%", "miyoo%");
    auto line = [&](const char* e, const char* m, double c) {
        std::fprintf(f, "%-14s %-12s %8.3f %8.2f %8.1f\n", e, m, c, c * lab::device(3).cpuFactor, c * lab::device(8).cpuFactor);
        std::fflush(f);
    };
    line("EMPTY", "", cost(fxrack::Settings{}));
    for (int e = 1; e < fxrack::kInstrumentEffects; ++e)
        for (int m = 0; m < std::max(1, fxrack::mode_count(e)); ++m) line(fxrack::effect_name(e), fxrack::mode_name(e, m), cost(rack_of({fx_slot(e, m)})));
    line("4 SLOTS", "DIS+CHO+DLY+REV", cost(rack_of({fx_slot(fxrack::DISTORTION), fx_slot(fxrack::CHORUS), fx_slot(fxrack::DELAY), fx_slot(fxrack::REVERB)})));
    line("4 SLOTS", "FLT+CMP+PHA+REV", cost(rack_of({fx_slot(fxrack::FILTER, 4), fx_slot(fxrack::COMPRESSOR, 1), fx_slot(fxrack::PHASER), fx_slot(fxrack::REVERB, 2)})));
}

int bench(const char* path) {
    FILE* f = std::fopen(path, "w");
    if (!f) return 1;
    const int devices[] = {0, 3, 8};   // UNLIMITED, RG505 PERFORMANCE, Miyoo Mini
    std::fprintf(f, "# synthlab --bench: one voice, %% of one PC core at 48 kHz; device = PC x cpuFactor (an estimate)\n");
    std::fprintf(f, "%-3s %-22s %8s %8s", "#", "model", "still%", "moving%");
    for (int d : devices) std::fprintf(f, " | %-14.14s %6s %5s", lab::device(d).name, "load%", "fit");
    std::fprintf(f, "\n");
    for (int m : every_model()) {
        const int code = studio::preset_code(m, 0);
        if (code < 0) continue;
        const auto def = studio::preset_macros(code);
        double cost[2];
        for (int moving = 0; moving < 2; ++moving) {
            studio::Synth synth;
            synth.start(code);
            synth.update(code, studio::default_synth_params());
            volatile float sink = 0.f;
            int64_t frame = 0;
            auto run = [&](int n) {
                for (int i = 0; i < n; ++i, ++frame) {
                    if (moving && frame % 64 == 0) {   // a MOD's rate: a new value every 64 samples
                        const double ph = static_cast<double>(frame % 96000) / 96000.0;
                        const int a = static_cast<int>(127.5 + 127.5 * std::sin(6.283185307179586 * ph));
                        const int b = static_cast<int>(127.5 + 127.5 * std::cos(6.283185307179586 * ph));
                        synth.update(studio::custom_code(m, a, b, def[2]), studio::default_synth_params());
                    }
                    sink = sink + synth.next(220.f, 48000.f);
                }
            };
            run(2400);   // past the first blocks' set-up
            double seconds = 1e9;
            for (int r = 0; r < 3; ++r) {
                const auto t0 = std::chrono::steady_clock::now();
                run(24000);
                seconds = std::min(seconds, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
            cost[moving] = seconds / 0.5 * 100.0;
        }
        std::fprintf(f, "%3d %-22s %8.3f %8.3f", m, studio::model_name(m), cost[0], cost[1]);
        for (int d : devices) {
            const double factor = lab::device(d).cpuFactor > 0 ? lab::device(d).cpuFactor : 1.0;
            const double load = std::max(cost[0], cost[1]) * factor;
            std::fprintf(f, " | %-14s %6.1f %5d", "", load, std::clamp(static_cast<int>(100.0 / std::max(load, 1e-6)), 0, lab::kAppVoices));
        }
        std::fprintf(f, "\n");
        std::fflush(f);
    }
    bench_rack(f);
    std::fclose(f);
    return 0;
}

// `synthlab --profile <model> <moving 0|1> <file>`: where one voice of a model spends its time. A sampler stops the
// rendering thread about every millisecond for 4 s and notes where it is; then each spot is named by function and by
// source line (needs a build with debug info: shell/build-prof, the Release flags plus /Zi and /DEBUG).
int profile(int model, bool moving, const char* path) {
    FILE* f = std::fopen(path, "w");
    if (!f) return 1;
    const int code = studio::preset_code(model, 0);
    if (code < 0) return 1;
    std::atomic<bool> done{false};
    std::atomic<int64_t> frames{0};
    std::thread worker([&] {
        const auto def = studio::preset_macros(code);
        studio::Synth synth;
        synth.start(code);
        synth.update(code, studio::default_synth_params());
        volatile float sink = 0.f;
        int64_t frame = 0;
        while (!done.load(std::memory_order_relaxed)) {
            for (int i = 0; i < 4800; ++i, ++frame) {
                if (moving && frame % 64 == 0) {
                    const double ph = static_cast<double>(frame % 96000) / 96000.0;
                    synth.update(studio::custom_code(model, static_cast<int>(127.5 + 127.5 * std::sin(6.283185307179586 * ph)),
                                                     static_cast<int>(127.5 + 127.5 * std::cos(6.283185307179586 * ph)), def[2]),
                                 studio::default_synth_params());
                }
                sink = sink + synth.next(220.f, 48000.f);
            }
            frames.store(frame, std::memory_order_relaxed);
        }
    });
    HANDLE h = worker.native_handle();
    std::unordered_map<DWORD64, int> hits;
    int total = 0;
    timeBeginPeriod(1);
    SDL_Delay(200);
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(4);
    while (std::chrono::steady_clock::now() < end) {
        if (SuspendThread(h) != static_cast<DWORD>(-1)) {
            CONTEXT ctx{};
            ctx.ContextFlags = CONTEXT_CONTROL;
            if (GetThreadContext(h, &ctx)) { ++hits[ctx.Rip]; ++total; }
            ResumeThread(h);
        }
        Sleep(1);
    }
    timeEndPeriod(1);
    done = true;
    worker.join();
    HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(proc, nullptr, TRUE);
    std::map<std::string, int> byFunc, byLine;
    for (const auto& [addr, n] : hits) {
        char buf[sizeof(SYMBOL_INFO) + 512] = {};
        auto* sym = reinterpret_cast<SYMBOL_INFO*>(buf);
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 500;
        DWORD64 disp = 0;
        const std::string fn = SymFromAddr(proc, addr, &disp, sym) ? std::string(sym->Name) : "?";
        byFunc[fn] += n;
        IMAGEHLP_LINE64 line{};
        line.SizeOfStruct = sizeof(line);
        DWORD ld = 0;
        if (SymGetLineFromAddr64(proc, addr, &ld, &line)) {
            std::string file = line.FileName;
            const size_t cut = file.find("source");
            byLine[(cut == std::string::npos ? file : file.substr(cut + 7)) + ":" + std::to_string(line.LineNumber)] += n;
        } else byLine["? " + fn] += n;
    }
    SymCleanup(proc);
    auto top = [&](const char* title, const std::map<std::string, int>& m, int count) {
        std::vector<std::pair<int, std::string>> v;
        for (const auto& [k, n] : m) v.push_back({n, k});
        std::sort(v.rbegin(), v.rend());
        std::fprintf(f, "\n%s\n", title);
        for (int i = 0; i < count && i < static_cast<int>(v.size()); ++i)
            std::fprintf(f, "%6.2f%%  %s\n", 100.0 * v[size_t(i)].first / std::max(1, total), v[size_t(i)].second.c_str());
    };
    std::fprintf(f, "%s (%d), %s, %d samples, %.1f x real time\n", studio::model_name(model), model, moving ? "macros moving" : "still", total,
                 static_cast<double>(frames.load()) / 48000.0 / 4.2);
    top("by function", byFunc, 25);
    top("by line", byLine, 40);
    std::fclose(f);
    return 0;
}

// `synthlab --dead-knobs <file>`: every built-in model's controls (macros and parameters, hidden ones included),
// each moved from its default to both ends; a line for each that changes nothing in two seconds of a note.
int dead_knobs(const char* path) {
    FILE* f = std::fopen(path, "w");
    if (!f) return 1;
    auto render = [](int code, const int* macros, const studio::SynthParams& pp) {
        std::vector<float> out(96000);
        const int custom = studio::custom_code(studio::preset_model(code), macros[0], macros[1], macros[2]);
        studio::Synth synth;
        synth.start(custom);
        synth.update(custom, pp);
        for (int i = 0; i < 96000; ++i) out[static_cast<size_t>(i)] = synth.next(220.f, 48000.f);
        return out;
    };
    auto differs = [](const std::vector<float>& a, const std::vector<float>& b) {
        double d = 0;
        for (size_t i = 0; i < a.size(); ++i) d += std::fabs(a[i] - b[i]);
        return d > 0.5;
    };
    for (int m = 0; m < studio::model_count(); ++m) {
        const int code = studio::preset_code(m, 0);
        if (code < 0) continue;
        const auto mac = studio::preset_macros(code);
        int macros[3] = {mac[0], mac[1], mac[2]};
        const studio::SynthParams base = studio::default_synth_params();
        const auto ref = render(code, macros, base);
        for (int i = 0; i < studio::macro_count(m); ++i) {
            bool any = false;
            for (int v : {0, 255}) { int mm[3] = {macros[0], macros[1], macros[2]}; mm[i] = v; any = any || differs(ref, render(code, mm, base)); }
            if (!any) std::fprintf(f, "%3d %-22s macro %c %s\n", m, studio::model_name(m), 'A' + i, studio::macro_name(m, i));
        }
        for (int i = 0; i < studio::synth_control_count(m); ++i) {
            const studio::SynthControl c = studio::synth_control(m, i);
            bool any = false;
            for (int v : {0, 255}) { studio::SynthParams pp = base; pp[static_cast<size_t>(c.slot)] = v; any = any || differs(ref, render(code, macros, pp)); }
            if (!any) std::fprintf(f, "%3d %-22s slot %2d %s\n", m, studio::model_name(m), c.slot, c.name);
        }
    }
    std::fclose(f);
    return 0;
}

// `synthlab --sound-report <file>`: the built-in banks' numbers for specs/built-in-sounds-notes.md: size, presets, curated
// sounds, skipped lines; then every curated sound loaded as the app loads it (one preset cut out of the bank, then
// tsf_load_memory, as AudioEngine::parseSoundfont), timed, with the memory it holds (the process's private bytes
// while it is loaded). SF3 decodes its samples here: the slowest is what a handheld waits for, several times longer.
int sound_report(const char* out) {
    std::FILE* f = std::fopen(out, "w");
    if (!f) return 1;
    const std::string dir = pt::ui::default_app_root() + "/" + songcore::BUILTIN_SOUNDS_FOLDER;
    const lab::SoundCatalog c = lab::scan_sounds(dir);
    std::fprintf(f, "Built-in sounds in %s: %d banks, %d sounds\n", dir.c_str(), static_cast<int>(c.banks.size()),
                 static_cast<int>(c.sounds.size()));
    for (const std::string& p : c.problems) std::fprintf(f, "skipped: %s\n", p.c_str());
    auto privateBytes = [] {
        PROCESS_MEMORY_COUNTERS_EX m{};
        GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m);
        return static_cast<double>(m.PrivateUsage);
    };
    for (const lab::SoundBank& b : c.banks) {
        const std::string path = dir + "/" + b.file;
        double total = 0, slowest = 0, memTotal = 0, memMost = 0;
        std::string slowName, bigName;
        int n = 0, failed = 0;
        for (const lab::Sound& s : c.sounds) {
            if (s.bankFile != b.file || s.all) continue;
            const double before = privateBytes();
            const auto t0 = std::chrono::steady_clock::now();
            std::vector<uint8_t> trimmed;
            tsf* h = pt::sf_build_trimmed_font(path.c_str(), s.sfBank, s.sfPreset, trimmed) && trimmed.size() < 0x7FFFFFFF
                         ? tsf_load_memory(trimmed.data(), static_cast<int>(trimmed.size())) : nullptr;
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            std::vector<uint8_t>().swap(trimmed);
            const double mb = (privateBytes() - before) / 1048576.0;
            if (!h) { ++failed; std::fprintf(f, "  FAILED %s %d:%d %s\n", b.file.c_str(), s.sfBank, s.sfPreset, s.name.c_str()); continue; }
            tsf_close(h);
            ++n;
            total += ms;
            memTotal += mb;
            if (ms > slowest) { slowest = ms; slowName = s.name; }
            if (mb > memMost) { memMost = mb; bigName = s.name; }
        }
        std::fprintf(f, "\n%s (tag %s): %.1f MB, %d presets, %d curated (+ All patches)\n", b.file.c_str(), b.tag.c_str(),
                     b.bytes / 1048576.0, static_cast<int>(b.presets.size()), b.curated);
        if (n) std::fprintf(f, "  load: %.0f ms average, slowest %.0f ms (%s); memory: %.2f MB average, most %.2f MB (%s); %d failed\n",
                            total / n, slowest, slowName.c_str(), memTotal / n, memMost, bigName.c_str(), failed);
    }
    std::fclose(f);
    return 0;
}

// `synthlab --sf-compare <folder>`: one note (C4, velocity 100, 2 s) of a bank's presets through tsf, from the one-preset
// font the app loads (sf_build_trimmed_font) and from the whole bank: peak and RMS of each, and the WAVs.
// Arguments after the folder: <bank file> <bank:preset>... (banks in Sounds/Built-in).
int sf_compare(int argc, char** argv) {
    const std::string out = argv[2];
    std::FILE* f = std::fopen((out + "/compare.txt").c_str(), "w");
    if (!f) return 1;
    const std::string dir = pt::ui::default_app_root() + "/" + songcore::BUILTIN_SOUNDS_FOLDER;
    std::string bank;
    for (int a = 3; a < argc; ++a) {
        int b = 0, pr = 0;
        if (std::sscanf(argv[a], "%d:%d", &b, &pr) != 2) { bank = argv[a]; continue; }
        const std::string path = dir + "/" + bank;
        for (int way = 0; way < 2; ++way) {
            std::vector<uint8_t> trimmed;
            tsf* h = way == 0 ? (pt::sf_build_trimmed_font(path.c_str(), b, pr, trimmed) ? tsf_load_memory(trimmed.data(), static_cast<int>(trimmed.size())) : nullptr)
                              : tsf_load_filename(path.c_str());
            if (!h) { std::fprintf(f, "%s %d:%d %s: no font\n", bank.c_str(), b, pr, way ? "whole" : "trimmed"); continue; }
            tsf_set_output(h, TSF_STEREO_INTERLEAVED, 48000, 0.f);
            const int idx = tsf_get_presetindex(h, b, pr);
            tsf_note_on(h, idx, 60, 100.f / 127.f);
            std::vector<float> buf(2 * 96000);
            tsf_render_float(h, buf.data(), 96000, 0);
            double peak = 0, sum = 0;
            std::vector<float> l(96000), r(96000);
            for (int i = 0; i < 96000; ++i) {
                l[i] = buf[2 * i]; r[i] = buf[2 * i + 1];
                peak = std::max(peak, static_cast<double>(std::max(std::fabs(l[i]), std::fabs(r[i]))));
                sum += l[i] * l[i] + r[i] * r[i];
            }
            const double rms = std::sqrt(sum / (2 * 96000));
            std::fprintf(f, "%-24s %3d:%-3d %-7s idx %3d peak %7.4f (%6.1f dB) rms %7.4f (%6.1f dB)\n", bank.c_str(), b, pr, way ? "whole" : "trimmed",
                         idx, peak, 20 * std::log10(std::max(peak, 1e-9)), rms, 20 * std::log10(std::max(rms, 1e-9)));
            songcore::write_wav(fmt("%s/%s-%d-%d-%s.wav", out.c_str(), bank.c_str(), b, pr, way ? "whole" : "trimmed"), l, r, 48000);
            tsf_close(h);
        }
    }
    std::fclose(f);
    return 0;
}

int main(int argc, char** argv) {
    if (!tw_synth_clavinet::set_bank(ptshell::read_asset("content/clav.bank")))
        std::printf("CLAVINET: content/clav.bank is missing or damaged - its notes stay silent\n");
    // The showroom tools (specs/showroom.md): offline, no window, no Lab settings.
    if (argc > 2 && std::strcmp(argv[1], "--catalog") == 0) {
        showroom::LabInfo info;
        info.models = every_model();
        info.family = [](int m) { return std::string(family_of(m)); };
        info.group = [](int m) { return std::string(list_group(m)); };
        info.synth = [](int m) { const char* n = merged_name(m); return std::string(n ? n : ""); };
        info.cpu = [](int m) { return measure_cpu(m); };
        const std::string roms = showroom::roms_root();
        info.loudness = [roms](int m, double& l, double& p) { return model_loudness(m, roms.c_str(), l, p); };
        return showroom::catalog(argv[2], info);
    }
    if (argc > 3 && std::strcmp(argv[1], "--render-song") == 0) return showroom::render_song(argv[2], argv[3]);
    if (argc > 2 && std::strcmp(argv[1], "--measure") == 0) return showroom::measure(argv[2], argc > 3 ? argv[3] : nullptr);
    if (argc > 3 && std::strcmp(argv[1], "--sf-compare") == 0) return sf_compare(argc, argv);
    if (argc > 2 && std::strcmp(argv[1], "--sound-report") == 0) return sound_report(argv[2]);
    if (argc > 2 && std::strcmp(argv[1], "--dump-synths") == 0) return dump_synths(argv[2]);
    if (argc > 2 && std::strcmp(argv[1], "--dump-held") == 0) return dump_held(argv[2], argc > 3 ? std::atoi(argv[3]) : 0, argc > 4 ? std::atoi(argv[4]) : 255);
    if (argc > 2 && std::strcmp(argv[1], "--loudness") == 0) return loudness(argv[2], argc > 3 ? argv[3] : nullptr);
    if (argc > 2 && std::strcmp(argv[1], "--audit") == 0) return audit_synths(argv[2], argc > 3 ? argv[3] : nullptr);
    if (argc > 3 && std::strcmp(argv[1], "--fm-compare") == 0) return fm_compare(argv[2], argv[3]);
    if (argc > 2 && std::strcmp(argv[1], "--dead-knobs") == 0) return dead_knobs(argv[2]);
    if (argc > 2 && std::strcmp(argv[1], "--bench") == 0) return bench(argv[2]);
    if (argc > 2 && std::strcmp(argv[1], "--bench-rack") == 0) {   // the rack's part of --bench alone
        FILE* f = std::fopen(argv[2], "w");
        if (!f) return 1;
        bench_rack(f);
        std::fclose(f);
        return 0;
    }
    if (argc > 2 && std::strcmp(argv[1], "--cores") == 0) return cores_test(argv[2]);
    if (argc > 3 && std::strcmp(argv[1], "--cores-render") == 0)   // <helpers> <wav>: the --cores "mixed" song, once
        return cores_render({94, 118, 119, 102, studio::kDcoPolyModel, 78, 72, 0}, std::atoi(argv[2]), argv[3]).wav.empty() ? 1 : 0;
    if (argc > 4 && std::strcmp(argv[1], "--profile") == 0) return profile(std::atoi(argv[2]), std::atoi(argv[3]) != 0, argv[4]);
    if (argc > 2 && std::strcmp(argv[1], "--dump-moving") == 0) return dump_synths(argv[2], true);
    if (argc > 3 && std::strcmp(argv[1], "--dump-model") == 0) return dump_model(std::atoi(argv[2]), argv[3]);
    if (argc > 1 && std::strcmp(argv[1], "--cpu-table") == 0) return cpu_table(argc > 2 ? argv[2] : nullptr);
    const bool check = argc > 1 && std::strcmp(argv[1], "--check") == 0;
    if (argc > 2 && std::strcmp(argv[1], "--scan") == 0) {
        // --scan <folder>: which .mid files under it the Lab's reader refuses (one per line), then the counts.
        int ok = 0, bad = 0;
        for (const auto& e : std::filesystem::recursive_directory_iterator(std::filesystem::u8path(argv[2]))) {
            if (!e.is_regular_file()) continue;
            const auto ext = e.path().extension().u8string();
            if (ext != ".mid" && ext != ".midi") continue;
            lab::MidiFile mf;
            if (lab::read_midi_file(e.path().u8string(), mf) && !mf.events.empty()) ++ok;
            else { ++bad; std::printf("REFUSED %s\n", e.path().u8string().c_str()); }
        }
        std::printf("%d read, %d refused\n", ok, bad);
        return bad ? 1 : 0;
    }
    // --shot <folder>: draws the accordion (notes, then chords) in a hidden window, saves both as BMP, quits.
    // --shot <folder> [file.mid [seconds]]: with a MIDI file, also plays it and saves midi.bmp of the parts table after
    // the given seconds (4 by default).
    // --shot-synths <folder>: the Synth tab of a set of synths, each with a note playing, as synth-<number>.bmp, then
    // the Instrument tab as instrument.bmp; quits. Run with SDL_AUDIODRIVER=disk to keep it silent.
    const std::string synthShotDir = argc > 2 && std::strcmp(argv[1], "--shot-synths") == 0 ? argv[2] : "";
    const std::string shotDir = argc > 2 && std::strcmp(argv[1], "--shot") == 0 ? argv[2] : "";
    // --shot-sounds <folder>: the Sound tab in a hidden window: a Winds sound loading, loaded (Tone down, a note held), the
    // categories, a missing bank, SOUNDFONT FILE.
    const std::string soundShotDir = argc > 2 && std::strcmp(argv[1], "--shot-sounds") == 0 ? argv[2] : "";
    // --shot-groups <folder>: the synth list by purpose group as groups.bmp (a hidden, tall window), and the app's model
    // picker drawn by its own code, one picture a group, as picker-<n>.bmp (this build has the Lab's candidates too).
    const std::string groupsShotDir = argc > 2 && std::strcmp(argv[1], "--shot-groups") == 0 ? argv[2] : "";
    const std::string shotMidi = !shotDir.empty() && argc > 3 ? argv[3] : "";
    const Uint32 shotWaitMs = argc > 4 ? static_cast<Uint32>(std::clamp(std::atoi(argv[4]), 1, 600)) * 1000u : 4000u;
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) return 1;

    // ⚠️ Heap: AudioEngine's scratch buffers blow a 1 MB stack (as in the app's main.cpp).
    auto engine = std::make_unique<AudioEngine>();
    SdlAudioEngine audio(engine.get());
    if (!audio.openStream()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Synth Lab", "No audio output could be opened.", nullptr);
        SDL_Quit();
        return 1;
    }
    engine->onResumeRequested = [&audio] { audio.resumeStream(); };

    const std::string root = pt::ui::default_app_root();
    studio::set_data_root(root);   // the folder synths' data files; the Lab reads ROMs itself (roms.h)
    pt::ui::StdFileSystem fs(root);
    Lab lab;
    {
        // The host lives in a block so it is gone before the stream closes (host.h).
        SongcoreHost host(engine.get(), audio.sampleRate());
        host.set_app_root(root);
        host.new_project();
        lab.newSong = host.project();
        lab.engine = engine.get();
        engine->studioVisualTap.store(true, std::memory_order_relaxed);   // the big animation draws the voices
        lab.audio = &audio;
        lab.host = &host;
        lab.fs = &fs;
        CreateDirectoryW(widen(root + "/SynthLab").c_str(), nullptr);
        lab.settingsPath = root + "/SynthLab/synthlab.ini";
        lab::load_settings(lab.settingsPath, lab.set);
        lab.setsDir = root + "/SynthLab/chord-sets";
        lab.pick_set(lab.set.accChordSet);   // a missing user set: In key
        if (!lab.set.midiIn.empty()) lab.open_midi(lab.set.midiIn);
        lab.player.outGain = std::pow(10.f, lab.set.outputDb / 20.f);
        lab.apply_cores();
        lab.scaleRoot = lab.set.scaleRoot;
        lab.scale = std::clamp(lab.set.scale, 0, static_cast<int>(Lab::scales().size()) - 1);
        if (!lab.set.audioOut.empty()) lab.set_audio_out(lab.set.audioOut);
        apply_pad_map(lab.set);
        lab.attach_racks();
        lab.midiIn.set_sink(&host.midi_in_sink());
        lab.player.sink = &host.midi_in_sink();
        lab.player.pianoSounding = &lab.sounding;
        lab.load_soundfont();
        lab.soundsDir = root + "/" + songcore::BUILTIN_SOUNDS_FOLDER;
        lab.appRoot = root;
        lab.roms.start(lab.set.romsDir.empty() ? root + "/ROMS" : lab.set.romsDir);
        lab.sounds = lab::scan_sounds(lab.soundsDir);
        if (std::FILE* log = std::fopen((root + "/SynthLab/sounds-log.txt").c_str(), "w")) {
            std::fprintf(log, "Built-in sounds in %s: %d banks, %d sounds\n", lab.soundsDir.c_str(),
                         static_cast<int>(lab.sounds.banks.size()), static_cast<int>(lab.sounds.sounds.size()));
            for (const std::string& p : lab.sounds.problems) std::fprintf(log, "skipped: %s\n", p.c_str());
            std::fclose(log);
        }
        if (argc > 1 && !check) lab.load_midi(argv[1]);   // a .mid dropped on the exe
        // A and B start as the first synth's first preset.
        for (int i = 0; i < 2; ++i) {
            lab.active = i;
            lab.pick_model(0, 0);
        }
        lab.active = 0;
        if (check) {
            const int rc = run_check(lab, root);
            audio.closeStream();
            return rc;
        }

        SDL_Window* window = SDL_CreateWindow("TrackWerk Synth Lab", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                              groupsShotDir.empty() ? 1400 : 420, !groupsShotDir.empty() ? 4600 : synthShotDir.empty() ? 900 : 2600,
                                              SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI |
                                              (shotDir.empty() && synthShotDir.empty() && soundShotDir.empty() && groupsShotDir.empty() ? 0 : SDL_WINDOW_HIDDEN));
        if (!shotDir.empty()) lab.set.layout = 1;   // not saved
        int shotFrame = 0;
        std::vector<int> shotModels;
        size_t shotModel = 0;
        if (!synthShotDir.empty()) {
            const char* names[] = {"P VIRTUAL ANALOG", "P DX BANK A", "P CHORD", "S GRAVITY BOUNCE", "S ORBIT BELLS", "S GRAVITY RAIN", "FROGGY", "FM SYSEX",
                                   "ACID BOX", "SID CHIP", "SP FREEZE", "G TAPE CLOUD", "R STRING", "E MODAL", "DUB SIREN", "DCO POLY"};
            for (const char* n : names)
                for (int m = 0; m < studio::model_count(); ++m) if (std::strcmp(studio::model_name(m), n) == 0) shotModels.push_back(m);
            for (int i = 0; i < studio::folder_built_count(); ++i) shotModels.push_back(studio::folder_built_model(i));
        }
        Uint32 shotStart = 0;
        if (!shotMidi.empty()) {
            lab.load_midi(shotMidi);
            lab.player.restart = true;
            lab.player.playing = true;
            shotStart = SDL_GetTicks();
        }
        SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED);
        if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);   // a dummy video driver (silent shots)
        if (!groupsShotDir.empty()) {   // the app's picker, drawn by the app's code: one picture a group
            auto project = songcore::make_default_project();
            pt::ui::AppState st;
            st.project = &project;
            st.currentScreen = pt::ui::ScreenType::SONG;
            pt::ui::open_studio_synth(st, project.instruments[0]);
            st.studioOpen = true;
            st.studioTab = 0;
            st.studioRow = 1;
            for (int g = 0; g < pt::ui::studio_synth_model_group_count(); ++g) {
                st.studioSynthPicker = {};
                st.studioSynthPicker.mode = pt::ui::StudioSynthPickerMode::Model;
                st.studioSynthPicker.group = g;
                pt::ui::Canvas canvas;
                pt::ui::TrackerLayout layout;
                layout.draw(canvas, st);
                SDL_Surface* pic = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<uint32_t*>(canvas.pixels()), pt::ui::DESIGN_W,
                    pt::ui::DESIGN_H, 32, canvas.pitch_bytes(), SDL_PIXELFORMAT_ARGB8888);
                if (pic) SDL_SaveBMP(pic, fmt("%s/picker-%d.bmp", groupsShotDir.c_str(), g).c_str());
                SDL_FreeSurface(pic);
            }
        }
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        io.IniFilename = nullptr;
        if (GetFileAttributesW(L"C:\\Windows\\Fonts\\segoeui.ttf") != INVALID_FILE_ATTRIBUTES)
            io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 18.f);
        style();
        ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
        ImGui_ImplSDLRenderer2_Init(renderer);
        {   // the synth pictures' canvas and texture (640 x 480, the app's own size)
            Pictures& p = lab.pics;
            p.canvas = std::make_unique<pt::ui::Canvas>();
            p.canvas->set_appearance(p.theme, 0);
            p.app = std::make_unique<pt::ui::AppState>();
            p.app->theme = p.theme;
            p.tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, pt::ui::DESIGN_W, pt::ui::DESIGN_H);
            if (p.tex) SDL_SetTextureBlendMode(p.tex, SDL_BLENDMODE_NONE);
        }

        bool running = true;
        while (running) {
            SDL_Event e;
            lab.now = SDL_GetTicks();
            while (SDL_PollEvent(&e)) {
                SDL_Event ie = e;
                if (imgui_gets(ie, lab.accordion(), io.WantTextInput)) ImGui_ImplSDL2_ProcessEvent(&ie);
                if (e.type == SDL_QUIT) running = false;
                if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    lab.sustainHeld = lab.colourHeld = lab.melodyUp = false;   // their key-ups go to the other window
                    for (auto it = lab.down.begin(); it != lab.down.end();) {
                        const int src = it->first;
                        ++it;
                        if (src != Lab::kLatch) lab.key_up(src);   // a latched chord stays latched
                    }
                }
                if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                    const int sc = e.key.keysym.scancode;
                    lab::Layout& lay = lab.set.keys();
                    if (lab.assigning >= 0) {
                        const int key = sc == SDL_SCANCODE_ESCAPE ? 0 : sc;
                        // A PC key plays one thing: it leaves whatever it did before.
                        if (key) {
                            for (int& k : lay.keys) if (k == key) k = 0;
                            if (lay.octaveDown == key) lay.octaveDown = 0;
                            if (lay.octaveUp == key) lay.octaveUp = 0;
                        }
                        if (lab.assigning == Lab::kAssignOctaveDown) lay.octaveDown = key;
                        else if (lab.assigning == Lab::kAssignOctaveUp) lay.octaveUp = key;
                        else lay.keys[static_cast<size_t>(lab.assigning)] = key;
                        lab.assigning = -1;
                        lab.save_settings();
                    } else if (!io.WantTextInput && !lab.showKeyMap) {
                        // shortcut: the accordion's function keys are fixed; make them assignable if anyone remaps them.
                        if (lab.accordion_key(sc, true)) {}
                        else if (sc == SDL_SCANCODE_ESCAPE) lab.panic();
                        else if (sc == lay.octaveUp || sc == SDL_SCANCODE_PAGEUP) lab.octave_step(1);
                        else if (sc == lay.octaveDown || sc == SDL_SCANCODE_PAGEDOWN) lab.octave_step(-1);
                        else if (sc == SDL_SCANCODE_SPACE && !lab.accordion()) lab.chord_down(Lab::kChordPlay);
                        else {
                            const int k = lab::piano_key_for(lab.set, sc);
                            if (k >= 0) lab.key_down(sc, k);
                        }
                    }
                }
                if (e.type == SDL_KEYUP && !lab.accordion_key(e.key.keysym.scancode, false))
                    lab.key_up(e.key.keysym.scancode == SDL_SCANCODE_SPACE ? Lab::kChordPlay : e.key.keysym.scancode);
                // Holding L2 turns the D-pad and face buttons into the piano: LEFT/RIGHT move the cursor a
                // note, UP/DOWN an octave, A plays the note, X picks it for the chord, Y plays the chord.
                if (e.type == SDL_CONTROLLERAXISMOTION && e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) {
                    const bool on = e.caxis.value > 16000;
                    if (on != lab.padPiano) {
                        lab.padPiano = on;
                        if (on) io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
                        else {
                            io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
                            lab.key_up(Lab::kPadKey);
                            lab.key_up(Lab::kPadChord);
                        }
                    }
                }
                if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                    const int b = e.cbutton.button;
                    if (b == SDL_CONTROLLER_BUTTON_BACK) lab.panic();
                    else if (b == SDL_CONTROLLER_BUTTON_START) { lab.hold = !lab.hold; if (!lab.hold) lab.release_held(); }
                    else if (!lab.padPiano && b == SDL_CONTROLLER_BUTTON_LEFTSHOULDER) lab.tabStep = -1;
                    else if (!lab.padPiano && b == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) lab.tabStep = 1;
                    else if (lab.padPiano) {
                        if (b == SDL_CONTROLLER_BUTTON_DPAD_LEFT) lab.padKey = std::max(0, lab.padKey - 1);
                        if (b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) lab.padKey = std::min(lab::kPianoKeys - 1, lab.padKey + 1);
                        if (b == SDL_CONTROLLER_BUTTON_DPAD_UP) lab.padKey = std::min(lab::kPianoKeys - 1, lab.padKey + 12);
                        if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) lab.padKey = std::max(0, lab.padKey - 12);
                        if (b == SDL_CONTROLLER_BUTTON_A) lab.key_down(Lab::kPadKey, lab.padKey);
                        if (b == SDL_CONTROLLER_BUTTON_X) lab.picked[static_cast<size_t>(lab.padKey)] = !lab.picked[static_cast<size_t>(lab.padKey)];
                        if (b == SDL_CONTROLLER_BUTTON_Y) lab.chord_down(Lab::kPadChord);
                    } else {
                        if (b == SDL_CONTROLLER_BUTTON_Y) lab.test_note();
                        if (b == SDL_CONTROLLER_BUTTON_X) lab.set_active(1 - lab.active);
                    }
                }
                if (e.type == SDL_CONTROLLERDEVICEADDED) apply_pad_map(lab.set);
                if (e.type == SDL_CONTROLLERBUTTONUP) {
                    if (e.cbutton.button == SDL_CONTROLLER_BUTTON_A) lab.key_up(Lab::kPadKey);
                    if (e.cbutton.button == SDL_CONTROLLER_BUTTON_Y) lab.key_up(Lab::kPadChord);
                }
            }
            if (lab.testOffAt && SDL_TICKS_PASSED(SDL_GetTicks(), lab.testOffAt)) { lab.key_up(Lab::kTest); lab.testOffAt = 0; }
            lab.now = SDL_GetTicks();
            lab.tick();   // the accordion's Strum and Arp
            lab.player.voiceLimit = lab.voice_limit();
            host.set_midi_in_play(lab.active, 0, lab.voice_limit());
            host.poll();

            {   // the pictures: a new packing every frame, a new drawing at most 30 times a second
                Pictures& p = lab.pics;
                p.now = SDL_GetTicks64();
                const int notes = lab.sounding.load() + lab.player.mainCount.load();
                if (notes > 0 && !p.held) { p.held = p.played = true; p.noteOn = p.now; }
                if (notes == 0 && p.held) { p.held = false; p.noteOff = p.now; }
                p.x = p.y = p.rowH = 0;
                p.draw = lab.set.visuals && p.canvas && p.now - p.lastDraw >= 33;
                gWheelEdits = lab.set.wheelEdits;
                if (p.draw) {
                    p.lastDraw = p.now;
                    p.spent = 0;
                    p.canvas->clear(p.theme.background);
                    p.canvas->set_clock(p.now, true, 0);
                    lab.engine->getWaveform(p.wave.data(), static_cast<int>(p.wave.size()));
                }
            }
            ImGui_ImplSDLRenderer2_NewFrame();
            ImGui_ImplSDL2_NewFrame();
            ImGui::NewFrame();
            if (!groupsShotDir.empty()) {   // the synth list alone, the whole window, once every CPU is measured
                ImGui::SetNextWindowPos(ImVec2(0, 0));
                ImGui::SetNextWindowSize(io.DisplaySize);
                ImGui::Begin("groups", nullptr, ImGuiWindowFlags_NoDecoration);
                synth_list(lab);
                ImGui::End();
                if (gCpu.measured >= gCpu.models.size() && ++shotFrame == 5) running = false;
            } else
            lab_frame(lab);
            if (lab.pics.draw) {
                Pictures& p = lab.pics;
                const Uint64 t0 = SDL_GetPerformanceCounter();
                SDL_UpdateTexture(p.tex, nullptr, p.canvas->pixels(), p.canvas->pitch_bytes());
                p.spent += 1000.0 * static_cast<double>(SDL_GetPerformanceCounter() - t0) / static_cast<double>(SDL_GetPerformanceFrequency());
                p.ms += (p.spent - p.ms) * .1;
            }
            ImGui::Render();
            SDL_RenderSetScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
            SDL_SetRenderDrawColor(renderer, 20, 20, 24, 255);
            SDL_RenderClear(renderer);
            ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer);
            if (!groupsShotDir.empty() && !running) {
                int w = 0, h = 0;
                SDL_GetRendererOutputSize(renderer, &w, &h);
                SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
                if (shot && SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch) == 0)
                    SDL_SaveBMP(shot, (groupsShotDir + "/groups.bmp").c_str());
                SDL_FreeSurface(shot);
            }
            if (!synthShotDir.empty()) {
                // 50 frames a synth: pick it at 1 and play a note, save at 45 with the note still down.
                const int f = ++shotFrame % 50;
                if (shotModel < shotModels.size()) {
                    if (f == 1) { lab.tab = 0; lab.pick_model(shotModels[shotModel], 0); lab.key_down(Lab::kTest, 24); }
                    if (f == 45) {
                        int w = 0, h = 0;
                        SDL_GetRendererOutputSize(renderer, &w, &h);
                        SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
                        if (shot && SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch) == 0)
                            SDL_SaveBMP(shot, fmt("%s/synth-%d.bmp", synthShotDir.c_str(), shotModels[shotModel]).c_str());
                        SDL_FreeSurface(shot);
                        // and every picture as drawn, below the fold included
                        SDL_Surface* pics = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<uint32_t*>(lab.pics.canvas->pixels()),
                            pt::ui::DESIGN_W, pt::ui::DESIGN_H, 32, lab.pics.canvas->pitch_bytes(), SDL_PIXELFORMAT_ARGB8888);
                        if (pics) SDL_SaveBMP(pics, fmt("%s/pics-%d.bmp", synthShotDir.c_str(), shotModels[shotModel]).c_str());
                        SDL_FreeSurface(pics);
                        lab.key_up(Lab::kTest);
                        ++shotModel;
                        if (shotModel == shotModels.size()) {   // then the Instrument tab, with an envelope and an LFO
                            lab.ins().modSlots[0].type = songcore::ModType::ADSR;
                            lab.ins().modSlots[0].attack = 40; lab.ins().modSlots[0].decay = 90; lab.ins().modSlots[0].release = 120;
                            lab.ins().modSlots[1].type = songcore::ModType::LFO;
                            lab.ins().filterType = "lp";
                            lab.ins().filterRes = 0xC0;
                            lab.tabStep = 1;
                            lab.seqTab = true;   // and the keyboard panel's SEQ tab, with the melody starter
                            lab.seq_starter(3);
                        }
                    }
                } else if (f == 20) {
                    int w = 0, h = 0;
                    SDL_GetRendererOutputSize(renderer, &w, &h);
                    SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
                    if (shot && SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch) == 0)
                        SDL_SaveBMP(shot, (synthShotDir + "/instrument.bmp").c_str());
                    SDL_FreeSurface(shot);
                    SDL_Surface* pics = SDL_CreateRGBSurfaceWithFormatFrom(const_cast<uint32_t*>(lab.pics.canvas->pixels()),
                        pt::ui::DESIGN_W, pt::ui::DESIGN_H, 32, lab.pics.canvas->pitch_bytes(), SDL_PIXELFORMAT_ARGB8888);
                    if (pics) SDL_SaveBMP(pics, (synthShotDir + "/pics-instrument.bmp").c_str());
                    SDL_FreeSurface(pics);
                    running = false;
                }
            }
            if (!soundShotDir.empty()) {
                auto save = [&](const char* name) {
                    int w = 0, h = 0;
                    SDL_GetRendererOutputSize(renderer, &w, &h);
                    SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
                    if (shot && SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch) == 0)
                        SDL_SaveBMP(shot, (soundShotDir + "/" + name).c_str());
                    SDL_FreeSurface(shot);
                };
                static int step = 0;
                ++shotFrame;
                if (step == 0 && shotFrame == 3) {   // the first SF3 Winds sound, so it shows LOADING
                    lab.soundView = 5;
                    for (const lab::ListedSound& l : lab::group_list(lab.sounds, 5))
                        if (!l.sound->all && l.sound->bankFile.find(".sf3") != std::string::npos) {
                            lab.pick_sound(l.sound->bankFile, l.sound->sfBank, l.sound->sfPreset, l.sound->macro, l.sound->name + " " + l.sound->tag);
                            break;
                        }
                    step = 1;
                } else if (step == 1 && shotFrame == 5) { save("sounds-loading.bmp"); step = 2; }
                else if (step == 2 && !lab.sound_loading(lab.active)) {   // Tone down: a darker wave, a low-pass picture
                    lab.slot[lab.active].macro[0] = 70;
                    Lab::shape_sound(lab.ins(), lab.slot[lab.active]);
                    lab.host->push_instrument(lab.active);
                    lab.key_down(Lab::kTest, 24);
                    step = 3; shotFrame = 0;
                }
                else if (step == 3 && shotFrame == 30) { save("sounds-winds.bmp"); lab.key_up(Lab::kTest); lab.soundView = Lab::kCategories; step = 7; shotFrame = 0; }
                else if (step == 7 && shotFrame == 5) { save("sounds-categories.bmp"); step = 4; }
                else if (step == 4) {
                    const int mid[3] = {128, 128, 128};
                    lab.soundView = 7;
                    lab.allBank = lab.sounds.banks.empty() ? std::string() : lab.sounds.banks[0].file;
                    lab.pick_sound("not-here.sf2", 0, 0, mid, "Piano GONE");
                    step = 5; shotFrame = 0;
                } else if (step == 5 && shotFrame == 5) { save("sounds-missing.bmp"); lab.soundView = 8; step = 6; shotFrame = 0; }
                else if (step == 6 && shotFrame == 5) { save("sounds-file.bmp"); running = false; }
            }
            if (!shotDir.empty() && (++shotFrame == 10 || shotFrame == 20)) {
                int w = 0, h = 0;
                SDL_GetRendererOutputSize(renderer, &w, &h);
                SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
                if (shot && SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch) == 0)
                    SDL_SaveBMP(shot, (shotDir + (shotFrame == 10 ? "/notes.bmp" : "/chords.bmp")).c_str());
                SDL_FreeSurface(shot);
                lab.set.accSplit = false;   // the second picture: Both hands, all chords
                lab.set.accChords = true;
                if (shotFrame == 20 && shotMidi.empty()) running = false;
                if (shotFrame == 20) lab.showMidiTab = true;
            }
            if (!shotMidi.empty() && shotFrame > 20 && SDL_TICKS_PASSED(SDL_GetTicks(), shotStart + shotWaitMs)) {
                int w = 0, h = 0;
                SDL_GetRendererOutputSize(renderer, &w, &h);
                SDL_Surface* shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
                if (shot && SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, shot->pixels, shot->pitch) == 0)
                    SDL_SaveBMP(shot, (shotDir + "/midi.bmp").c_str());
                SDL_FreeSurface(shot);
                running = false;
            }
            SDL_RenderPresent(renderer);
        }
        lab.all_off();
        lab.midiIn.set_sink(nullptr);
        audio.set_external_audio(nullptr, nullptr);
        if (lab.player.sf) tsf_close(lab.player.sf);
        lab.midiIn.close();
        if (lab.pics.tex) SDL_DestroyTexture(lab.pics.tex);
        ImGui_ImplSDLRenderer2_Shutdown();
        ImGui_ImplSDL2_Shutdown();
        ImGui::DestroyContext();
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        audio.closeStream();   // before the host goes: the engine's live-input pointer names it
    }
    engine->onResumeRequested = nullptr;
    SDL_Quit();
    return 0;
}
