#!/usr/bin/env python3
"""The automatic builds for the handhelds that have their own launcher.

All of them run the PortMaster build's ARM64 binary; only the launcher and the folder around it
differ (shell/<device>/). Nothing is compiled here.

    handheld_packages.py <pockettracker.zip from build-portmaster.sh> <trackwerk arm64 .deb> <out dir>

shortcut: no SOURCE helpers (yt-dlp, qjs, ffmpeg) on handhelds; add them when the launchers'
online import is wanted in the automatic builds.
"""
import sys
import zipfile
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[2]
SHELL = SOURCE / "shell"


def put(z, name, data, mode=0o644):
    info = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
    info.compress_type = zipfile.ZIP_DEFLATED
    info.external_attr = (0o100000 | mode) << 16
    z.writestr(info, data)


def tree(z, src, dest):
    for path in sorted(src.rglob("*")):
        if path.is_file():
            put(z, f"{dest}/{path.relative_to(src).as_posix()}", path.read_bytes())


def main():
    portmaster, deb, out = map(Path, sys.argv[1:4])
    out.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(portmaster) as z:
        shared = {n.split("/", 1)[1]: z.read(n) for n in z.namelist()
                  if n.startswith(("pockettracker/content/", "pockettracker/licenses/")) and not n.endswith("/")}
        binary = z.read("pockettracker/pockettracker.aarch64")
    assert binary[:4] == b"\x7fELF", "not a Linux binary"
    assert shared.get("content/clav.bank"), "the PortMaster package has no content/"

    for device in ("brick", "h700", "r36s"):
        with zipfile.ZipFile(out / f"TrackWerk-{device}.zip", "w") as z:
            put(z, "TrackWerk.sh", (SHELL / device / "TrackWerk.sh").read_bytes(), 0o755)
            put(z, "trackwerk/trackwerk.aarch64", binary, 0o755)
            for name, data in shared.items():
                put(z, f"trackwerk/{name}", data)
            tree(z, SOURCE / "factory/Presets", "trackwerk/factory/Presets")
            put(z, "trackwerk/factory/presets-pack.id", (SOURCE / "factory/presets-pack.id").read_bytes())
            put(z, "trackwerk/tools/cacert.pem", (SOURCE / "external/cacert.pem").read_bytes())
            put(z, "trackwerk/licenses/CA-bundle-MPL-2.0.txt", (SOURCE / "external/CA-bundle-MPL-2.0.txt").read_bytes())
            put(z, "trackwerk/tools/prepare_presets.py", (SOURCE / "tools/release/prepare_presets.py").read_bytes(), 0o755)
            if device == "r36s":
                tree(z, SHELL / "r36s/controllerdb", "trackwerk/controllerdb")
                put(z, "trackwerk/README.txt", (SHELL / "r36s/README.txt").read_bytes())
            else:
                for name in ("port.json", "gameinfo.xml", "menu-cover-trackwerk-1.3.0.png", "README.txt"):
                    put(z, f"trackwerk/{name}", (SHELL / device / name).read_bytes())

    # R36 Ultra (EmuELEC/Debian): the launcher runs the installed .deb, so it ships beside it.
    with zipfile.ZipFile(out / "TrackWerk-r36ultra.zip", "w") as z:
        put(z, "TrackWerk.sh", (SHELL / "r36ultra/TrackWerk.sh").read_bytes(), 0o755)
        put(z, "TrackWerk-linux-arm64.deb", deb.read_bytes())


if __name__ == "__main__":
    main()
