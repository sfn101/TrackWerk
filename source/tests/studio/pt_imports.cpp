// PocketTracker imports (specs/pockettracker-imports.md): the format numbers LEG, bypass and the new
// filters save with. Portable, no assert: CI runs it on Linux and Windows.
// Usage: ptpocket-tracker-imports-check [scratch folder]
#include "songcore/project_io.h"

#include <cstdio>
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
    ip.tableRows = std::vector<TableRow>(16);
    (*ip.tableRows)[0].fx1Type = 0x16;
    (*ip.tableRows)[0].fx1Off  = true;
    check(preset_format() == 2, "an instrument whose table has a command switched off saves as format 2");
}
}  // namespace

int main() {
    format_numbers();
    std::printf("%s (%d failure%s)\n", failures ? "FAILED" : "passed", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
