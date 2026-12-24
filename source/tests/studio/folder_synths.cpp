// Every built folder synth (studio/synths/): each preset renders finite audio and the synth is not silent; one
// that needs the user's own files (ROMS, a data file) says so and renders finite audio without them. The data
// folder is an empty one. Usage: ptfolder-synths-check [output folder, unused]
#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "studio/synth_groups.h"
#include "studio/synths/clavinet/synth.h"

#include <cmath>
#include <cstdio>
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
    std::printf("%d folder synths, %d of them extras, %d failure(s)\n", folder_built_count(), extras, failures);
    return failures || folder_built_count() == 0 || extras != 4;
}
