#include "chord-preview.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace pt {

namespace {

constexpr double kTwoPi = 6.283185307179586;

uint32_t u32(const std::string& b, size_t at) {
    return static_cast<uint32_t>(static_cast<uint8_t>(b[at])) | static_cast<uint32_t>(static_cast<uint8_t>(b[at + 1])) << 8 |
           static_cast<uint32_t>(static_cast<uint8_t>(b[at + 2])) << 16 | static_cast<uint32_t>(static_cast<uint8_t>(b[at + 3])) << 24;
}
uint16_t u16(const std::string& b, size_t at) {
    return static_cast<uint16_t>(static_cast<uint8_t>(b[at]) | static_cast<uint8_t>(b[at + 1]) << 8);
}

// Peak to 0.85 and into 16 bits.
void store(const std::vector<float>& x, ChordPreviewNote& n) {
    float peak = 1e-6f;
    for (float v : x) peak = std::max(peak, std::fabs(v));
    n.pcm.resize(x.size());
    for (size_t i = 0; i < x.size(); ++i)
        n.pcm[i] = static_cast<int16_t>(std::lround(std::clamp(x[i] / peak * 0.85f, -1.0f, 1.0f) * 32767.0f));
}

// The last `xf` frames before `end` blend into the frames before `start`, so `start..end` loops smoothly.
void bake_loop(std::vector<float>& x, int start, int end, int xf, ChordPreviewNote& n) {
    for (int i = 0; i < xf; ++i) {
        const float a = static_cast<float>(i) / static_cast<float>(xf);
        x[static_cast<size_t>(end - xf + i)] = x[static_cast<size_t>(end - xf + i)] * (1.0f - a) +
                                               x[static_cast<size_t>(start - xf + i)] * a;
    }
    x.resize(static_cast<size_t>(end));
    n.loopStart = start;
    n.loopEnd   = end;
}

// A two-operator FM electric piano: a bright, fast-fading bell over a slower body.
ChordPreviewNote make_epiano(int root) {
    ChordPreviewNote n;
    n.rootMidi = root;
    const double sr = n.sampleRate, f = 440.0 * std::pow(2.0, (root - 69) / 12.0);
    const int len = static_cast<int>(sr * 2.5), fade = static_cast<int>(sr * 0.3);
    std::vector<float> x(static_cast<size_t>(len));
    for (int i = 0; i < len; ++i) {
        const double t     = i / sr;
        const double index = 1.6 * std::exp(-t * 2.5) + 0.15;
        double v = std::sin(kTwoPi * f * t + index * std::sin(kTwoPi * f * t)) * std::exp(-t * 1.1);
        v += 0.15 * std::sin(kTwoPi * f * 7.0 * t) * std::exp(-t * 12.0);   // the tine
        v *= std::min(1.0, t / 0.003);
        if (i >= len - fade) v *= static_cast<double>(len - i) / fade;
        x[static_cast<size_t>(i)] = static_cast<float>(v);
    }
    store(x, n);
    return n;
}

// Three detuned band-limited saws and a sub, softened by two low-passes, slow in, looped.
ChordPreviewNote make_pad(int root) {
    ChordPreviewNote n;
    n.rootMidi = root;
    const double sr = n.sampleRate, f = 440.0 * std::pow(2.0, (root - 69) / 12.0);
    const int len = static_cast<int>(sr * 2.4);
    const double detune[3] = {-0.08, 0.0, 0.08};
    double phase[3] = {0.0, 0.33, 0.67}, sub = 0.0, lp1 = 0.0, lp2 = 0.0;
    const double cut = 1.0 - std::exp(-kTwoPi * std::min(6000.0, f * 6.0) / sr);
    std::vector<float> x(static_cast<size_t>(len));
    for (int i = 0; i < len; ++i) {
        double v = 0.0;
        for (int o = 0; o < 3; ++o) {
            const double dt = f * std::pow(2.0, detune[o] / 12.0) / sr;
            double p = phase[o], s = 2.0 * p - 1.0;
            // polyBLEP at the wrap
            if (p < dt)            { const double q = p / dt;         s -= q + q - q * q - 1.0; }
            else if (p > 1.0 - dt) { const double q = (p - 1.0) / dt; s -= q * q + q + q + 1.0; }
            v += s;
            phase[o] = p + dt - std::floor(p + dt);
        }
        v += 0.9 * std::sin(sub);
        sub += kTwoPi * f * 0.5 / sr;
        lp1 += cut * (v - lp1);
        lp2 += cut * (lp1 - lp2);
        x[static_cast<size_t>(i)] = static_cast<float>(lp2 * std::min(1.0, (i / sr) / 0.3));
    }
    bake_loop(x, static_cast<int>(sr * 1.0), len, static_cast<int>(sr * 0.4), n);
    store(x, n);
    return n;
}

}  // namespace

