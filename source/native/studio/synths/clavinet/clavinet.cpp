// CLAVINET's voice (synth.h): ToneWerk's HybridPlayer on its clavinet bank, one key per voice. GPL-3.0-or-later.
//
// What ToneWerk's Engine does for its keyboard (engine.cpp), done here for one TrackWerk note: the player runs at the
// bank's 44.1 kHz, a resampler takes it to 48 kHz, then the 7 Hz DC guard and the preset's level (out.trimDb -12).
// Where the Engine's resampler has a fixed ratio, this one follows `hz`: the note plays the nearest key of the bank
// (E1..E7) and slides, vibrato and fine tune move its rate (4-point Hermite; 44.1 to 48 kHz only upsamples).
#include "synth.h"

#include <atomic>
#include <cmath>
#include <cstring>
#include <new>
#include <utility>

#include "upstream/dsp.h"
#include "upstream/hybrid_bank.h"
#include "upstream/hybrid_clav_bank.h"

namespace tw_synth_clavinet {
namespace {

// The bank set_bank() accepted, or null: every note is silent. Published once and never freed, so the audio thread
// reads it without a lock.
std::atomic<const pmp::HybridBank*> gBank{nullptr};
const pmp::HybridBank& bank() {
    static const pmp::HybridBank none;
    const pmp::HybridBank* b = gBank.load(std::memory_order_acquire);
    return b ? *b : none;
}

enum K { kVelocity, kHardness, kDecay, kUnison, kStretch, kDamper, kRelease, kSlowShare, kSlowT60, kLevel, kCount };
constexpr int kShown = kRelease + 1;
constexpr int kPresets = 10;

// A knob moved by its macro: the centre leaves it as stored, the ends move it by half the range. 0..1.
float mix(int byte, float macro) {
    const float v = byte / 255.f + (macro - 0.5f);
    return v < 0.f ? 0.f : v > 1.f ? 1.f : v;
}
float unit(int byte) { return byte < 0 ? 0.f : byte > 255 ? 1.f : byte / 255.f; }
// -1..1 with byte 128 exactly 0 (the knobs whose centre is the bank as recorded).
double centred(float u) {
    const double s = (u * 255.0 - 128.0) / 127.0;
    return s < -1.0 ? -1.0 : s > 1.0 ? 1.0 : s;
}

class Voice final : public studio::FolderVoice {
public:
    Voice() {
        const pmp::HybridBank& b = bank();
        if (b.valid()) {
            pmp::HybridParams p;
            p.attackSlots = 4;   // one key per voice: a re-strike or two in its first 100 ms
            p.fadePool = 2;
            player_.reset(new pmp::HybridPlayer);
            if (!player_->prepare(b.rate(), b, p)) player_.reset();
        }
        hpf_.setup(7.0, 48000.0);
    }
    void start(float) override { pending_ = true; }
    // The key-up: the damper falls on the string (the bank's release time, scaled by Release).
    void release() override {
        if (player_ && key_ >= 0) player_->noteOff(key_);
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        if (!player_) {
            for (int i = 0; i < frames; ++i) out[i] = 0.f;
            return;
        }
        damper(k);
        if (pending_) strike(hz, a, b, c, k);
        const pmp::HybridBank& bk = bank();
        double keyHz = 440.0 * std::pow(2.0, (key_ - 69) / 12.0);
        double step = (hz > 0.f ? hz : keyHz) / keyHz * bk.rate() / 48000.0;
        step = step < 0.0625 ? 0.0625 : step > 4.0 ? 4.0 : step;   // also NaN: 4
        const float gain = static_cast<float>(std::pow(10.0, (-36.0 + 36.0 * unit(k[kLevel])) / 20.0));
        for (int i = 0; i < frames; ++i) {
            while (frac_ >= 1.0) {
                frac_ -= 1.0;
                x_[0] = x_[1]; x_[1] = x_[2]; x_[2] = x_[3];
                x_[3] = next();
            }
            const float t = static_cast<float>(frac_);
            const float c1 = 0.5f * (x_[2] - x_[0]);
            const float c2 = x_[0] - 2.5f * x_[1] + 2.f * x_[2] - 0.5f * x_[3];
            const float c3 = 0.5f * (x_[3] - x_[0]) + 1.5f * (x_[1] - x_[2]);
            out[i] = hpf_.process(((c3 * t + c2) * t + c1) * t + x_[1]) * gain;
            frac_ += step;
        }
    }

private:
    // A new note: a fresh player (a TrackWerk voice plays one note at a time), the voicing read now (it recomputes the
    // poles of every key, too heavy for every block), then the strike.
    void strike(float hz, float a, float b, float c, const int* k) {
        pending_ = false;
        const pmp::HybridBank& bk = bank();
        player_->reset();
        pmp::HybridVoicing v;
        const double hard = centred(mix(k[kHardness], a)), decay = centred(mix(k[kDecay], b));
        const double unison = centred(unit(k[kUnison]));
        v.hardness = hard * 200.0;                                       // ToneWerk's ranges
        v.decay = decay < 0 ? decay * 90.0 : decay * 300.0;
        v.unison = unison < 0 ? unison * 100.0 : unison * 200.0;
        v.stretch = centred(unit(k[kStretch])) * 20.0;
        player_->setVoicing(v);
        player_->setSlowPhase(0.5 * unit(k[kSlowShare]), 0.1 * std::pow(100.0, unit(k[kSlowT60])));
        const float note = 69.f + 12.f * std::log2((hz >= 8.f && hz <= 20000.f ? hz : 440.f) / 440.f);
        key_ = static_cast<int>(std::lround(note));
        key_ = key_ < bk.firstKey() ? bk.firstKey() : key_ > bk.lastKey() ? bk.lastKey() : key_;
        player_->noteOn(key_, 1 + static_cast<int>(std::lround(mix(k[kVelocity], c) * 126.f)));
        x_[0] = x_[1] = x_[2] = x_[3] = 0.f;
        frac_ = 0.0;
        have_ = used_ = 0;
        hpf_.reset();
    }
    // The damper's felt time and the release, read whenever they move (cheap: they act at the key-up).
    void damper(const int* k) {
        if (k[kDamper] != damperByte_) {
            damperByte_ = k[kDamper];
            player_->setDamper(unit(damperByte_) * 200.0, -1, -1);       // 0: the bank's
        }
        if (k[kRelease] != releaseByte_) {
            releaseByte_ = k[kRelease];
            const pmp::HybridBank& bk = bank();
            const double f = std::pow(2.0, 2.0 * centred(unit(releaseByte_)));   // 1/4 .. 4 x the bank's
            for (int n = 0; n < 128; ++n)
                t60_[n] = static_cast<float>(bk.key(n).releaseT60 * f);      // key() clamps to the bank's range
            player_->setReleaseT60(t60_);
        }
    }
    float next() {
        if (used_ >= have_) {
            player_->process(block_, kBlock);
            have_ = kBlock;
            used_ = 0;
        }
        return block_[used_++];
    }

