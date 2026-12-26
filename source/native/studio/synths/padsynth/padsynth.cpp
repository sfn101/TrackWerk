// PADsynth: ZynAddSubFX's PADsynth algorithm as a TrackWerk folder synth. Adapter: GPL-3.0-or-later (ZynAddSubFX is
// GPL-2.0-or-later; upstream/ holds the reference files and upstream/COMMIT the exact commit).
//
// PADsynth spreads every harmonic of a tone over a band of frequencies (a profile, Bandwidth cents wide, wider for
// the higher harmonics), gives every bin a random phase and makes one long looping sample per half octave with a
// single inverse FFT: a pad with the slow, shimmering movement of a big ensemble, from a plain table read. As in
// ZynAddSubFX (PADnoteParameters): getprofile, getNhr, setPbandwidth, Pbwscale_translate,
// generatespectrum_bandwidthMode and sampleGenerator at its default quality (samples from C4 / 2^1.75 to
// C4 * 2^1.75, two per octave), and PADnote's playback (the nearest sample, a random start, cubic interpolation).
//
// The tables are built off the audio thread: the first preset's in info(), the rest on a worker thread when a note
// asks for them, into a pool of six that every voice shares (a table in use is never rebuilt). The table settings
// (every knob but Attack and Release, and macros A and B) are read at a note's start; a note whose table isn't
// built yet waits for it (tens of milliseconds). The inverse FFT is TrackWerk's KISS FFT (native/kissfft).
//
// Not ZynAddSubFX's: the harmonic content. Zyn takes it from its OscilGen (a whole oscillator editor); here eight
// recipes (Saw, Square, Organ, Choir, Strings, Bell, Soft, Hollow), a Brightness tilt and a Vowel (three formant
// bands, as Zyn's Resonance draws them by hand). Attack and Release are the voice's own (ownsRelease). Left out:
// Zyn's discrete and continuous modes (the bandwidth mode is PADsynth), its filter, LFOs, envelopes other than the
// amplitude's (the instrument side), stereo (built ahead: the right channel would read half a sample later).
//   macro A  Bandwidth   narrow to huge; centre = as stored (read at note start)
//   macro B  Brightness  dark to bright; centre = as stored (read at note start)
//   macro C  Release     the fade after the note-off; centre = as stored
#include "synth.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <thread>
#include <vector>

#include "kiss_fft.h"
#include "songcore/seqlock.h"