bool parse_preview_wav(const std::string& b, ChordPreviewNote& out) {
    if (b.size() < 12 || b.compare(0, 4, "RIFF") != 0 || b.compare(8, 4, "WAVE") != 0) return false;
    int channels = 0, bits = 0, rate = 0, format = 0;
    size_t dataAt = 0, dataSize = 0;
    int64_t loopStart = -1, loopEnd = -1;
    for (size_t at = 12; at + 8 <= b.size();) {
        const uint32_t size = u32(b, at + 4);
        const size_t body = at + 8;
        if (size > b.size() - body) return false;
        if (b.compare(at, 4, "fmt ") == 0 && size >= 16) {
            format   = u16(b, body);
            channels = u16(b, body + 2);
            rate     = static_cast<int>(u32(b, body + 4));
            bits     = u16(b, body + 14);
        } else if (b.compare(at, 4, "data") == 0) {
            dataAt = body;
            dataSize = size;
        } else if (b.compare(at, 4, "smpl") == 0 && size >= 60 && u32(b, body + 28) >= 1) {
            loopStart = u32(b, body + 36 + 8);
            loopEnd   = static_cast<int64_t>(u32(b, body + 36 + 12)) + 1;   // stored inclusive
        }
        at = body + size + (size & 1u);
    }
    if ((format != 1 && format != 0xFFFE) || bits != 16 || channels < 1 || channels > 8 || rate < 8000 ||
        rate > 192000 || dataAt == 0)
        return false;
    const size_t frames = std::min<size_t>(dataSize / (2u * static_cast<size_t>(channels)), size_t{1} << 22);
    if (frames < 2) return false;
    out.pcm.resize(frames);
    for (size_t i = 0; i < frames; ++i) {
        int sum = 0;
        for (int c = 0; c < channels; ++c)
            sum += static_cast<int16_t>(u16(b, dataAt + (i * static_cast<size_t>(channels) + static_cast<size_t>(c)) * 2));
        out.pcm[i] = static_cast<int16_t>(sum / channels);
    }
    out.sampleRate = rate;
    out.loopStart = out.loopEnd = 0;
    if (loopStart >= 0 && loopEnd > loopStart + 1 && loopEnd <= static_cast<int64_t>(frames)) {
        out.loopStart = static_cast<int>(loopStart);
        out.loopEnd   = static_cast<int>(loopEnd);
    }
    return true;
}

std::vector<ChordPreviewSound> load_chord_preview_sounds(const BundledReader& read) {
    struct File { const char* name; int root; };
    const File files[CHORD_SOUND_COUNT][2] = {
        {{"piano-c4", 60}, {"piano-c6", 84}},
        {{nullptr, 0}, {nullptr, 0}},   // E.PIANO, made here
        {{nullptr, 0}, {nullptr, 0}},   // PAD, made here
        {{"strings-c4", 60}, {"strings-d5", 74}},
        {{"violin-c4", 60}, {"violin-c6", 84}},
        {{"bowed-c4", 60}, {"bowed-c5", 72}},
        {{"organ-c4", 60}, {"organ-c6", 84}},
        {{"harp-d4", 62}, {"harp-c5", 72}},
        {{"vibes-d4", 62}, {"vibes-c5", 72}},
    };
    std::vector<ChordPreviewSound> bank(CHORD_SOUND_COUNT);
    bank[1].notes = {make_epiano(60), make_epiano(84)};
    bank[2].notes = {make_pad(60), make_pad(84)};
    for (int s = 0; s < CHORD_SOUND_COUNT; ++s)
        for (const File& f : files[s]) {
            std::string bytes;
            ChordPreviewNote n;
            n.rootMidi = f.root;
            if (f.name && read && read(std::string("Preview/Chords/") + f.name + ".wav", bytes) &&
                parse_preview_wav(bytes, n))
                bank[static_cast<size_t>(s)].notes.push_back(std::move(n));
        }
    return bank;
}

void ChordPreview::install(std::vector<ChordPreviewSound> bank) {
    if (ready_.load(std::memory_order_acquire)) return;   // once: the audio thread may be reading it
    bank_ = std::move(bank);
    ready_.store(true, std::memory_order_release);
}

