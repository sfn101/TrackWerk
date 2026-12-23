// PocketTracker imports (specs/pockettracker-imports.md): the format numbers LEG, bypass and the new
// filters save with, which song files get converted as PocketTracker's, and the new filters' output.
// Portable, no assert: CI runs it on Linux and Windows.
// Usage: ptpocket-tracker-imports-check <new run directory>
#include "audio-engine.h"
#include "effects/modules/filter-module.h"
#include "songcore/host.h"
#include "songcore/pocket_tracker_import.h"
#include "songcore/project_io.h"
#include "ui/button_mapper.h"
#include "ui/input_dispatcher.h"
#include "ui/modules/confirm_dialog.h"
#include "ui/std_filesystem.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failures;
}

using nlohmann::json;
using namespace songcore;

json saved_song(const Project& p) { return json::parse(serialize_project(p)); }
bool is_format(const json& j, int v) { return j.value("version", -1) == v && j.value("minReader", -1) == v; }

Project plain_song() {
    auto p = parse_project(json::parse("{\"version\":1,\"minReader\":1,\"tempo\":120}"));
    normalize_and_migrate(p);
    return p;
}

void format_numbers() {
    check(SONG_FORMAT.version == 4 && SONG_FORMAT.minReader == 4, "this app reads songs up to format 4");
    check(INSTRUMENT_FORMAT.version == 2 && INSTRUMENT_FORMAT.minReader == 2,
          "this app reads instruments up to format 2");

    check(is_format(saved_song(plain_song()), 1), "a song with nothing new still saves as format 1");

    Project leg = plain_song();
    leg.phrases[0].steps[0].fx2Type = 0x43;   // FX_LEG
    check(is_format(saved_song(leg), 4), "a phrase LEG saves as format 4");

    Project tableLeg = plain_song();
    tableLeg.tables[3].rows[5].fx3Type = 0x43;
    check(is_format(saved_song(tableLeg), 4), "a table LEG saves as format 4");

    Project off = plain_song();
    off.phrases[2].steps[7].fx1Type = 0x16;   // VOL
    off.phrases[2].steps[7].fx1Off  = true;
    const json offSaved = saved_song(off);
    check(is_format(offSaved, 4), "a command switched off saves as format 4");
    check(check_format(offSaved, FileFormat{3, 3}) == FormatCheck::TOO_NEW, "a format 3 app refuses it");
    auto back = parse_project(offSaved);
    normalize_and_migrate(back);
    check(back.phrases[2].steps[7].fx1Off && back.phrases[2].steps[7].fx1Type == 0x16,
          "the switched-off command reads back off");

    for (const char* type : {"ld", "k35", "nt"}) {
        Project f = plain_song();
        f.instruments[1].filterType = type;
        check(is_format(saved_song(f), 4), std::string("FILTER ") + type + " saves as format 4");
    }
    Project lp = plain_song();
    lp.instruments[1].filterType = "lp";
    check(is_format(saved_song(lp), 1), "FILTER LP still saves as format 1");

    InstrumentPreset ip;
    const auto preset_format = [&] { return json::parse(serialize_instrument_preset(ip)).value("minReader", -1); };
    check(preset_format() == 1, "a plain instrument saves as format 1");
    ip.instrument.filterType = "k35";
    check(preset_format() == 2, "an instrument with FILTER K35 saves as format 2");
    ip.instrument.filterType = "hp";
    ip.tableRows = std::vector<songcore::TableRow>(16);
    (*ip.tableRows)[0].fx1Type = 0x16;
    (*ip.tableRows)[0].fx1Off  = true;
    check(preset_format() == 2, "an instrument whose table has a command switched off saves as format 2");
}
// One phrase step and one table row with 0x40 in every slot, and an instrument DETUNE of +20/128.
// Sixteen steps, or the loader takes the phrase as damaged.
std::string song_json(const std::string& header) {
    std::string rest;
    for (int i = 1; i < 16; ++i) rest += ",{}";
    return "{" + header +
           "\"tempo\":120,"
           "\"instruments\":[{\"id\":0,\"detune\":148}],"
           "\"phrases\":[{\"id\":0,\"steps\":[{\"fx1Type\":64,\"fx1Value\":3,\"fx2Type\":64,\"fx3Type\":64}" + rest + "]}],"
           "\"tables\":[{\"id\":0,\"rows\":[{\"fx1Type\":64,\"fx2Type\":64,\"fx3Type\":64,\"fx3Value\":5}]}]}";
}