namespace tw_synth_padsynth {
namespace {

constexpr float kFs = 48000.f;
constexpr int kSamples = 8, kExtra = 5, kHarmonics = 256, kProfile = 512, kSlots = 6;
constexpr float kPi = 3.1415926f;

enum K {
    kHarm, kBright, kBandwidth, kBwScale, kProfileType, kProfileWidth, kOvertones, kOverPar1, kVowel,
    kAttack, kRelease,
    kOverPar2, kOverPar3, kProfileSize, kStretch, kModDepth, kModFreq, kHalf, kAmpType, kAmpMode, kAmpPar1, kAmpPar2,
    kAutoscale, kQuality, kCount
};
constexpr int kShown = kRelease + 1;

inline int choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }
inline int clampByte(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
// A knob moved by its macro, in whole bytes: the macro's centre (preset value 128) leaves the knob as stored.
inline int mixByte(int byte, float macro) { return clampByte(byte + static_cast<int>(std::floor(macro * 255.f + 0.5f)) - 128); }

// Everything a table is made from: the table knobs as bytes (A and B already applied).
struct Key {
    uint8_t v[kCount];
    bool operator==(const Key& o) const { return std::memcmp(v, o.v, sizeof v) == 0; }
};
Key key_of(const int* k, float a, float b) {
    Key key{};
    for (int i = 0; i < kCount; ++i) key.v[i] = static_cast<uint8_t>(clampByte(k[i]));
    key.v[kBandwidth] = static_cast<uint8_t>(mixByte(k[kBandwidth], a));
    key.v[kBright] = static_cast<uint8_t>(mixByte(k[kBright], b));
    key.v[kAttack] = key.v[kRelease] = 0;   // the voice's own, no part of the table
    return key;
}

// ZynAddSubFX's parameters, from the bytes (Php.* and Pbandwidth are 0..127 / 0..1000 there).
struct Pars {
    int baseType, basePar1, width, freqmult, modPar1, modFreq, onehalf, ampType, ampMode, ampPar1, ampPar2;
    bool autoscale;
    int bandwidth, bwscale, hrType, hrPar1, hrPar2, hrPar3, harm, vowel, quality;
    float bright;
    explicit Pars(const Key& k) {
        const uint8_t* v = k.v;
        baseType = choice(v[kProfileType], 3); basePar1 = v[kProfileWidth] / 2; width = v[kProfileSize] / 2;
        freqmult = v[kStretch] / 2; modPar1 = v[kModDepth] / 2; modFreq = v[kModFreq] / 2; onehalf = choice(v[kHalf], 3);
        ampType = choice(v[kAmpType], 4); ampMode = choice(v[kAmpMode], 4); ampPar1 = v[kAmpPar1] / 2; ampPar2 = v[kAmpPar2] / 2;
        autoscale = choice(v[kAutoscale], 2) == 1;
        bandwidth = v[kBandwidth] * 1000 / 255; bwscale = choice(v[kBwScale], 8);
        hrType = choice(v[kOvertones], 8); hrPar1 = v[kOverPar1]; hrPar2 = v[kOverPar2]; hrPar3 = v[kOverPar3];
        harm = choice(v[kHarm], 8); vowel = choice(v[kVowel], 6); quality = choice(v[kQuality], 4);
        bright = (v[kBright] - 128) / 128.f;   // -1 .. 1
    }
};

// PADnoteParameters::getprofile
float getprofile(const Pars& P, float* smp, int size) {
    for (int i = 0; i < size; ++i) smp[i] = 0.f;
    const int supersample = 16;
    const float basepar = std::pow(2.f, (1.f - P.basePar1 / 127.f) * 12.f);
    const float freqmult = std::floor(std::pow(2.f, P.freqmult / 127.f * 5.f) + 0.000001f);
    const float modfreq = std::floor(std::pow(2.f, P.modFreq / 127.f * 5.f) + 0.000001f);
    const float modpar1 = std::pow(P.modPar1 / 127.f, 4.f) * 5.f / std::sqrt(modfreq);
    const float amppar1 = std::pow(2.f, std::pow(P.ampPar1 / 127.f, 2.f) * 10.f) - 0.999f;
    const float amppar2 = (1.f - P.ampPar2 / 127.f) * 0.998f + 0.001f;
    const float width = std::pow(150.f / (P.width + 22.f), 2.f);
    for (int i = 0; i < size * supersample; ++i) {
        bool makezero = false;
        float x = i * 1.f / (size * static_cast<float>(supersample));
        float origx = x;
        x = (x - 0.5f) * width + 0.5f;
        if (x < 0.f) { x = 0.f; makezero = true; }
        else if (x > 1.f) { x = 1.f; makezero = true; }
        if (P.onehalf == 1) x = x * 0.5f + 0.5f;
        else if (P.onehalf == 2) x = x * 0.5f;
        const float xb = x;
        x *= freqmult;
        x += std::sin(xb * kPi * modfreq) * modpar1;
        x = std::fmod(x + 1000.f, 1.f) * 2.f - 1.f;
        float f;
        switch (P.baseType) {
            case 1: f = std::exp(-(x * x) * basepar); f = f < 0.4f ? 0.f : 1.f; break;
            case 2: f = std::exp(-std::fabs(x) * std::sqrt(basepar)); break;
            default: f = std::exp(-(x * x) * basepar); break;
        }
        if (makezero) f = 0.f;
        float amp = 1.f;
        origx = origx * 2.f - 1.f;
        switch (P.ampType) {
            case 1: amp = std::exp(-(origx * origx) * 10.f * amppar1); break;
            case 2: amp = 0.5f * (1.f + std::cos(kPi * origx * std::sqrt(amppar1 * 4.f + 1.f))); break;
            case 3: amp = 1.f / (std::pow(origx * (amppar1 * 2.f + 0.8f), 14.f) + 1.f); break;
            default: break;
        }
        float fin = f;
        if (P.ampType != 0) {
            switch (P.ampMode) {
                case 0: fin = amp * (1.f - amppar2) + fin * amppar2; break;
                case 1: fin *= amp * (1.f - amppar2) + amppar2; break;
                case 2: fin = fin / (amp + std::pow(amppar2, 4.f) * 20.f + 0.0001f); break;
                default: fin = amp / (fin + std::pow(amppar2, 4.f) * 20.f + 0.0001f); break;
            }
        }
        smp[i / supersample] += fin / supersample;
    }
    float max = 0.f;
    for (int i = 0; i < size; ++i) {
        if (smp[i] < 0.f) smp[i] = 0.f;
        if (smp[i] > max) max = smp[i];
    }
    if (max < 0.00001f) max = 1.f;
    for (int i = 0; i < size; ++i) smp[i] /= max;
    if (!P.autoscale) return 0.5f;
    float sum = 0.f;
    int i;
    for (i = 0; i < size / 2 - 2; ++i) {
        sum += smp[i] * smp[i] + smp[size - i - 1] * smp[size - i - 1];
        if (sum >= 4.f) break;
    }
    return 1.f - 2.f * i / static_cast<float>(size);
}

// PADnoteParameters::getNhr: where harmonic n sits (1 = the fundamental), the Overtones knobs.
float getNhr(const Pars& P, int n) {
    float result = 1.f;
    const float par1 = std::pow(10.f, -(1.f - P.hrPar1 / 255.f) * 3.f), par2 = P.hrPar2 / 255.f, n0 = n - 1.f;
    float tmp = 0.f;
    int thresh = 0;
    switch (P.hrType) {
        case 1: thresh = static_cast<int>(par2 * par2 * 100.f) + 1;
                result = n < thresh ? n : 1.f + n0 + (n0 - thresh + 1.f) * par1 * 8.f; break;
        case 2: thresh = static_cast<int>(par2 * par2 * 100.f) + 1;
                result = n < thresh ? n : 1.f + n0 - (n0 - thresh + 1.f) * par1 * 0.90f; break;
        case 3: tmp = par1 * 100.f + 1.f; result = std::pow(n0 / tmp, 1.f - par2 * 0.8f) * tmp + 1.f; break;
        case 4: result = n0 * (1.f - par1) + std::pow(n0 * 0.1f, par2 * 3.f + 1.f) * par1 * 10.f + 1.f; break;
        case 5: result = n0 + std::sin(n0 * par2 * par2 * kPi * 0.999f) * std::sqrt(par1) * 2.f + 1.f; break;
        case 6: tmp = std::pow(par2 * 2.f, 2.f) + 0.1f; result = n0 * std::pow(1.f + par1 * std::pow(n0 * 0.8f, tmp), tmp) + 1.f; break;
        case 7: result = (n + P.hrPar1 / 255.f) / (P.hrPar1 / 255.f + 1); break;
        default: result = static_cast<float>(n); break;
    }
    const float par3 = P.hrPar3 / 255.f, ir = std::floor(result + 0.5f);
    return ir + (1.f - par3) * (result - ir);
}

// The harmonic content (Zyn: OscilGen): harmonic n's amplitude for a recipe, the Brightness tilt and the Vowel.
float harmonic(const Pars& P, int n, float hz) {
    static const float kVowels[5][3] = {{800, 1150, 2900}, {400, 1600, 2700}, {270, 2300, 3000}, {450, 800, 2830}, {325, 700, 2530}};
    float a;
    switch (P.harm) {
        case 1: a = n % 2 ? 1.f / n : 0.f; break;                                      // Square
        case 2: a = (n == 1 || n == 2 || n == 3 || n == 4 || n == 6 || n == 8) ? 1.f / std::sqrt(static_cast<float>(n)) : 0.f; break;   // Organ
        case 3: a = 1.f / n; break;                                                      // Choir (with its vowel)
        case 4: a = std::pow(static_cast<float>(n), -0.8f) * (n % 2 ? 1.f : 0.7f); break;   // Strings
        case 5: a = (n == 1 || n == 3 || n == 5 || n == 8 || n == 11) ? 1.f / std::sqrt(static_cast<float>(n)) : 0.f; break;   // Bell
        case 6: a = 1.f / (static_cast<float>(n) * n); break;                            // Soft
        case 7: a = n % 2 ? 1.f / (static_cast<float>(n) * n) : 0.3f / n; break;         // Hollow
        default: a = 1.f / n; break;                                                     // Saw
    }
    a *= std::pow(static_cast<float>(n), P.bright);
    if (P.vowel > 0 && a > 0.f) {
        float r = 0.1f;
        for (int f = 0; f < 3; ++f) {
            const float d = std::log2(hz / kVowels[P.vowel - 1][f]) / 0.18f;
            r += (f == 0 ? 1.f : f == 1 ? 0.6f : 0.3f) * std::exp(-0.5f * d * d);
        }
        a *= r;
    }
    return a;
}

// Pbwscale_translate, setPbandwidth, generatespectrum_bandwidthMode (the resonance is the Vowel, in harmonic()).
void spectrum_of(const Pars& P, float* spectrum, int size, float basefreq, const float* profile, float bwadjust) {
    std::memset(spectrum, 0, sizeof(float) * size);
    static const float kPower[8] = {1.f, 0.f, 0.25f, 0.5f, 0.75f, 1.5f, 2.f, -0.5f};
    const float power = kPower[P.bwscale];
    const float bandwidthcents = std::pow(10.f, std::pow(P.bandwidth / 1000.f, 1.1f) * 4.f) * 0.25f;
    for (int nh = 1; nh <= kHarmonics; ++nh) {
        const float realfreq = getNhr(P, nh) * basefreq;
        if (realfreq > kFs * 0.49999f || realfreq < 20.f) break;
        const float amp = harmonic(P, nh, realfreq);
        if (amp < 1e-4f) continue;
        const float bw = ((std::pow(2.f, bandwidthcents / 1200.f) - 1.f) * basefreq / bwadjust) * std::pow(realfreq / basefreq, power);
        const int ibw = static_cast<int>(bw / (kFs * 0.5f) * size) + 1;
        if (ibw > kProfile) {
            const float rap = std::sqrt(static_cast<float>(kProfile) / ibw);
            const int cfreq = static_cast<int>(realfreq / (kFs * 0.5f) * size) - ibw / 2;
            for (int i = 0; i < ibw; ++i) {
                const int src = static_cast<int>(i * rap * rap), sp = i + cfreq;
                if (sp < 0) continue;
                if (sp >= size) break;
                spectrum[sp] += amp * profile[src] * rap;
            }
        } else {
            const float rap = std::sqrt(static_cast<float>(ibw) / kProfile);
            const float ibase = realfreq / (kFs * 0.5f) * size;
            for (int i = 0; i < kProfile; ++i) {
                const float fs = (i / static_cast<float>(kProfile) - 0.5f) * ibw + ibase;
                const int sp = static_cast<int>(fs);
                const float fr = fs - sp;
                if (sp <= 0) continue;
                if (sp >= size - 1) break;
                spectrum[sp] += amp * profile[i] * rap * (1.f - fr);
                spectrum[sp + 1] += amp * profile[i] * rap * fr;
            }
        }
    }
}

// One set of samples. Built by the worker (or info()) while `ready` is false; read-only while it is true.
// users: the voices holding it. A voice counts itself in, then checks `ready`; the builder clears `ready`, then
// checks `users` (both sequentially consistent), so a table is never rebuilt under a voice.
struct Table {
    std::atomic<int> users{0};
    std::atomic<bool> ready{false};
    Key key{};
    int size = 0;
    uint32_t stamp = 0;   // the worker's, for picking the oldest
    float baseHz[kSamples] = {};
    std::vector<float> data;   // kSamples * (size + kExtra)
    const float* sample(int n) const { return data.data() + static_cast<size_t>(n) * (size + kExtra); }

    // PADnoteParameters::sampleGenerator at Zyn's default quality settings but the sample size.
    void build(const Key& k) {
        const Pars P(k);
        key = k;
        size = 1 << (15 + P.quality);   // 32k, 64k, 128k (Zyn's default), 256k
        const int spectrumsize = size / 2;
        float profile[kProfile];
        const float bwadjust = getprofile(P, profile, kProfile);
        const float basefreq = 65.406f * 4.f;   // basenote 4: C4
        data.assign(static_cast<size_t>(kSamples) * (size + kExtra), 0.f);
        std::vector<float> spectrum(spectrumsize);
        std::vector<kiss_fft_cpx> freq(size), time(size);
        kiss_fft_cfg cfg = kiss_fft_alloc(size, 1, nullptr, nullptr);
        uint32_t seed = 2166136261u;   // the phases: from the key, so a table is the same every time it's built
        for (uint8_t b : k.v) seed = (seed ^ b) * 16777619u;
        for (int n = 0; n < kSamples; ++n) {
            const float f = basefreq * std::pow(2.f, n * 0.5f - 1.75f);   // adj: (oct + 1) n / samplemax, centred
            spectrum_of(P, spectrum.data(), spectrumsize, f, profile, bwadjust);
            freq[0] = {0.f, 0.f};
            freq[spectrumsize] = {0.f, 0.f};
            for (int i = 1; i < spectrumsize; ++i) {   // random phases; the upper half mirrors, so the result is real
                seed = seed * 1664525u + 1013904223u;
                const float ph = (seed >> 8) * (1.f / 16777216.f) * 2.f * kPi;
                freq[i] = {spectrum[i] * std::cos(ph), spectrum[i] * std::sin(ph)};
                freq[size - i] = {freq[i].r, -freq[i].i};
            }
            kiss_fft(cfg, freq.data(), time.data());
            float* smp = data.data() + static_cast<size_t>(n) * (size + kExtra);
            float rms = 0.f;
            for (int i = 0; i < size; ++i) { smp[i] = time[i].r; rms += smp[i] * smp[i]; }
            rms = std::sqrt(rms);
            if (rms < 0.000001f) rms = 1.f;
            rms *= std::sqrt(262144.f / size);
            for (int i = 0; i < size; ++i) smp[i] *= 1.f / rms * 50.f;
            for (int i = 0; i < kExtra; ++i) smp[i + size] = smp[i];
            baseHz[n] = f;
        }
        kiss_fft_free(cfg);
    }
};

struct Pool {
    Table t[kSlots];
    SeqPublisher<Key> request;   // the audio thread asks, the worker reads
    uint32_t clock = 0;
    // The audio thread: a ready table with this key, counted as used; nullptr if none.
    Table* acquire(const Key& k) {
        for (Table& tb : t) {
            tb.users.fetch_add(1);
            if (tb.ready.load() && tb.key == k) return &tb;
            tb.users.fetch_sub(1);
        }
        return nullptr;
    }
    // The worker: build `k` unless it's there, into a free slot or the oldest unused one. False: every table is
    // playing, try again later.
    bool make(const Key& k) {
        Table* best = nullptr;
        for (Table& tb : t) {
            if (tb.ready.load() && tb.key == k) return true;
            if (!tb.ready.load()) { best = &tb; break; }
            if (tb.users.load() == 0 && (!best || tb.stamp < best->stamp)) best = &tb;
        }
        if (!best) return false;
        if (best->ready.load()) {
            best->ready.store(false);
            if (best->users.load() != 0) { best->ready.store(true); return false; }
        }
        best->build(k);
        best->stamp = ++clock;
        best->ready.store(true);
        return true;
    }
    void worker() {
        uint32_t seen = 0;
        Key k{};
        bool pending = false;
        for (;;) {
            if (request.read(k, seen)) pending = true;
            if (pending && make(k)) pending = false;
            else std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
};
Pool* g_pool = nullptr;   // never freed: the worker may still run while the program ends
Key g_asked{};            // the audio thread's last request (one writer)

class Voice final : public studio::FolderVoice {
public:
    ~Voice() override { drop(); }
    void start(float hz) override {
        drop();
        rnd_ = rnd_ * 1664525u + 1013904223u + 0x9E3779B9u;   // PADnote: a random start in the sample
        waiting_ = true;
        released_ = false;
        env_ = 0.f;
        startHz_ = clampHz(hz);
    }
    void release() override { released_ = true; }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        if (waiting_) {
            const Key key = key_of(k, a, b);
            if (!(key == g_asked)) { g_asked = key; g_pool->request.publish(key); }
            table_ = g_pool->acquire(key);
            // Offline render only (never the app's audio thread): wait up to 2 s for the worker's table.
            for (int tries = 0; !table_ && studio::folder_offline.load() && tries < 2000; ++tries) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                table_ = g_pool->acquire(key);
            }
            if (table_) {
                waiting_ = false;
                float best = 1e9f;   // PADnote: the sample nearest the note
                for (int n = 0; n < kSamples; ++n) {
                    const float d = std::fabs(std::log2(startHz_ / table_->baseHz[n]));
                    if (d < best) best = d, nsample_ = n;
                }
                pos_ = static_cast<int>((rnd_ >> 8) % static_cast<uint32_t>(table_->size));
                frac_ = 0.f;
            } else if (released_) {
                waiting_ = false;   // never came: the note is over
            }
        }
        if (!table_) { std::fill(out, out + frames, 0.f); return; }
        const float atk = 0.002f * std::pow(2000.f, k[kAttack] / 255.f);    // 2 ms .. 4 s
        const float rel = 0.01f * std::pow(800.f, mixByte(k[kRelease], c) / 255.f);   // 10 ms .. 8 s
        const float up = 1.f / (atk * kFs), down = std::exp(-6.9f / (rel * kFs));   // -60 dB over the release
        const float* s = table_->sample(nsample_);
        const int size = table_->size;
        const float inc = clampHz(hz) / table_->baseHz[nsample_];
        for (int i = 0; i < frames; ++i) {
            if (released_) { env_ *= down; if (env_ < 1e-4f) env_ = 0.f; }
            else if (env_ < 1.f) env_ = std::min(1.f, env_ + up);
            // PADnote::Compute_Cubic
            const float xm1 = s[pos_], x0 = s[pos_ + 1], x1 = s[pos_ + 2], x2 = s[pos_ + 3];
            const float ca = (3.f * (x0 - x1) - xm1 + x2) * 0.5f, cb = 2.f * x1 + xm1 - (5.f * x0 + x2) * 0.5f, cc = (x1 - xm1) * 0.5f;
            out[i] = ((((ca * frac_) + cb) * frac_ + cc) * frac_ + x0) * env_ * kTrim;
            frac_ += inc;
            const int adv = static_cast<int>(frac_);
            pos_ += adv;
            frac_ -= adv;
            if (pos_ >= size) pos_ %= size;
        }
    }

private:
    static constexpr float kTrim = 2.0f;   // Zyn's RMS-normalised samples (x50, about 0.1 RMS) to a peak near 0.6 (measured)
    static float clampHz(float hz) { return hz >= 8.f ? (hz <= 12000.f ? hz : 12000.f) : 8.f; }   // also NaN
    void drop() { if (table_) table_->users.fetch_sub(1); table_ = nullptr; }
    Table* table_ = nullptr;
    int nsample_ = 0, pos_ = 0;
    float frac_ = 0.f, env_ = 0.f, startHz_ = 440.f;
    uint32_t rnd_ = 0x12345678u;
    bool waiting_ = false, released_ = false;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

}  // namespace

const studio::FolderSynthInfo& info() {
    static const char* const kHarms[] = {"Saw", "Square", "Organ", "Choir", "Strings", "Bell", "Soft", "Hollow"};
    static const char* const kScales[] = {"Normal", "Equal Hz", "Quarter", "Half", "75%", "1.5x", "Double", "Inv. half"};
    static const char* const kProfiles[] = {"Gauss", "Square", "Double exp"};
    static const char* const kOvers[] = {"Harmonic", "ShiftU", "ShiftL", "PowerU", "PowerL", "Sine", "Power", "Shift"};
    static const char* const kVowelNames[] = {"Off", "A", "E", "I", "O", "U"};
    static const char* const kHalves[] = {"Full", "Upper", "Lower"};
    static const char* const kAmpTypes[] = {"Off", "Gauss", "Sine", "Flat"};
    static const char* const kAmpModes[] = {"Sum", "Mult", "Div 1", "Div 2"};
    static const char* const kOffOn[] = {"Off", "On"};
    static const char* const kQualities[] = {"32k", "64k", "128k", "256k"};
    auto ch = [](int n, int count) { return (n * 256 + 128) / count; };   // the byte of choice n
    static const studio::FolderControl kControls[kCount] = {
        {"Harmonics", "Harmonics", "", ch(0, 8), 8, kHarms, 0, true},
        {"Brightness", "Harmonics", "", 128, 0, nullptr, 0, true},
        {"Bandwidth", "Bandwidth", "", 128, 0, nullptr, 0, true},                 // Zyn's Pbandwidth 500 of 1000: 32 cents
        {"Bw scale", "Bandwidth", "", ch(0, 8), 8, kScales, 0, true},
        {"Profile", "Profile", "", ch(0, 3), 3, kProfiles, 0, true},
        {"Profile width", "Profile", "", 160, 0, nullptr, 0, true},               // Zyn's base.par1 80 of 127
        {"Overtones", "Overtones", "", ch(0, 8), 8, kOvers, 0, true},
        {"Overtone amt", "Overtones", "", 0, 0, nullptr, 0, true},
        {"Vowel", "Harmonics", "", ch(0, 6), 6, kVowelNames, 0, true},
        {"Attack", "Envelope", "s", 90},                     // 2 ms .. 4 s: 0.03 s
        {"Release", "Envelope", "s", 150},                   // 10 ms .. 8 s: 0.5 s
        {"Overtone par2", "Overtones", "", 0, 0, nullptr, 0, true},
        {"Force harmonic", "Overtones", "%", 0, 0, nullptr, 0, true},
        {"Profile size", "Profile", "", 254, 0, nullptr, 0, true},                // Zyn's width 127
        {"Profile stretch", "Profile", "", 0, 0, nullptr, 0, true},               // Zyn's freqmult 0
        {"Profile mod", "Profile", "", 0, 0, nullptr, 0, true},
        {"Profile mod freq", "Profile", "", 60, 0, nullptr, 0, true},             // Zyn's modulator.freq 30
        {"Profile half", "Profile", "", ch(0, 3), 3, kHalves},
        {"Profile amp", "Profile", "", ch(0, 4), 4, kAmpTypes},
        {"Amp mode", "Profile", "", ch(0, 4), 4, kAmpModes},
        {"Amp par1", "Profile", "", 160},                    // Zyn's amp.par1 80
        {"Amp par2", "Profile", "", 128},                    // Zyn's amp.par2 64
        {"Autoscale", "Profile", "", ch(1, 2), 2, kOffOn},
        {"Quality", "Quality", "", ch(2, 4), 4, kQualities},
    };
    // Each preset: Harmonics, Brightness, Bandwidth, Bw scale, Profile, Profile width, Overtones, Overtone amt,
    // Vowel, Attack, Release; the hidden knobs at their defaults.
    const int H[8] = {ch(0, 8), ch(1, 8), ch(2, 8), ch(3, 8), ch(4, 8), ch(5, 8), ch(6, 8), ch(7, 8)};
    const int V[6] = {ch(0, 6), ch(1, 6), ch(2, 6), ch(3, 6), ch(4, 6), ch(5, 6)};
    const int G = ch(0, 3), DX = ch(2, 3), N = ch(0, 8), HALF = ch(3, 8), DBL = ch(6, 8);
    static const int kShownValues[][kShown] = {
        {H[0], 110, 150, N, G, 160, ch(0, 8), 0, V[0], 150, 170},       // Lush Pad
        {H[3], 120, 140, N, G, 160, ch(0, 8), 0, V[1], 170, 175},       // Aah Choir
        {H[3], 115, 135, N, G, 150, ch(0, 8), 0, V[4], 170, 175},       // Ooh Choir
        {H[4], 125, 120, N, G, 170, ch(0, 8), 0, V[0], 140, 160},       // Strings
        {H[4], 135, 105, HALF, G, 180, ch(0, 8), 0, V[0], 120, 150},    // Chamber Strings
        {H[6], 100, 175, DBL, G, 140, ch(0, 8), 0, V[0], 175, 190},     // Warm Swell
        {H[0], 150, 200, DBL, DX, 140, ch(0, 8), 0, V[0], 160, 200},    // Huge Wash
        {H[7], 110, 90, N, G, 170, ch(0, 8), 0, V[0], 130, 160},        // Hollow Pad
        {H[2], 120, 80, N, G, 180, ch(0, 8), 0, V[0], 100, 140},        // Ensemble Organ
        {H[5], 130, 110, N, G, 170, ch(4, 8), 90, V[0], 60, 200},       // Glass Bells
        {H[1], 100, 130, N, G, 160, ch(0, 8), 0, V[0], 150, 170},       // Square Pad
        {H[0], 90, 230, DBL, DX, 120, ch(0, 8), 0, V[0], 200, 220},     // Dark Drone
        {H[0], 160, 60, HALF, G, 190, ch(0, 8), 0, V[0], 110, 150},     // Bright Detuned
        {H[3], 140, 160, N, G, 150, ch(0, 8), 0, V[2], 160, 175},       // Ethereal Voices
        {H[6], 128, 128, N, G, 160, ch(1, 8), 60, V[0], 150, 170},      // Stretched Pad
        {H[4], 110, 150, N, DX, 150, ch(0, 8), 0, V[3], 180, 190},      // Slow Strings
    };
    constexpr int kPresets = sizeof kShownValues / sizeof kShownValues[0];
    static int kValues[kPresets][kCount];
    static const char* const kNames[kPresets] = {"Lush Pad", "Aah Choir", "Ooh Choir", "Strings", "Chamber Strings",
        "Warm Swell", "Huge Wash", "Hollow Pad", "Ensemble Organ", "Glass Bells", "Square Pad", "Dark Drone",
        "Bright Detuned", "Ethereal Voices", "Stretched Pad", "Slow Strings"};
    static studio::FolderPreset kPresetTable[kPresets];
    static const studio::FolderSynthInfo i = [&] {
        for (int p = 0; p < kPresets; ++p) {
            for (int c = 0; c < kCount; ++c) kValues[p][c] = c < kShown ? kShownValues[p][c] : kControls[c].def;
            kPresetTable[p] = {kNames[p], {128, 128, 128}, kValues[p]};
        }
        // The pool: the first preset's table now (as a note of it reads it: macros at their preset centre), the
        // rest on the worker when a note asks.
        g_pool = new Pool;
        g_pool->make(key_of(kValues[0], 128 / 255.f, 128 / 255.f));
        std::thread([] { g_pool->worker(); }).detach();
        return studio::FolderSynthInfo{
            "PADSYNTH", {"Bandwidth", "Brightness", "Release"}, 3, kControls, kCount, kShown, kPresetTable, kPresets,
            false, sizeof(Voice), alignof(Voice),
            [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
            {0, 0, 0}, true};
    }();
    return i;
}

}  // namespace tw_synth_padsynth
