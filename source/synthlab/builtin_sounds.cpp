#include "builtin_sounds.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#include "songcore/media_path.h"

namespace lab {

const char* const kSoundGroupNames[kSoundGroups] = {
    "Keys", "Guitar & Plucked", "Bass", "Strings & Voice", "Brass", "Winds", "Percussion", "Synth & FX"};

namespace {

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r");
    if (a == std::string::npos) return std::string();
    return s.substr(a, s.find_last_not_of(" \t\r") - a + 1);
}

std::vector<std::string> split(const std::string& s, char by) {
    std::vector<std::string> out;
    std::string cur;
    for (const char c : s) {
        if (c == by) { out.push_back(trim(cur)); cur.clear(); }
        else cur.push_back(c);
    }
    out.push_back(trim(cur));
    return out;
}

// A whole number of at most 5 digits in [lo, hi]; nothing else on the field.
bool number(const std::string& s, int lo, int hi, int& v) {
    if (s.empty() || s.size() > 5 || s.find_first_not_of("0123456789") != std::string::npos) return false;
    v = std::atoi(s.c_str());
    return v >= lo && v <= hi;
}

std::string lower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return s;
}

bool printable(const std::string& s, size_t most) {
    if (s.empty() || s.size() > most) return false;
    for (const char c : s) if (static_cast<unsigned char>(c) < 32 || c == 127) return false;
    return true;
}

}  // namespace

std::string parse_sound_index(const std::string& text, const std::string& indexName, const std::string& bankFile,
                              const std::vector<pt::SfPreset>& presets, std::vector<Sound>& out,
                              std::vector<std::string>& problems) {
    std::string tag;
    std::istringstream in(text);
    std::string raw;
    int lineNo = 0, kept = 0;
    auto bad = [&](const std::string& why) { problems.push_back(indexName + ":" + std::to_string(lineNo) + ": " + why); };
    while (std::getline(in, raw)) {
        ++lineNo;
        const std::string line = trim(raw.substr(0, raw.find('#')));
        if (line.empty()) continue;
        const std::vector<std::string> f = split(line, '|');
        if (f.size() == 2 && lower(f[0]) == "tag") {
            if (!printable(f[1], 8)) { bad("tag: 1 to 8 characters"); continue; }
            tag = f[1];
            continue;
        }
        if (f.size() != 4 && f.size() != 5) { bad("not group | name | bank:preset | A B C"); continue; }
        if (kept >= 2000) { bad("more than 2000 sounds, the rest skipped"); break; }
        Sound s;
        s.line = lineNo;
        s.bankFile = bankFile;
        s.group = -1;
        for (int g = 0; g < kSoundGroups; ++g) if (lower(f[0]) == lower(kSoundGroupNames[g])) s.group = g;
        if (s.group < 0) { bad("unknown group \"" + f[0] + "\""); continue; }
        if (!printable(f[1], 40)) { bad("name: 1 to 40 characters"); continue; }
        s.name = f[1];
        if (lower(f[2]) == "all") {
            s.all = true;
            s.order = 1000;   // after every sound of its group
            if (presets.empty()) { bad("All patches: the bank has no presets"); continue; }
            s.sfBank = presets[0].bank;
            s.sfPreset = presets[0].preset;
        } else {
            const std::vector<std::string> bp = split(f[2], ':');
            if (bp.size() != 2 || !number(bp[0], 0, 16383, s.sfBank) || !number(bp[1], 0, 127, s.sfPreset)) {
                bad("bank:preset: bank 0..16383, preset 0..127, or all");
                continue;
            }
            const bool there = std::any_of(presets.begin(), presets.end(),
                                           [&](const pt::SfPreset& p) { return p.bank == s.sfBank && p.preset == s.sfPreset; });
            if (!there) { bad("preset " + f[2] + " is not in " + bankFile); continue; }
            s.order = s.sfBank == 128 ? 128 + s.sfPreset : s.sfPreset;
        }
        const std::vector<std::string> abc = split(f[3], ' ');
        std::vector<std::string> values;
        for (const std::string& v : abc) if (!v.empty()) values.push_back(v);
        bool ok = values.size() == 3;
        for (int i = 0; ok && i < 3; ++i) ok = number(values[static_cast<size_t>(i)], 0, 255, s.macro[i]);
        if (!ok) { bad("A B C: three values 0..255"); continue; }
        if (f.size() == 5 && !number(f[4], 0, 255, s.order)) { bad("order: 0..255"); continue; }
        out.push_back(s);
        ++kept;
    }
    return tag;
}

