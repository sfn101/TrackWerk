// Big synths: the control and part lists (big_synth.h). Built once from the synths' own tables, on the UI thread.
#include "big_synth.h"

#include <cmath>
#include <cstring>
#include <cstdlib>
#include <deque>
#include <map>
#include <string>

#include "folder_synth.h"
#include "synths/d500/big.h"
#include "synths/dx7/big.h"
#include "synths/pico_d5/big.h"
#include "synths/pico_d5/rom.h"
#include "synths/d500/data.h"
#include "synths/dx7/synth.h"
#include "synth.h"

namespace studio {
namespace {

struct Built {
    BigSynth s{};
    std::vector<BigPart> parts;
    std::vector<BigControl> ctl;
    std::deque<std::string> text;
    const char* keep(const std::string& t) { text.push_back(t); return text.back().c_str(); }
    void finish(const char* name, const char* noun, BigRouting (*route)(const BigSynth&, const SynthParams&, const std::vector<uint8_t>&)) {
        s.name = name;
        s.partNoun = noun;
        s.partCount = static_cast<int>(parts.size());
        s.parts = parts.data();
        s.controlCount = static_cast<int>(ctl.size());
        s.controls = ctl.data();
        s.route = route;
    }
};

int choice_byte(int c, int n) { return (c * 256 + 128) / n; }
int byte_choice(int b, int n) { return b * n / 256; }

BigControl blank() {
    BigControl c{};
    c.slot = c.ext = -1;
    c.part = c.setting = -1;
    return c;
}

// The synth's own slot controls (0..upTo-1) as controls; `opPart` turns "Op n x" / "Modulator" / "Carrier" ones into
// per-part controls with a number per setting.
void add_slots(Built& b, const FolderSynthInfo& info, int upTo, bool opPart) {
    std::map<std::string, int> settings;
    for (int i = 0; i < info.controlCount && i < upTo; ++i) {
        const FolderControl& f = info.controls[i];
        BigControl c = blank();
        c.name = f.name;
        c.group = f.group;
        c.unit = f.unit;
        c.slot = i;
        c.min = 0;
        c.max = f.choices > 0 ? f.choices - 1 : 255;
        c.step = 1.f;
        c.def = f.choices > 0 ? byte_choice(f.def, f.choices) : f.def;
        c.names = f.choiceNames;
        if (opPart) {
            std::string g = f.group ? f.group : "", n = f.name;
            int part = -1;
            if (g.size() > 3 && g.compare(0, 3, "Op ") == 0) part = std::atoi(g.c_str() + 3) - 1;
            else if (g == "Modulator") part = 0;
            else if (g == "Carrier") part = 1;
            if (part >= 0 && part < kBigMaxParts) {
                size_t cut = 0;
                if (n.compare(0, 3, "Op ") == 0) cut = n.find(' ', 3) + 1;
                else if (n.compare(0, 4, "Mod ") == 0 || n.compare(0, 4, "Car ") == 0) cut = 4;
                n = n.substr(cut);
                auto it = settings.emplace(n, static_cast<int>(settings.size())).first;
                c.part = part;
                c.setting = it->second;
                while (static_cast<int>(b.parts.size()) <= part) b.parts.push_back({nullptr, -1, -1});
                if (!b.parts[static_cast<size_t>(part)].name) b.parts[static_cast<size_t>(part)].name = b.keep(g);
            }
        }
        b.ctl.push_back(c);
    }
}

int find_ctl(const BigSynth& s, const char* name, const char* group = nullptr, int part = -1) {
    for (int i = 0; i < s.controlCount; ++i) {
        const BigControl& c = s.controls[i];
        if (std::strcmp(c.name, name) != 0 || c.part != part) continue;
        if (group && std::strcmp(c.group, group) != 0) continue;
        return i;
    }
    return -1;
}
int value_of(const BigSynth& s, int idx, const SynthParams& p, const std::vector<uint8_t>& e) {
    return idx < 0 ? 0 : big_get(s.controls[idx], p, e);
}

BigRouting empty_route() {
    BigRouting r{};
    return r;
}

// Four-operator chips: the 8 algorithms of the YM2612 and YM2151.
BigRouting route_ym(const BigSynth& s, const SynthParams& p, const std::vector<uint8_t>& e) {
    static const uint32_t mod[8][4] = {{2, 4, 8, 0}, {4, 4, 8, 0}, {8, 4, 8, 0}, {2, 8, 8, 0}, {2, 0, 8, 0}, {14, 0, 0, 0}, {2, 0, 0, 0}, {0, 0, 0, 0}};
    static const uint32_t out[8] = {8, 8, 8, 8, 10, 14, 14, 15};
    BigRouting r = empty_route();
    const int a = value_of(s, find_ctl(s, "Algorithm"), p, e) & 7;
    for (int i = 0; i < 4; ++i) r.modulates[i] = mod[a][i];
    r.outputs = out[a];
    return r;
}
BigRouting route_opl3(const BigSynth& s, const SynthParams& p, const std::vector<uint8_t>& e) {
    static const uint32_t mod[6][4] = {{2, 0, 0, 0}, {0, 0, 0, 0}, {2, 4, 8, 0}, {0, 4, 8, 0}, {2, 0, 8, 0}, {0, 4, 0, 0}};
    static const uint32_t out[6] = {2, 3, 8, 9, 10, 13};
    BigRouting r = empty_route();
    int a = value_of(s, find_ctl(s, "Algorithm"), p, e);
    if (a < 0 || a > 5) a = 0;
    for (int i = 0; i < 4; ++i) r.modulates[i] = mod[a][i];
    r.outputs = out[a];
    return r;
}
BigRouting route_opll(const BigSynth&, const SynthParams&, const std::vector<uint8_t>&) {
    BigRouting r = empty_route();
    r.modulates[0] = 2;   // the modulator feeds the carrier
    r.outputs = 2;
    return r;
}

// LA structures (D500, PICO D5): structures 2, 4, 5 and 7 ring-modulate the partial pair; the pair is always paired.
BigRouting la_route(const BigSynth& s, const SynthParams& p, const std::vector<uint8_t>& e, bool pico) {
    BigRouting r = empty_route();
    for (int t = 0; t < 2; ++t) {
        const char* g = t ? "Lower" : "Upper";
        const int st = value_of(s, find_ctl(s, "Structure", g), p, e);
        const bool ring = st == 2 || st == 4 || st == 5 || st == 7;
        const int a = t * 2, b = t * 2 + 1;
        r.paired[a] = 1u << b;
        r.paired[b] = 1u << a;
        if (ring) { r.modulates[a] = 1u << b; r.modulates[b] = 1u << a; }
        for (int q = 0; q < 2; ++q) {
            bool on = true;
            if (pico) {
                const int idx = find_ctl(s, "Partials on", g);
                on = idx < 0 || ((big_get(s.controls[idx], p, e) >> q) & 1);
            } else {
                for (int i = 0; i < s.controlCount; ++i)
                    if (s.controls[i].partOn && s.controls[i].part == t * 2 + q) on = big_get(s.controls[i], p, e) != 0;
            }
            if (on) r.outputs |= 1u << (t * 2 + q);
        }
    }
    return r;
}
BigRouting route_d500(const BigSynth& s, const SynthParams& p, const std::vector<uint8_t>& e) { return la_route(s, p, e, false); }
BigRouting route_pico(const BigSynth& s, const SynthParams& p, const std::vector<uint8_t>& e) { return la_route(s, p, e, true); }

BigRouting route_dx7(const BigSynth& s, const SynthParams& p, const std::vector<uint8_t>& e) {
    BigRouting r = empty_route();
    const int alg = value_of(s, find_ctl(s, "Algorithm"), p, e);
    uint32_t m[6], o = 0;
    tw_synth_dx7::routing(alg < 0 ? 0 : alg > 31 ? 31 : alg, m, &o);
    for (int i = 0; i < 6; ++i) r.modulates[i] = m[i];
    r.outputs = o;
    return r;
}

void build_ops(Built& b, const FolderSynthInfo& info, BigRouting (*route)(const BigSynth&, const SynthParams&, const std::vector<uint8_t>&)) {
    add_slots(b, info, info.controlCount, true);
    b.finish(info.name, "Op", route);
}

void build_d500(Built& b, const FolderSynthInfo& info) {
    namespace d = tw_synth_d500;
    add_slots(b, info, info.controlCount, false);
    for (int t = 0; t < 4; ++t) {
        static const char* const names[4] = {"Upper P1", "Upper P2", "Lower P1", "Lower P2"};
        b.parts.push_back({names[t], -1, t / 2});
    }
    const d::Entry* e = d::entries();
    for (int i = 0; i < d::kExtCount; ++i) {
        const d::Setting& st = *e[i].s;
        BigControl c = blank();
        c.name = st.name;
        c.unit = st.unit;
        c.ext = i;
        c.min = st.min;
        c.max = st.max;
        c.step = st.step;
        c.names = st.names;
        if (e[i].partial >= 0) {
            c.group = st.group[0];
            c.def = st.def[e[i].partial];
            c.part = e[i].tone * 2 + e[i].partial;
            c.setting = static_cast<int>(&st - d::kPartialSettings);
            c.partOn = std::strcmp(st.id, "On") == 0;
        } else {
            c.group = st.group[e[i].tone < 0 ? 0 : e[i].tone];
            c.def = st.def[0];
        }
        b.ctl.push_back(c);
    }
    for (size_t i = 0; i < b.ctl.size(); ++i)
        if (b.ctl[i].partOn) b.parts[static_cast<size_t>(b.ctl[i].part)].onControl = static_cast<int>(i);
    b.finish(info.name, "Partial", route_d500);
}

struct Collect {
    Built* b;
    int n = 0;
    void put(const tw_synth_pico_d5::Meta& m) {
        BigControl c = blank();
        c.name = m.name;
        c.group = m.tone < 0 ? "Patch" : m.group;
        c.unit = m.unit;
        c.ext = n++;
        c.min = m.min;
        c.max = m.max;
        c.step = 1.f;
        c.def = m.def;
        c.part = m.part;
        c.setting = m.setting;
        c.names = m.names;
        b->ctl.push_back(c);
    }
    void u8(uint8_t&, const tw_synth_pico_d5::Meta& m) { put(m); }
    void in(int&, const tw_synth_pico_d5::Meta& m) { put(m); }
    void fl(float&, const tw_synth_pico_d5::Meta& m, float) { put(m); }
    void tab(float&, const tw_synth_pico_d5::Meta& m, const float*) { put(m); }
};

void build_pico(Built& b, const FolderSynthInfo& info) {
    add_slots(b, info, info.controlCount, false);
    static const char* const names[4] = {"Upper P1", "Upper P2", "Lower P1", "Lower P2"};
    for (int t = 0; t < 4; ++t) b.parts.push_back({names[t], -1, t / 2});
    d5::PatchSpec scratch;
    Collect c{&b};
    tw_synth_pico_d5::visit(scratch, c);
    b.finish(info.name, "Partial", route_pico);
}

void build_dx7(Built& b, const FolderSynthInfo& info) {
    namespace x = tw_synth_dx7;
    add_slots(b, info, 6, false);   // Bank, Voice, Engine, Glide, Legato, Osc key sync; the per-operator ones are superseded
    for (int n = 0; n < 6; ++n) b.parts.push_back({b.keep("OP" + std::to_string(n + 1)), -1, -1});
    auto put = [&](const x::Setting& st, int ext, int def, int part, int setting, bool on) {
        BigControl c = blank();
        c.name = st.name;
        c.group = st.group;
        c.unit = "";
        c.ext = ext;
        c.min = st.min;
        c.max = st.max;
        c.step = 1.f;
        c.def = def;
        c.names = st.names;
        c.part = part;
        c.setting = setting;
        c.partOn = on;
        b.ctl.push_back(c);
    };
    for (int n = 0; n < 6; ++n) {
        for (int s = 0; s < 21; ++s)
            put(x::kOpSettings[s], 21 * (5 - n) + s, s == x::kOpOutputLevel ? (n == 0 ? 99 : 0) : x::kOpSettings[s].def, n, s, false);
        put(x::kOpOn, x::kOpExt + n, 1, n, 21, true);
        b.parts[static_cast<size_t>(n)].onControl = static_cast<int>(b.ctl.size()) - 1;
    }
    for (int i = 0; i < 19; ++i) put(x::kVoiceSettings[i], 126 + i, x::kVoiceSettings[i].def, -1, -1, false);
    b.finish(info.name, "Op", route_dx7);
}

}  // namespace

const BigSynth* big_synth(int model) {
    const FolderSynthInfo* info = folder_synth(model);
    if (!info) return nullptr;
    static std::map<std::string, Built*> cache;
    const std::string name = info->name;
    auto it = cache.find(name);
    if (it != cache.end()) return it->second ? &it->second->s : nullptr;
    Built* b = nullptr;
    if (name == "YM2612" || name == "YM2151" || name == "OPL3" || name == "OPLL" || name == "D500" || name == "DX7" || name == "PICO D5") {
        b = new Built();
        if (name == "YM2612" || name == "YM2151") build_ops(*b, *info, route_ym);
        else if (name == "OPL3") build_ops(*b, *info, route_opl3);
        else if (name == "OPLL") build_ops(*b, *info, route_opll);
        else if (name == "D500") build_d500(*b, *info);
        else if (name == "DX7") build_dx7(*b, *info);
        else build_pico(*b, *info);
    }
    cache[name] = b;
    return b ? &b->s : nullptr;
}

namespace {

// The sound's slot values as the host resolves them: the instrument's, else the named sound's, else the default.
void resolve_slots(const FolderSynthInfo& f, int code, const SynthParams& p, int* out) {
    const int var = preset_variation(code);
    const bool named = var >= 0 && var < f.presetCount;
    for (int i = 0; i < f.controlCount; ++i)
        out[i] = p[static_cast<size_t>(i)] >= 0 ? p[static_cast<size_t>(i)] : named && f.presets[var].controls ? f.presets[var].controls[i] : f.controls[i].def;
}

struct Own {
    int raw[kSynthExtMax];
    uint8_t exact[kSynthExtMax];
    int slots[kSynthParams];
};

// The patch's own value of every extension byte, by the synth's own tables. Bytes it cannot read keep `def`, inexact.
void own_values(const BigSynth& s, const FolderSynthInfo& f, const int* slots, const uint8_t* fileVoice, Own& o) {
    for (int i = 0; i < s.controlCount; ++i)
        if (s.controls[i].ext >= 0) { o.raw[s.controls[i].ext] = s.controls[i].def; o.exact[s.controls[i].ext] = 0; }
    const std::string name = s.name;
    if (name == "PICO D5") {
        const tw_synth_pico_d5::Bank* bk = tw_synth_pico_d5::bank(slots[2] * tw_synth_pico_d5::kMaxBanks / 256);
        if (!bk) bk = tw_synth_pico_d5::bank(0);
        if (!bk || bk->patches.empty()) return;
        d5::PatchSpec spec = bk->patches[static_cast<size_t>(slots[0] * tw_synth_pico_d5::kBankSize / 256) % bk->patches.size()];
        tw_synth_pico_d5::Reader r{o.raw, o.exact};
        tw_synth_pico_d5::visit(spec, r);
    } else if (name == "D500") {
        namespace d = tw_synth_d500;
        const d::Data& data = d::data();
        if (data.patchCount <= 0) return;
        const int patch = slots[0] * data.patchCount / 256;
        const d::Patch base = data.patches[patch];
        const d::Entry* e = d::entries();
        for (int i = 0; i < d::kExtCount; ++i) {
            // The file's own panel value; a preset may hold a fraction between two steps (inexact: the nearest is shown).
            const float x = data.panel[patch][i];
            if (!std::isnan(x)) {
                const float step = e[i].s->step;
                const int r = static_cast<int>(std::lround(std::fmin(std::fmax(x / step, -1e6f), 1e6f)));
                o.raw[i] = r < e[i].s->min ? e[i].s->min : r > e[i].s->max ? e[i].s->max : r;
                o.exact[i] = std::fabs(static_cast<float>(o.raw[i]) * step - x) < 1e-4f;
                continue;
            }
            // Not in the file: the default. The curve is one way (apply), so find the step that rebuilds it.
            for (int r = e[i].s->min; r <= e[i].s->max; ++r) {
                d::Patch t = base;
                d::apply(t, e[i].id, static_cast<float>(r) * e[i].s->step);
                if (std::memcmp(&t, &base, sizeof(t)) == 0) { o.raw[i] = r; o.exact[i] = 1; break; }
            }
        }
    } else if (name == "DX7") {
        namespace x = tw_synth_dx7;
        uint8_t single[155];
        x::own_voice(slots, single, fileVoice);
        for (int i = 0; i < x::kVoiceBytes; ++i) {
            const x::Setting& st = x::setting_of(i);
            o.raw[i] = single[i] + (st.min < 0 ? st.min : 0);
            o.exact[i] = o.raw[i] >= st.min && o.raw[i] <= st.max;
        }
        for (int n = 0; n < 6; ++n) {
            o.raw[x::kOpExt + n] = byte_choice(slots[x::kFirstOpControl + n * x::kOpControls], 2) == 1 ? 0 : 1;
            o.exact[x::kOpExt + n] = 1;
        }
    }
    (void)f;
}

}  // namespace

int big_get_own(const BigSynth& s, int code, int controlIndex, const SynthParams& p, const std::vector<uint8_t>& ext, bool* exact, const uint8_t* fileVoice) {
    if (exact) *exact = true;
    if (controlIndex < 0 || controlIndex >= s.controlCount) return 0;
    const BigControl& c = s.controls[controlIndex];
    bool own = false;
    const int set = big_get(c, p, ext, &own);
    if (own) return set;
    const FolderSynthInfo* f = folder_synth(preset_model(code));
    if (!f) { if (exact) *exact = false; return set; }
    static Own cache;
    static std::string cacheName;
    static int cacheCode = -1 << 30;
    static SynthParams cacheParams;
    static std::vector<uint8_t> cacheVoice;
    const std::vector<uint8_t> voice(fileVoice, fileVoice ? fileVoice + 128 : fileVoice);
    if (cacheName != s.name || cacheCode != code || cacheParams != p || cacheVoice != voice) {
        cacheVoice = voice;
        cacheName = s.name;
        cacheCode = code;
        cacheParams = p;
        resolve_slots(*f, code, p, cache.slots);
        own_values(s, *f, cache.slots, fileVoice, cache);
    }
    if (c.ext >= 0) {
        if (exact) *exact = cache.exact[c.ext] != 0;
        return cache.raw[c.ext];
    }
    if (c.slot < 0 || c.slot >= f->controlCount) return set;
    return byte_choice(cache.slots[c.slot], c.max - c.min + 1) + c.min;
}

void big_put(const BigSynth& s, int code, int controlIndex, SynthParams& p, std::vector<uint8_t>& ext, int raw, const uint8_t* fileVoice) {
    if (controlIndex < 0 || controlIndex >= s.controlCount) return;
    const BigControl& c = s.controls[controlIndex];
    // shortcut: where the shown number is rounded (inexact), that step itself cannot be set; a 16-bit byte would lift it.
    SynthParams p0 = p;
    std::vector<uint8_t> e0 = ext;
    big_clear(c, p0, e0);
    if (raw == big_get_own(s, code, controlIndex, p0, e0, nullptr, fileVoice)) { p = p0; ext = e0; }
    else big_set(c, p, ext, raw);
}

int big_get(const BigControl& c, const SynthParams& p, const std::vector<uint8_t>& ext, bool* own) {
    if (own) *own = false;
    if (c.ext >= 0) {
        if (static_cast<int>(ext.size()) == kSynthExtMax && c.ext < kSynthExtMax && ext[static_cast<size_t>(c.ext)] != kExtUnset) {
            if (own) *own = true;
            const int v = c.min + ext[static_cast<size_t>(c.ext)];
            return v > c.max ? c.max : v;
        }
        return c.def;
    }
    if (c.slot < 0 || c.slot >= kSynthParams || p[static_cast<size_t>(c.slot)] < 0) return c.def;
    if (own) *own = true;
    return byte_choice(p[static_cast<size_t>(c.slot)], c.max - c.min + 1) + c.min;
}

void big_set(const BigControl& c, SynthParams& p, std::vector<uint8_t>& ext, int raw) {
    raw = raw < c.min ? c.min : raw > c.max ? c.max : raw;
    if (c.ext >= 0) {
        if (c.ext >= kSynthExtMax) return;
        if (static_cast<int>(ext.size()) != kSynthExtMax) ext.assign(kSynthExtMax, kExtUnset);
        ext[static_cast<size_t>(c.ext)] = static_cast<uint8_t>(raw - c.min);
    } else if (c.slot >= 0 && c.slot < kSynthParams) {
        const int n = c.max - c.min + 1;
        p[static_cast<size_t>(c.slot)] = choice_byte(raw - c.min, n);
    }
}

void big_clear(const BigControl& c, SynthParams& p, std::vector<uint8_t>& ext) {
    if (c.ext >= 0) {
        if (static_cast<int>(ext.size()) != kSynthExtMax || c.ext >= kSynthExtMax) return;
        ext[static_cast<size_t>(c.ext)] = kExtUnset;
        for (uint8_t v : ext) if (v != kExtUnset) return;
        ext.clear();   // nothing set any more: the song keeps no array
    } else if (c.slot >= 0 && c.slot < kSynthParams) {
        p[static_cast<size_t>(c.slot)] = -1;
    }
}

int big_same_setting(const BigSynth& s, int controlIndex, int part) {
    if (controlIndex < 0 || controlIndex >= s.controlCount || part < 0) return -1;
    const BigControl& c = s.controls[controlIndex];
    if (c.setting < 0) return -1;
    for (int i = 0; i < s.controlCount; ++i)
        if (s.controls[i].part == part && s.controls[i].setting == c.setting) return i;
    return -1;
}

}  // namespace studio