Project load(const std::string& text) {
    const json j = json::parse(text);
    Project p = parse_project(j);
    normalize_and_migrate(p);
    convert_pocket_tracker_song(j, p);
    return p;
}

bool all_slots(const Project& p, int code) {
    const PhraseStep& s = p.phrases[0].steps[0];
    const songcore::TableRow&   r = p.tables[0].rows[0];
    return s.fx1Type == code && s.fx2Type == code && s.fx3Type == code &&
           r.fx1Type == code && r.fx2Type == code && r.fx3Type == code;
}

void pocket_tracker_songs() {
    const std::string ours     = song_json("\"version\":2,\"minReader\":2,");
    const std::string upstream = song_json("\"version\":2,\"kidBunkaStudio\":{\"version\":1},");
    const std::string pt       = song_json("\"version\":2,");

    check(song_origin(json::parse(ours)) == SongOrigin::TRACKWERK, "a song with minReader is ours");
    check(song_origin(json::parse(upstream)) == SongOrigin::UPSTREAM, "a song with kidBunkaStudio is upstream's");
    check(song_origin(json::parse(pt)) == SongOrigin::POCKETTRACKER, "a song with neither is PocketTracker's");

    for (const std::string* text : {&ours, &upstream}) {
        const Project p = load(*text);
        Project plain = parse_project(json::parse(*text));
        normalize_and_migrate(plain);
        const bool same = serialize_project(p) == serialize_project(plain);
        const char* who = text == &ours ? "our song" : "an upstream song";
        check(!p.fromPocketTracker && p.pocketTrackerReport.empty(), std::string(who) + " is not converted");
        check(same && all_slots(p, 0x40) && p.instruments[0].detune == 148,
              std::string(who) + " loads exactly as before: PRB stays PRB, DETUNE unchanged");
    }

    const Project p = load(pt);
    check(p.fromPocketTracker, "a PocketTracker song is marked converted");
    check(all_slots(p, 0x43), "its LEG 0x40 becomes our 0x43 in phrases and tables, every slot");
    check(p.phrases[0].steps[0].fx1Value == 3 && p.tables[0].rows[0].fx3Value == 5, "the values stay");
    // +20/128 semitone is 2.5/16: rounds away from 0 to 3/16, 4/128 off, which the report says.
    check(p.instruments[0].detune == 0x80 + 3, "their format 2 DETUNE becomes the nearest of our 1/16 steps");
    check(p.pocketTrackerReport.find("DETUNE") != std::string::npos, "the lost fraction is in the report");
    const json saved = json::parse(serialize_project(p));
    check(saved.value("minReader", 0) == 4 && !saved.contains("fromPocketTracker") &&
              !saved.contains("pocketTrackerReport"),
          "saved, it is a format 4 TrackWerk DX song, with no conversion mark in the file");
    check(!load(serialize_project(p)).fromPocketTracker && all_slots(load(serialize_project(p)), 0x43),
          "and reopened it is ours: nothing converted twice");

    // Their format 1 DETUNE already is our scale; their extra types and commands go in the report.
    const Project old = load("{\"version\":1,\"instruments\":[{\"id\":0,\"detune\":148,"
                             "\"instrumentType\":\"MACRO\",\"modSlots\":[{\"type\":\"ENV\"}]}],"
                             "\"phrases\":[{\"id\":0,\"steps\":[{\"fx1Type\":65}]}]}");
    check(old.fromPocketTracker && old.instruments[0].detune == 148, "a format 1 PocketTracker DETUNE stays");
    check(old.pocketTrackerReport.find("MACRO") != std::string::npos &&
              old.pocketTrackerReport.find("ENV") != std::string::npos &&
              old.pocketTrackerReport.find("TMB/CLR") != std::string::npos,
          "MACRO, an ENV mod and TMB are listed as not playable");
}