void ChordPreview::play(int sound, const int* cents, int count) {
    static_assert(CHORD_SOUND_COUNT <= 16 && SLOTS == 4, "the word has 4 bits of sound and 4 notes");
    count = std::clamp(count, 0, SLOTS);
    uint64_t w = uint64_t{1} << 63 | static_cast<uint64_t>(std::clamp(sound, 0, 15)) << 59 |
                 static_cast<uint64_t>(count) << 56;
    for (int k = 0; k < count; ++k) w |= static_cast<uint64_t>(std::clamp(cents[k], 0, 0x3FFF)) << (14 * k);
    word_.store(w, std::memory_order_relaxed);
}

void ChordPreview::stop() { word_.store(0, std::memory_order_relaxed); }

void ChordPreview::releaseSlot(int slot, float seconds, float sampleRate) {
    const int v = slotVoice_[slot];
    slotVoice_[slot] = -1;
    if (v >= 0 && voices_[v].note) voices_[v].release = 1.0f / std::max(1.0f, seconds * sampleRate);
}

void ChordPreview::startVoice(int slot, int sound, int cents, float sampleRate) {
    if (sound < 0 || sound >= static_cast<int>(bank_.size())) return;
    const auto& notes = bank_[static_cast<size_t>(sound)].notes;
    if (notes.empty()) return;
    const ChordPreviewNote* best = &notes[0];
    for (const auto& n : notes)
        if (std::abs(n.rootMidi * 100 - cents) < std::abs(best->rootMidi * 100 - cents)) best = &n;

    // A free voice, else the quietest one fading out (at most four hold, so one always fades).
    int pick = -1;
    for (int v = 0; v < VOICES && pick < 0; ++v)
        if (!voices_[v].note) pick = v;
    if (pick < 0)
        for (int v = 0; v < VOICES; ++v)
            if (voices_[v].release > 0.0f && (pick < 0 || voices_[v].env < voices_[pick].env)) pick = v;
    if (pick < 0) return;
    for (int& sv : slotVoice_)
        if (sv == pick) sv = -1;

    Voice& v  = voices_[pick];
    v.note    = best;
    v.pos     = 0.0;
    v.step    = std::pow(2.0, (cents - best->rootMidi * 100) / 1200.0) * best->sampleRate / sampleRate;
    v.env     = 0.0f;
    v.attack  = 1.0f / std::max(1.0f, 0.004f * sampleRate);
    v.release = 0.0f;
    slotVoice_[slot] = pick;
}

void ChordPreview::render(float* out, int frames, int channels, float sampleRate) {
    if (!ready_.load(std::memory_order_acquire) || sampleRate <= 0.0f || channels <= 0) return;
    const uint64_t w = word_.load(std::memory_order_relaxed);
    if (w != applied_) {
        auto want = [](uint64_t x, int k, int& sound, int& cents) {
            if (!(x >> 63) || k >= static_cast<int>((x >> 56) & 7)) return false;
            sound = static_cast<int>((x >> 59) & 15);
            cents = static_cast<int>((x >> (14 * k)) & 0x3FFF);
            return true;
        };
        for (int k = 0; k < SLOTS; ++k) {
            int s0 = 0, m0 = 0, s1 = 0, m1 = 0;
            const bool had = want(applied_, k, s0, m0), has = want(w, k, s1, m1);
            const bool same = had && has && s0 == s1 && m0 == m1;
            if (had && !same) releaseSlot(k, has ? 0.04f : 0.15f, sampleRate);
            if (has && !same) startVoice(k, s1, m1, sampleRate);
        }
        applied_ = w;
    }

    constexpr float kGain = 0.2f / 32768.0f;
    for (Voice& v : voices_) {
        if (!v.note) continue;
        const ChordPreviewNote& n = *v.note;
        const int len = static_cast<int>(n.pcm.size());
        const bool loops = n.loopEnd > 0;
        for (int i = 0; i < frames; ++i) {
            if (!loops && v.pos >= len - 1) { v.note = nullptr; break; }
            if (v.release > 0.0f) {
                v.env -= v.release;
                if (v.env <= 0.0f) { v.note = nullptr; break; }
            } else if (v.env < 1.0f) {
                v.env = std::min(1.0f, v.env + v.attack);
            }
            const int   idx  = static_cast<int>(v.pos);
            const float frac = static_cast<float>(v.pos - idx);
            const int   next = (loops && idx + 1 >= n.loopEnd) ? n.loopStart : idx + 1;
            const float a = n.pcm[static_cast<size_t>(idx)], b = n.pcm[static_cast<size_t>(next)];
            const float s = (a + (b - a) * frac) * v.env * kGain;
            for (int c = 0; c < channels; ++c) out[i * channels + c] += s;
            v.pos += v.step;
            if (loops) while (v.pos >= n.loopEnd) v.pos -= n.loopEnd - n.loopStart;
        }
    }
}

}  // namespace pt
