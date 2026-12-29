#!/usr/bin/env python3
"""Refuse to publish a package that holds what it must not, or lacks what it needs.

    check_packages.py <folder of packages> <content dir with the sound files>
    check_packages.py --self-test

Looks inside .zip, .apk, .tar.gz and .deb, nested ones too (the .deb needs dpkg-deb).
No ROM, no key, no local file; every package holds clav.bank and both sound banks, byte for byte.
"""
import hashlib
import io
import re
import subprocess
import sys
import tarfile
import tempfile
import zipfile
from pathlib import Path

SOUNDS = ("clav.bank", "mellotron-tapes.bin", "d500-data.bin")
# Android's own libraries put these in every APK
LIBRARY_BINS = ("DebugProbesKt.bin", "java_features_proto-descriptor-set.proto.bin")
# names no package may hold: ROMs, keys, and what .gitignore keeps on one machine
BANNED = re.compile(r"(\.(rom|jks|keystore|p12|pfx|key)$|(^|/)roms?/(?!PORTS/)|(^|/)(keystore\.properties|local\.properties|\.env)$"
                    r"|(^|/)(drafts|my_notes)/|miyoo/demo/)", re.I)
KEY_TEXT = b"PRIVATE KEY-----\n"


def members(name, data):
    """(path, bytes) of every file, going into nested archives."""
    low = name.lower()
    if low.endswith((".zip", ".apk")):
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            for n in z.namelist():
                if not n.endswith("/"):
                    yield from nested(n, z.read(n))
    elif low.endswith((".tar.gz", ".deb", ".tar")):
        if low.endswith(".deb"):
            with tempfile.TemporaryDirectory() as tmp:
                Path(tmp, "p.deb").write_bytes(data)
                data = subprocess.run(["dpkg-deb", "--fsys-tarfile", f"{tmp}/p.deb"], check=True, capture_output=True).stdout
        with tarfile.open(fileobj=io.BytesIO(data)) as t:
            for m in t:
                if m.isfile():
                    yield from nested(m.name, t.extractfile(m).read())


def nested(name, data):
    yield name, data
    if name.lower().endswith((".zip", ".tar.gz", ".deb")):
        yield from members(name, data)


def problems(package, data, want):
    bad, found = [], {}
    for name, body in members(package, data):
        base = name.rsplit("/", 1)[-1]
        if BANNED.search(name):
            bad.append(f"must not ship: {name}")
        if base.endswith(".bin") and base not in SOUNDS and base != "trackwerk.bin" and base not in LIBRARY_BINS:
            bad.append(f"unknown .bin: {name}")
        # a private key starts a line with its header; program code that only names the header does not
        if KEY_TEXT in body and re.search(rb"-----BEGIN [A-Z ]*PRIVATE KEY-----\r?\n[A-Za-z0-9+/]{40}", body):
            bad.append(f"private key inside {name}")
        if base in SOUNDS:
            found[base] = hashlib.sha256(body).hexdigest()
    bad += [f"missing or different: {s}" for s in SOUNDS if found.get(s) != want[s]]
    return bad


def self_test():
    want = {s: hashlib.sha256(s.encode()).hexdigest() for s in SOUNDS}

    def pack(extra):
        out = io.BytesIO()
        with zipfile.ZipFile(out, "w") as z:
            for s in SOUNDS:
                z.writestr("content/" + s, s)
            for n in extra:
                z.writestr(n, "x")
        return out.getvalue()

    assert problems("a.zip", pack(["Roms/PORTS/Games/TrackWerk/launch.sh", "DebugProbesKt.bin"]), want) == []
    for n in ("ROMS/a.bin", "Roms/PORTS/x/y.rom", "x/pcm.rom", "release.jks", "keystore.properties", "x/other.bin"):
        assert problems("a.zip", pack([n]), want), n
    assert problems("a.zip", pack([]), dict(want, **{"clav.bank": "0"}))


def main():
    if sys.argv[1] == "--self-test":
        return self_test()
    packages, content = Path(sys.argv[1]), Path(sys.argv[2])
    want = {s: hashlib.sha256((content / s).read_bytes()).hexdigest() for s in SOUNDS}
    files = sorted(p for p in packages.rglob("*") if p.name.lower().endswith((".zip", ".apk", ".tar.gz", ".deb")))
    if not files:
        sys.exit("FAIL: no packages")
    failed = False
    for path in files:
        bad = problems(path.name, path.read_bytes(), want)
        failed |= bool(bad)
        print(f"{'FAIL' if bad else 'ok  '} {path.name}")
        for line in bad[:10]:
            print("     " + line)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