// LD, K35 and NT stay finite and quieter than a loud saw; OFF passes it through.
void filters() {
    for (const int type : {4, FilterModule::TYPE_K35, FilterModule::TYPE_LADDER}) {
        FilterModule f;
        f.reset();
        f.setParams(type, 90, 230, 0, 48000.0f);
        bool finite = true;
        double inSum = 0, outSum = 0;
        for (int i = 0; i < 48000; ++i) {
            const float in = (i % 100) / 50.0f - 1.0f;
            f.setInterpolatedCoeffs(1.0f);   // as a voice does each sample
            const float out = f.processMono(in);
            finite = finite && std::isfinite(out) && std::fabs(out) < 8.0f;
            if (i > 4800) { inSum += in * in; outSum += double(out) * out; }
        }
        check(finite && outSum > 0 && outSum != inSum, "filter type " + std::to_string(type) + " filters, finite");
    }
    FilterModule off;
    off.reset();
    off.setParams(0, 90, 230, 0, 48000.0f);
    check(off.processMono(0.25f) == 0.25f, "FILTER OFF passes the signal through");
}
// The first SAVE of a converted song warns, through the real buttons on PROJECT (load_save_prompts.cpp).
struct Rig {
    std::unique_ptr<AudioEngine> engine = std::make_unique<AudioEngine>();
    SongcoreHost host{engine.get(), 48000};
    pt::ui::AppState state;
    pt::ui::StdFileSystem fs;
    pt::ui::InputDispatcher dispatch;
    pt::ui::MapperState mapper;
    uint64_t now = 1000;
    explicit Rig(const std::string& dir) : fs(dir), dispatch(state, host, fs) {
        host.new_project();
        state.project = &host.edit_project();
    }
    void tap(pt::ui::Button b) {
        for (const auto a : {pt::ui::ButtonAction::PRESSED, pt::ui::ButtonAction::RELEASED}) {
            now += 400;
            dispatch.set_now(static_cast<long long>(now));
            pt::ui::handle_button(pt::ui::ButtonEvent{b, a, pt::ui::ButtonMods{}}, dispatch, mapper, now);
        }
    }
    void save() {
        state.currentScreen = pt::ui::ScreenType::PROJECT;
        state.projectCursorRow = static_cast<int>(pt::ui::ProjectRow::PROJECT);
        state.projectCursorColumn = 1;
        tap(pt::ui::Button::A);
    }
    std::string read(const std::string& path) {
        std::string out;
        fs.read_file(path, out);
        return out;
    }
};

void save_warning(const std::string& run) {
    using pt::ui::ConfirmDialogState;
    const std::filesystem::path dir = std::filesystem::path(run) / "data";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    Rig r(dir.string());
    std::filesystem::create_directories(r.fs.projects_directory());

    const std::string ptPath = r.fs.projects_directory() + "/PTSONG.ptp";
    const std::string ptText = song_json("\"version\":2,\"name\":\"PTSONG\",");
    r.fs.write_file(ptPath, ptText);
    check(r.host.load_project_file(ptPath, r.fs.samples_directory()) && r.host.project().fromPocketTracker,
          "LOAD converts a PocketTracker song");
    r.state.projectPath = ptPath;

    r.save();
    check(r.state.confirm.kind == ConfirmDialogState::Kind::SAVE_POCKETTRACKER,
          "its first SAVE asks SAVE AS TRACKWERK DX SONG?");
    r.tap(pt::ui::Button::B);
    check(!r.state.confirm.is_open() && r.read(ptPath) == ptText, "B saves nothing: the PocketTracker file stays");

    r.save();
    r.tap(pt::ui::Button::A);
    const json saved = json::parse(r.read(ptPath), nullptr, false);
    check(!saved.is_discarded() && saved.value("minReader", 0) == 4, "A saves it as a TrackWerk DX song");
    check(!r.host.project().fromPocketTracker, "...and the song is no longer marked converted");
    r.save();
    check(!r.state.confirm.is_open(), "the next SAVE does not ask");

    // An upstream song never asks.
    const std::string upPath = r.fs.projects_directory() + "/UPSONG.ptp";
    r.fs.write_file(upPath, song_json("\"version\":2,\"name\":\"UPSONG\",\"kidBunkaStudio\":{\"version\":1},"));
    check(r.host.load_project_file(upPath, r.fs.samples_directory()) && !r.host.project().fromPocketTracker,
          "an upstream song loads unconverted");
    r.state.projectPath = upPath;
    r.save();
    check(r.state.confirm.kind != ConfirmDialogState::Kind::SAVE_POCKETTRACKER, "...and its SAVE does not warn");
    r.state.confirm.close();
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <new run directory>\n", argv[0]);
        return 2;
    }
    format_numbers();
    pocket_tracker_songs();
    filters();
    save_warning(argv[1]);
    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "passed", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
