# MELLOTRON's tapes (synth.h): writes mellotron-tapes.bin, the ten tape sets of PicoVintage MT, into
# Documents\TrackWerk\Sounds\Built-in, where tapes.cpp reads them. The tapes are 7.8 MB, so they are never in git:
# this reads them from PicoVintageSynthCollection at the commit in upstream/COMMIT (a checkout given as the
# argument, or downloaded from GitHub).
#   python source/native/studio/synths/mellotron/make-tapes.py [<PicoVintageSynthCollection checkout>] [-o <file>]
# Recordings: Taijiguy, Mellotron M400S serial #500 (1973), CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/),
# cut to an attack plus a crossfaded loop, one per three keys, by Michi71 (tools/mt_sampleprep).
#
# File layout, little-endian: "TWMELLO1", u32 sets; per set: name[32], label[16] (NUL-padded), u32 sample rate,
# u32 zones, zones x {u8 keyLo, u8 keyHi, u8 root, i8 cents, u32 start, end, loopStart, loopEnd}, u32 samples,
# i16 samples[].
import argparse, os, re, struct, sys, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
COMMIT = open(os.path.join(HERE, "upstream", "COMMIT")).read().strip()
DATA = "instruments/PicoFaceMT/src/data/"
URL = "https://raw.githubusercontent.com/Michi71/PicoVintageSynthCollection/%s/" % COMMIT


def read(src, rel):
    if src:
        with open(os.path.join(src, rel), encoding="utf-8") as f:
            return f.read()
    with urllib.request.urlopen(URL + rel) as r:
        return r.read().decode("utf-8")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("checkout", nargs="?")
    docs = os.path.join(os.environ.get("USERPROFILE", os.path.expanduser("~")), "Documents")
    ap.add_argument("-o", default=os.path.join(docs, "TrackWerk", "Sounds", "Built-in", "mellotron-tapes.bin"))
    a = ap.parse_args()

    bank = read(a.checkout, DATA + "mello_bank.cpp")
    sets = re.findall(r'\{"([^"]+)", "([^"]+)", kPcm_(\w+), kZones_\w+, (\d+), (\d+)\}', bank)
    if len(sets) != 10:
        sys.exit("expected 10 tape sets in mello_bank.cpp, found %d" % len(sets))
    out = bytearray(b"TWMELLO1" + struct.pack("<I", len(sets)))
    for name, label, key, nzones, rate in sets:
        src = read(a.checkout, DATA + "mello_%s.cpp" % key)
        pcm = re.search(r"kPcm_%s\[\] = \{([^}]*)\};" % key, src)
        zones = re.search(r"kZones_%s\[\] = \{(.*?)\n\};" % key, src, re.S)
        samples = [int(v) for v in pcm.group(1).replace("\n", "").split(",") if v.strip()]
        rows = [list(map(int, z.split(","))) for z in re.findall(r"\{([-\d, ]+)\}", zones.group(1))]
        if len(rows) != int(nzones):
            sys.exit("%s: %d zones, the bank says %s" % (name, len(rows), nzones))
        out += name.encode().ljust(32, b"\0")[:32] + label.encode().ljust(16, b"\0")[:16]
        out += struct.pack("<II", int(rate), len(rows))
        for lo, hi, root, cents, start, end, ls, le in rows:
            out += struct.pack("<BBBbIIII", lo, hi, root, cents, start, end, ls, le)
        out += struct.pack("<I", len(samples)) + struct.pack("<%dh" % len(samples), *samples)
        print("%-20s %2d zones %8d samples" % (name, len(rows), len(samples)))
    os.makedirs(os.path.dirname(a.o), exist_ok=True)
    with open(a.o, "wb") as f:
        f.write(out)
    print("wrote %s (%.1f MB)" % (a.o, len(out) / 1e6))


main()