    static constexpr int kBlock = 64;   // the player's own chunk
    std::unique_ptr<pmp::HybridPlayer> player_;
    pmp::HighPass1 hpf_;
    float block_[kBlock] = {};
    float x_[4] = {};
    float t60_[128] = {};
    double frac_ = 0.0;
    int have_ = 0, used_ = 0, key_ = -1;
    int damperByte_ = -1, releaseByte_ = -1;
    bool pending_ = false;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

}  // namespace

bool set_bank(std::vector<std::uint8_t> file) {
    if (gBank.load(std::memory_order_acquire)) return true;
    if (file.size() != pmp::kHybridClavBankSize) return false;
    static std::vector<std::uint8_t> image;
    static pmp::HybridBank attached;
    image = std::move(file);
    // HybridBank::attach needs 16-byte alignment, which a 32-bit allocator doesn't promise.
    if (reinterpret_cast<std::uintptr_t>(image.data()) % 16) image.resize(image.size() + 15);
    const std::size_t skip = (16 - reinterpret_cast<std::uintptr_t>(image.data()) % 16) % 16;
    if (skip) std::memmove(image.data() + skip, image.data(), pmp::kHybridClavBankSize);
    if (!attached.attach(image.data() + skip, pmp::kHybridClavBankSize)) {   // checks its CRCs and every range
        attached = pmp::HybridBank();
        image = {};
        return false;
    }
    gBank.store(&attached, std::memory_order_release);
    return true;
}

const studio::FolderSynthInfo& info() {
    static const studio::FolderControl kControls[kCount] = {
        {"Velocity", "Strike", "", 200},       // 1..127, 100
        {"Hardness", "Strike", "%", 128},      // -200..+200 %: +100 = the timbre of 32 velocity steps harder
        {"Decay", "Strings", "%", 128},        // -90..+300 %: the T60 of every mode x 2^(decay/100)
        {"Unison", "Strings", "%", 128},       // -100..+200 %: the spread of a partial's strings
        {"Stretch", "Strings", "ct/oct", 128}, // -20..+20 cents per octave about C4
        {"Damper", "Release", "ms", 0},        // 0 = the bank's felt time, else up to 200 ms
        {"Release", "Release", "x", 128},      // the bank's release T60 x 1/4 .. 4
        {"Slow share", "Release", "%", 0},     // 0..50 % of the string the damper doesn't reach
        {"Slow T60", "Release", "s", 178},     // 0.1..10 s, 2.5
        {"Level", "Output", "dB", 170},        // -36..0 dB, -12 (ToneWerk's clavinet preset)
    };
    //                                       Vel Hard Dec  Uni Str Dmp Rel Shr T60 Lvl
    static const int kValues[kPresets][kCount] = {
        {200, 128, 128, 128, 128, 0, 128, 0, 178, 170},   // Clavinet D6: the bank as recorded
        {200, 103, 128, 128, 128, 0, 128, 0, 178, 170},   // Octave Bass: ToneWerk's (hardness -40); play it low
        {255, 192, 128, 128, 128, 0, 128, 0, 178, 170},   // Hard Funk
        {200, 64, 128, 128, 128, 0, 128, 0, 178, 170},    // Soft Clav
        {99, 128, 128, 128, 128, 0, 128, 0, 178, 170},    // Light Touch: velocity 50
        {200, 160, 29, 128, 128, 26, 128, 0, 178, 170},   // Short Mute
        {200, 128, 170, 128, 128, 0, 192, 0, 178, 170},   // Long Ring
        {200, 128, 128, 223, 128, 0, 128, 0, 178, 170},   // Wide Strings: unison 150
        {200, 128, 128, 128, 166, 0, 128, 0, 178, 170},   // Stretched: 6 ct/oct
        {230, 255, 72, 128, 128, 0, 128, 0, 178, 170},    // Bright Pluck
    };
    static const studio::FolderPreset kPresetTable[kPresets] = {
        {"Clavinet D6", {128, 128, 128}, kValues[0]}, {"Octave Bass", {128, 128, 128}, kValues[1]},
        {"Hard Funk", {128, 128, 128}, kValues[2]},   {"Soft Clav", {128, 128, 128}, kValues[3]},
        {"Light Touch", {128, 128, 128}, kValues[4]}, {"Short Mute", {128, 128, 128}, kValues[5]},
        {"Long Ring", {128, 128, 128}, kValues[6]},   {"Wide Strings", {128, 128, 128}, kValues[7]},
        {"Stretched", {128, 128, 128}, kValues[8]},   {"Bright Pluck", {128, 128, 128}, kValues[9]},
    };
    static const studio::FolderSynthInfo i = [] {
        studio::FolderSynthInfo s = {
            "CLAVINET", {"Hardness", "Decay", "Velocity"}, 3, kControls, kCount, kShown, kPresetTable, kPresets,
            true, sizeof(Voice), alignof(Voice),
            [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        };
        s.ownsRelease = true;
        s.missing = []() -> const char* { return bank().valid() ? nullptr : "CLAVINET'S SOUND FILE IS MISSING: INSTALL TRACKWERK AGAIN"; };
        return s;
    }();
    return i;
}

}  // namespace tw_synth_clavinet
