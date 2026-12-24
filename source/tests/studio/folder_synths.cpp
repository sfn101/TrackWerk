// Every built folder synth (studio/synths/): each preset renders finite audio and the synth is not silent; one
// that needs the user's own files (ROMS, a data file) says so and renders finite audio without them. The data
// folder is an empty one. Usage: ptfolder-synths-check [output folder, unused]
#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "studio/synth_groups.h"

#include <cmath>
#include <cstdio>

using namespace studio;

int main() {
    int failures = 0, extras = 0;
    set_data_root("no-such-folder");   // no ROMs, tapes or data here
    load_user_files();
    for (int i = 0; i < folder_built_count(); ++i) {
        const int model = folder_built_model(i);
        const FolderSynthInfo* f = folder_synth(model);
        const char* missing = folder_missing(model);
        extras += synth_is_extra(model);
        bool finite = true;
        float peak = 0.f;
        for (int v = 0; v < f->presetCount; ++v) {
            Synth s;
            const int code = preset_code(model, v);
            s.start(code);
            s.update(code, default_synth_params());
            for (int n = 0; n < 24000; ++n) {
                const float x = s.next(220.f, 48000.f);
                finite = finite && std::isfinite(x);
                if (std::fabs(x) > peak) peak = std::fabs(x);
            }
        }
        const bool ok = finite && (missing || peak > 0.001f) && synth_label(model);
        failures += !ok;
        std::printf("%s: %d %s, peak %.3f%s%s\n", ok ? "ok  " : "FAIL", model, f->name, peak,
                    missing ? " - " : "", missing ? missing : "");
    }
    std::printf("%d folder synths, %d of them extras, %d failure(s)\n", folder_built_count(), extras, failures);
    return failures || folder_built_count() == 0 || extras != 6;
}
