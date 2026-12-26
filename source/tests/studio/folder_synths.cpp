// Every built folder synth (studio/synths/): each preset renders finite audio and the synth is not silent; one
// that needs the user's own files (ROMS, a data file) says so and renders finite audio without them. The data
// folder is an empty one. Usage: ptfolder-synths-check [output folder, unused]
#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "studio/synth_groups.h"
#include "studio/synths/clavinet/synth.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

using namespace studio;

// {synth, sounds}: a creator's bank ships whole.
constexpr int kBanks[][2] = {{128, 25}, {129, 256}, {133, 130}, {135, 32}, {152, 23},
                               {164, 57}, {166, 351}, {167, 52}, {172, 101}};

int main() {
    int failures = 0, extras = 0;
    set_data_root("no-such-folder");   // no ROMs, tapes or data here
    load_user_files();
    {   // CLAVINET's bank: nothing, a cut file and a damaged one are refused and leave it silent; the shipped one plays.
        std::ifstream in(PT_TREE "/content/clav.bank", std::ios::binary);
        const std::vector<std::uint8_t> good((std::istreambuf_iterator<char>(in)), {});
        std::vector<std::uint8_t> cut(good.begin(), good.begin() + good.size() / 2), bad = good;
        if (!bad.empty()) bad[bad.size() / 2] ^= 1;
        failures += tw_synth_clavinet::set_bank({}) || tw_synth_clavinet::set_bank(cut) || tw_synth_clavinet::set_bank(bad);
        failures += !folder_missing(168);
        Synth s;
        s.start(preset_code(168, 0));
        for (int n = 0; n < 4800; ++n) failures += s.next(220.f, 48000.f) != 0.f;
        failures += !tw_synth_clavinet::set_bank(good) || folder_missing(168);
        std::printf("%s: CLAVINET's bank file\n", failures ? "FAIL" : "ok  ");
    }
    for (int i = 0; i < folder_built_count(); ++i) {
        const int model = folder_built_model(i);
        const FolderSynthInfo* f = folder_synth(model);
        const char* missing = folder_missing(model);
        extras += synth_is_extra(model);
        bool finite = true, banks = preset_code(model, f->presetCount) < 0;
        for (const auto& b : kBanks) banks = banks && (b[0] != model || f->presetCount == b[1]);
        float peak = 0.f;
        for (int v = 0; v < f->presetCount; ++v) {
            Synth s;
            const int code = preset_code(model, v);
            // Every sound number, past 16 too, survives the code a song stores.
            banks = banks && valid_code(code) && preset_model(code) == model && preset_variation(code) == v && f->presets[v].name[0];
            s.start(code);
            s.update(code, default_synth_params());
            for (int n = 0; n < 24000; ++n) {
                const float x = s.next(220.f, 48000.f);
                finite = finite && std::isfinite(x);
                if (std::fabs(x) > peak) peak = std::fabs(x);
            }
        }
        const bool ok = finite && banks && (missing || peak > 0.001f) && synth_label(model);
        failures += !ok;
        std::printf("%s: %d %s, peak %.3f%s%s\n", ok ? "ok  " : "FAIL", model, f->name, peak,
                    missing ? " - " : "", missing ? missing : "");
    }
    // Told the note ended, these play their own release and end in silence, however long the note was held; and a
    // note after a loud one starts as quietly as the first (the envelope climbs from zero).
    for (const char* name : {"MD", "OPL3", "OPLL", "YM2151", "YM2612", "DX7", "E.PIANO", "303"}) {
        int model = -1;
        for (int i = 0; i < folder_built_count(); ++i)
            if (std::strstr(folder_synth(folder_built_model(i))->name, name)) model = folder_built_model(i);
        bool ok = model >= 0;
        float longest = 0.f, worstStart = 0.f;
        int endless = 0;
        for (int v = 0; ok && v < folder_synth(model)->presetCount; ++v) {
            Synth s;
            const int code = preset_code(model, v);
            float first[2] = {};
            for (int pass = 0; pass < 2; ++pass) {
                s.start(code);
                s.update(code, default_synth_params());
                for (int n = 0; n < 48000; ++n) {
                    const float x = std::fabs(s.next(220.f, 48000.f));
                    if (n < 240) first[pass] = std::max(first[pass], x);
                }
            }
            worstStart = std::max(worstStart, first[1] - first[0]);
            ok = ok && s.owns_release();
            s.release();
            int last = 0;
            const int limit = 48000 * 300;
            for (int n = 0; n < limit && n - last < 48000; ++n)
                if (std::fabs(s.next(220.f, 48000.f)) > 1e-4f) last = n;
            endless += last > limit - 48000;
            longest = std::max(longest, last / 48000.f);
        }
        // The MD's oscillators and filter run on between notes, as the original's: its start varies by itself.
        ok = ok && endless == 0 && (worstStart < 0.1f || !std::strcmp(name, "MD"));
        failures += !ok;
        std::printf("%s: %s ends its notes: longest release %.2f s, %d endless, second start +%.3f\n",
                    ok ? "ok  " : "FAIL", name, longest, endless, worstStart);
    }
    std::printf("%d folder synths, %d of them extras, %d failure(s)\n", folder_built_count(), extras, failures);
    return failures || folder_built_count() == 0 || extras != 4;
}
