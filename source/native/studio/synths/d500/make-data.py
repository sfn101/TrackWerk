# D500's data (synth.h): writes d500-data.bin, Donald D500's PCM samples and factory patches, into
# Documents\TrackWerk\Sounds\Built-in, where data.cpp reads them. The samples are 9.4 MB, so they are never in git:
# this reads them from Donald_D500 at the commit in upstream/COMMIT (a checkout given as the argument, or downloaded
# from GitHub).
#   python source/native/studio/synths/d500/make-data.py [<Donald_D500 checkout>] [-o <file>]
# Samples: cut from MuseScore_General.sf2 v0.2 (MIT; FluidR3 (c) Frank Wen, FluidR3Mono (c) Michael Cowgill,
# adaptation (c) S. Christian Collins, see its LICENSE.md); patches: Michi71, AGPL-3.0-or-later.
#
# File layout, little-endian: "TWD500D1", u32 samples; per sample: id[32], f32 rate, f32 root note, i32 loop start,
# i32 loop end (-1 = none), u32 frames, f32 frames[]. Then u32 patches; per patch: name[32], u32 values; per value:
# id[24] (a Donald D500 parameter), f32 value (choices and samples as their index).
import argparse, io, json, os, struct, sys, urllib.request, wave

HERE = os.path.dirname(os.path.abspath(__file__))
COMMIT = open(os.path.join(HERE, "upstream", "COMMIT")).read().strip()
URL = "https://raw.githubusercontent.com/Michi71/Donald_D500/%s/" % COMMIT
SAMPLES = "assets/samples/musescore_general/"
LFOS = ["LFO 1", "LFO 2", "LFO 3"]
# The choice parameters' names, as Parameters.cpp lists them (the suffix after u_/l_ and p1_/p2_).
CHOICES = {"keyMode": ["Whole", "Dual", "Split"], "ringMode": ["Classic", "Continuous"],
           "wave": ["Saw", "Square", "Sine"], "pwLfo": LFOS, "pitchLfo": LFOS, "tvfLfo": LFOS, "tvaLfo": LFOS,
           "bias": ["Off", "Above", "Below"]}
for k in (1, 2, 3):
    CHOICES["lfo%dWave" % k] = ["Triangle", "Saw", "Square", "Random"]
    CHOICES["lfo%dSync" % k] = ["Free", "Key"]
# The output effects, master and player settings: TrackWerk's instrument side does those.
SKIP = ("chorus", "rotary", "eq", "reverb", "lofi", "delay", "master", "limiter", "transpose", "tune",
        "polyphony", "oversampling")


def read(src, rel):
    if src:
        with open(os.path.join(src, rel), "rb") as f:
            return f.read()
    with urllib.request.urlopen(URL + rel) as r:
        return r.read()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("checkout", nargs="?")
    docs = os.path.join(os.environ.get("USERPROFILE", os.path.expanduser("~")), "Documents")
    ap.add_argument("-o", default=os.path.join(docs, "TrackWerk", "Sounds", "Built-in", "d500-data.bin"))
    a = ap.parse_args()

    manifest = json.loads(read(a.checkout, SAMPLES + "manifest.json"))["samples"]
    out = bytearray(b"TWD500D1" + struct.pack("<I", len(manifest)))
    index = {}
    for i, s in enumerate(manifest):
        w = wave.open(io.BytesIO(read(a.checkout, SAMPLES + s["file"])))
        ch, width, n = w.getnchannels(), w.getsampwidth(), w.getnframes()
        raw = w.readframes(n)
        if width not in (2, 3):
            sys.exit("%s: %d-byte samples" % (s["file"], width))
        frames = []
        for f in range(n):
            acc = 0.0
            for c in range(ch):
                b = raw[(f * ch + c) * width:(f * ch + c + 1) * width]
                v = int.from_bytes(b, "little", signed=True)
                acc += v / float(1 << (8 * width - 1))
            frames.append(acc / ch)
        loop = s.get("loop") or {"start": -1, "end": -1}
        out += s["id"].encode().ljust(32, b"\0")[:32]
        out += struct.pack("<ffiiI", w.getframerate(), s["root_note"], loop["start"], loop["end"], n)
        out += struct.pack("<%df" % n, *frames)
        index[s["id"]] = i

    presets = []
    names = [p for p in sorted(os.listdir(os.path.join(a.checkout, "assets/presets")))] if a.checkout else None
    if names is None:
        listing = json.loads(urllib.request.urlopen(
            "https://api.github.com/repos/Michi71/Donald_D500/contents/assets/presets?ref=%s" % COMMIT).read())
        names = sorted(e["name"] for e in listing)
    for name in names:
        if not name.endswith(".json"):
            continue
        j = json.loads(read(a.checkout, "assets/presets/" + name))
        if j.get("format") != "donald-d500-preset":
            continue
        values = []
        for k, v in j["params"].items():
            short = k.split("_")[-1]
            if any(k.startswith(p) for p in SKIP):
                continue
            if short == "sample":
                v = index[v]
            elif isinstance(v, str):
                v = CHOICES[short].index(v)
            values.append((k, float(v)))
        presets.append((j.get("program", 1 << 30), j["name"], values))
    presets.sort(key=lambda p: (p[0], p[1]))
    out += struct.pack("<I", len(presets))
    for _, name, values in presets:
        out += name.encode().ljust(32, b"\0")[:32] + struct.pack("<I", len(values))
        for k, v in values:
            out += k.encode().ljust(24, b"\0")[:24] + struct.pack("<f", v)
    os.makedirs(os.path.dirname(a.o), exist_ok=True)
    with open(a.o, "wb") as f:
        f.write(out)
    print("%d samples, %d patches: wrote %s (%.1f MB)" % (len(manifest), len(presets), a.o, len(out) / 1e6))


main()