SoundCatalog scan_sounds(const std::string& dir) {
    namespace fs = std::filesystem;
    SoundCatalog c;
    std::error_code ec;
    std::vector<fs::path> files;
    for (fs::directory_iterator it(fs::u8path(dir), ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec)) files.push_back(it->path());
    std::sort(files.begin(), files.end());
    for (const fs::path& p : files) {
        const std::string name = p.filename().u8string();
        const std::string ext = lower(p.extension().u8string());
        if (ext != ".sf2" && ext != ".sf3") continue;
        if (!songcore::builtin_sound_name_ok(name)) { c.problems.push_back(name + ": not a plain bank file name, skipped"); continue; }
        const fs::path indexPath = fs::u8path(p.u8string() + ".sounds.txt");
        std::ifstream f(indexPath, std::ios::binary);
        if (!f) { c.problems.push_back(name + ": no " + name + ".sounds.txt, not listed"); continue; }
        std::string text;
        text.resize(1 << 20);   // an index is a few KB; more is not an index
        f.read(&text[0], static_cast<std::streamsize>(text.size()));
        text.resize(static_cast<size_t>(f.gcount()));
        SoundBank b;
        b.file = name;
        b.bytes = static_cast<long long>(fs::file_size(p, ec));
        if (!pt::sf_read_preset_list(p.u8string().c_str(), b.presets) || b.presets.empty()) {
            c.problems.push_back(name + ": not a SoundFont this player reads, not listed");
            continue;
        }
        const size_t first = c.sounds.size();
        b.tag = parse_sound_index(text, name + ".sounds.txt", name, b.presets, c.sounds, c.problems);
        if (b.tag.empty()) b.tag = p.stem().u8string().substr(0, 8);
        for (size_t i = first; i < c.sounds.size(); ++i) {
            c.sounds[i].tag = b.tag;
            if (!c.sounds[i].all) ++b.curated;
        }
        c.banks.push_back(b);
    }
    return c;
}

std::vector<ListedSound> group_list(const SoundCatalog& c, int group) {
    std::vector<ListedSound> out;
    std::map<std::string, std::string> bankOrder;   // file -> its place, as text that sorts
    for (size_t i = 0; i < c.banks.size(); ++i) bankOrder[c.banks[i].file] = std::to_string(1000 + i);
    for (const Sound& s : c.sounds) if (s.group == group) out.push_back({&s, s.name});
    std::stable_sort(out.begin(), out.end(), [&](const ListedSound& a, const ListedSound& b) {
        if (a.sound->order != b.sound->order) return a.sound->order < b.sound->order;
        // A GS variation (bank 8: Italian Accordion) after every bank's main one, so the same sounds sit together.
        if (a.sound->sfBank != b.sound->sfBank) return a.sound->sfBank < b.sound->sfBank;
        // Two banks with different sounds on one number (kit 56: SFX Kit, Marching Snare): each sound's banks together.
        if (lower(a.sound->name) != lower(b.sound->name)) return lower(a.sound->name) < lower(b.sound->name);
        return bankOrder[a.sound->bankFile] < bankOrder[b.sound->bankFile];
    });
    // The same name from another bank (or All patches, one per bank): the later ones say whose they are.
    std::map<std::string, int> seen;
    for (ListedSound& l : out) {
        const std::string key = lower(l.sound->name);
        if (seen[key]++ > 0 || l.sound->all) l.label = l.sound->name + " \xC2\xB7 " + l.sound->tag;
    }
    return out;
}

SoundShape shape_of(int tone, int attack, int release) {
    tone = std::clamp(tone, 0, 255);
    attack = std::clamp(attack, 0, 255);
    release = std::clamp(release, 0, 255);
    SoundShape s{"off", 0, -1, -1};
    if (tone < 128) { s.filterType = "lp"; s.filterCut = 40 + tone * 215 / 127; }          // 40 (dark) .. 255 (open)
    else if (tone > 128) { s.filterType = "hp"; s.filterCut = (tone - 128) * 150 / 127; }  // up to 150: thinner, never gone
    // The override's scale is 0.001 s * 10000^(v/255) (tsf_ovr_to_secs).
    if (attack < 128) s.attack = attack * 80 / 127;                      // 1 ms .. 18 ms: a sharp start
    else if (attack > 128) s.attack = 110 + (attack - 129) * 125 / 126;  // 53 ms .. 5 s: a soft one
    if (release < 128) s.release = 20 + release * 120 / 127;             // 2 ms .. 160 ms: short
    else if (release > 128) s.release = 150 + (release - 129) * 95 / 126;  // 0.2 s .. 7 s: long
    return s;
}

void macros_of(const std::string& filterType, int filterCut, int attack, int release, int macro[3]) {
    int best[3] = {1 << 30, 1 << 30, 1 << 30};
    macro[0] = macro[1] = macro[2] = 128;
    for (int v = 0; v < 256; ++v) {
        const SoundShape s = shape_of(v, v, v);
        const int d[3] = {filterType == s.filterType ? std::abs(s.filterCut - filterCut) : 1 << 29,
                          std::abs(s.attack - attack) + ((s.attack < 0) != (attack < 0) ? 1 << 28 : 0),
                          std::abs(s.release - release) + ((s.release < 0) != (release < 0) ? 1 << 28 : 0)};
        for (int i = 0; i < 3; ++i) if (d[i] < best[i]) { best[i] = d[i]; macro[i] = v; }
    }
    if (filterType != "lp" && filterType != "hp") macro[0] = 128;   // off, or a filter the macro does not make
}

}  // namespace lab
