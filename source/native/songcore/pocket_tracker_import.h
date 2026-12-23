#ifndef TRACKWERK_SONGCORE_POCKET_TRACKER_IMPORT_H
#define TRACKWERK_SONGCORE_POCKET_TRACKER_IMPORT_H

// Opening a PocketTracker song (specs/pockettracker-imports.md). Who wrote a .ptp:
//   has `minReader`                      -> TrackWerk DX (or our fork before the split): as is;
//   no `minReader`, has `kidBunkaStudio` -> upstream TrackWerk: as is;
//   neither                              -> PocketTracker: converted in memory, never on disk.
// The conversion only touches what the two formats spell differently; the rest they share.

#include "model.h"
#include "../vendor/nlohmann/json.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

namespace songcore {

enum class SongOrigin { TRACKWERK, UPSTREAM, POCKETTRACKER };

inline SongOrigin song_origin(const nlohmann::json& j) {
    if (j.contains("minReader"))      return SongOrigin::TRACKWERK;
    if (j.contains("kidBunkaStudio")) return SongOrigin::UPSTREAM;
    return SongOrigin::POCKETTRACKER;
}

namespace detail {
inline std::string pt_hex2(int v) {
    char b[8];
    std::snprintf(b, sizeof b, "%02X", v & 0xFF);
    return b;
}
}  // namespace detail

// `j` is the file as read, `p` what parse_project made of it. Sets p.fromPocketTracker and lists
// in p.pocketTrackerReport what could not be carried over. Does nothing for any other origin.
inline void convert_pocket_tracker_song(const nlohmann::json& j, Project& p) {
    if (song_origin(j) != SongOrigin::POCKETTRACKER) return;
    p.fromPocketTracker = true;
    std::string& report = p.pocketTrackerReport;
    report.clear();
    constexpr int PT_LEG = 0x40, PT_TMB = 0x41, PT_CLR = 0x42;
    constexpr int OUR_LEG = 0x43;   // FX_LEG, effects.h: their 0x40 is our PRB

    // Their LEG becomes ours; TMB and CLR have no command here and stay as they are, silent.
    int unknown = 0;
    const auto remap = [&](int& type) {
        if (type == PT_LEG) type = OUR_LEG;
        else if (type == PT_TMB || type == PT_CLR) ++unknown;
    };
    for (auto& ph : p.phrases)
        for (auto& st : ph.steps) { remap(st.fx1Type); remap(st.fx2Type); remap(st.fx3Type); }
    for (auto& t : p.tables)
        for (auto& r : t.rows) { remap(r.fx1Type); remap(r.fx2Type); remap(r.fx3Type); }
    if (unknown > 0)
        report += std::to_string(unknown) + " TMB/CLR command(s) kept but not played\n";

    // Their format 2 DETUNE is 1/128 semitone a step, ours 1/16: the nearest of ours, ROOT kept.
    const auto v = j.find("version");
    const int ptVersion = v != j.end() && v->is_number_integer() ? v->get<int>() : 0;
    for (auto& ins : p.instruments) {
        if (ptVersion < 2 || ins.detune == 0x80) continue;
        const int d = std::clamp(ins.detune, 0, 255) - 0x80;
        const int q = d >= 0 ? (d + 4) / 8 : -((-d + 4) / 8);   // ties away from 0
        ins.detune = 0x80 + q;
        if (q * 8 != d)
            report += "INST " + detail::pt_hex2(ins.id) + ": DETUNE off by " + std::to_string(d - q * 8) +
                      "/128 semitone\n";
    }

    // What the file has that this app cannot play: listed, left at our defaults.
    const auto ins = j.find("instruments");
    if (ins == j.end() || !ins->is_array()) return;
    for (size_t i = 0; i < ins->size(); ++i) {
        const nlohmann::json& e = (*ins)[i];
        if (!e.is_object()) continue;
        const auto idIt = e.find("id");
        const int id = idIt != e.end() && idIt->is_number_integer() ? idIt->get<int>() : static_cast<int>(i);
        const std::string name = "INST " + detail::pt_hex2(id) + ": ";
        if (auto t = e.find("instrumentType"); t != e.end() && t->is_string()) {
            InstrumentType known;
            if (!instrument_type_from_name(t->get<std::string>(), known))
                report += name + t->get<std::string>() + " type not playable here\n";
        }
        auto mods = e.find("modSlots");
        if (mods == e.end() || !mods->is_array()) continue;
        for (size_t m = 0; m < mods->size(); ++m) {
            const nlohmann::json& s = (*mods)[m];
            if (!s.is_object()) continue;
            const std::string slot = name + "MOD " + std::to_string(m + 1) + " ";
            if (auto t = s.find("type"); t != s.end() && t->is_string()) {
                ModType known;
                if (!mod_type_from_name(t->get<std::string>(), known))
                    report += slot + t->get<std::string>() + " not playable here\n";
            }
            if (auto d = s.find("dest"); d != s.end() && d->is_string()) {
                ModDest known;
                if (!mod_dest_from_name(d->get<std::string>(), known))
                    report += slot + "destination " + d->get<std::string>() + " not playable here\n";
            }
            if (s.contains("exactUs") || s.contains("curve") || s.contains("attackValue") ||
                s.contains("decayValue") || s.contains("releaseValue"))
                report += slot + "envelope times in ms read as steps\n";
        }
    }
}

}  // namespace songcore

#endif  // TRACKWERK_SONGCORE_POCKET_TRACKER_IMPORT_H
