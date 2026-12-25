#pragma once
// Per-voice writes shared by the table walk (engine-tables.cpp) and the block's queue drain
// (engine-mix.cpp). Private to the engine: one overload per voice type, resolved at compile time.
#include "audio-engine.h"
#include "mods/primitives/lfo-oscillator.h"
#include "songcore/chords.h"

// A table row's OFFSET. A SoundFont voice has no sample position.
static inline void tableOffset(Voice& v, uint8_t fxValue) {
    if (v.sampleLength > 0) {
        v.position = fxValue / 255.0 * (v.sampleLength - 1);
        v.chordFollow();
    }
}
static inline void tableOffset(SoundfontVoice&, uint8_t) {}

// A table row's CHD: the note becomes that chord — `semis` from the note, unsnapped (a table has no
// scale), `wait` frames before each sounds. It replaces a phrase chord. ⚠️ Only before the note sounds:
// a chord swapped under a sounding note would click. False when it came too late.
inline bool AudioEngine::startChord(Voice& v, const int* semis, int n, const int* wait) {
    if (!v.fadeIn.moving() || v.fadeIn.value() != 0.0f) return false;   // the fade-in has taken a sample
    studio::Synth& synth = studioVoices[&v - voices];
    v.synthChord = Voice::SynthChord::None;
    v.chordCut   = false;
    v.chordExtra = 0;
    if (n <= 0 || !synth.active()) {
        v.setChord(semis, n, wait);
        return true;
    }
    static constexpr int kTogether[1 + Voice::CHORD_EXTRA] = {};
    const studio::ChordWay way = studio::synth_chord_way(synth.code(), liveStudioParams(v.instrId));
    if (way == studio::ChordWay::Engine) {   // one engine has no strum
        v.setChord(semis, n, kTogether);
        v.synthChord = Voice::SynthChord::Engine;
        return true;
    }
    const bool poly = chordSynths.load(std::memory_order_acquire) &&
                      (isOfflineRendering.load(std::memory_order_relaxed) || voiceMode.load(std::memory_order_relaxed) == 1);
    if (way == studio::ChordWay::Voices && poly) {
        int left = MAX_CHORD_SYNTHS;
        for (const Voice& o : voices)
            if (o.holdsNote() && o.synthChord == Voice::SynthChord::Voices) left -= o.chordExtra;
        v.setChord(semis, std::min(n, 1 + std::max(0, left)), wait);
        v.synthChord = Voice::SynthChord::Voices;
        for (int k = 0; k < v.chordExtra; ++k) chordSynth(v, k).start_like(synth);
        return true;
    }
    v.setChord(semis, 0, kTogether);   // the note itself, as without the command
    v.synthChord = Voice::SynthChord::Root;
    v.chordCut   = way == studio::ChordWay::Voices && n > 1;
    return true;
}
inline bool AudioEngine::startChord(SoundfontVoice& sv, const int* semis, int n, const int* wait) {
    if (!sv.hasArmedNote) return false;
    // The note's gain was set for the keys it had: ÷√n moves to the new count.
    const float was = sqrtf((float)std::max(1, sv.armed.keyCount));
    const float k   = was / sqrtf((float)sv.armChord(semis, wait, n));
    sv.params.setBase(PARAM_VOL, sv.params.base[PARAM_VOL] * k);
    sv.modDestValues[PARAM_VOL]     *= k;
    sv.prevModDestValues[PARAM_VOL] *= k;
    return true;
}

// A parameter's base plus its modulation, as the 0..`max` integer a module takes.
static inline int paramWithMod(const IAudioVoice& v, ParamId p, int max) {
    return std::max(0, std::min(max, (int)(v.params.base[p] + v.modDestValues[p])));
}

// The filter from the bus, modulation on top — so a CUT under an LFO moves the centre it swings around.
template <typename V> static inline void filterFromBus(V& v, int type, float sampleRate) {
    v.chain.filter.setParams(type, paramWithMod(v, PARAM_FILTER_CUT, 255),
                             paramWithMod(v, PARAM_FILTER_RES, 255), v.chain.filter.drive, sampleRate);
}

// CUT / RES. ⚠️ Inert while the filter type is OFF — they never switch one on. Per note.
template <typename V>
static inline void voiceSetFilter(V& v, int cut, int res, float sampleRate) {
    v.params.setBase(PARAM_FILTER_CUT, (float)cut);
    v.params.setBase(PARAM_FILTER_RES, (float)res);
    if (v.chain.filter.enabled()) filterFromBus(v, v.chain.filter.type, sampleRate);
}
// One filter write takes both, so each carries the other's current value through.
template <typename V> static inline void voiceSetFilterCut(V& v, int cut, float sr) {
    voiceSetFilter(v, cut, (int)v.params.base[PARAM_FILTER_RES], sr);
}
template <typename V> static inline void voiceSetFilterRes(V& v, int res, float sr) {
    voiceSetFilter(v, (int)v.params.base[PARAM_FILTER_CUT], res, sr);
}

// LPF / HPF / BPF — the one write that switches a filter on, so it has no enabled() guard.
// ⚠️ Resonance stays what the voice holds: a fresh 0 would undo a RES written on the step before.
template <typename V> static inline void voiceSetFilterMode(V& v, int type, int cut, float sr) {
    v.params.setBase(PARAM_FILTER_CUT, (float)cut);
    filterFromBus(v, type, sr);
}

// LPO. ⚠️ Adds where every other setter assigns — on a table row it walks a step per tic.
static inline void voiceSlideLoop(Voice& v, int byteValue) {
    v.loopSlideSixteenths += loopSlideSixteenthsOf(byteValue);
}
static inline void voiceSlideLoop(SoundfontVoice&, int) {}

// DRV / CRU: both are re-derived from `params.base` per piece.
static inline void voiceSetDrive(IAudioVoice& v, int drive) {
    v.params.setBase(PARAM_DRIVE, (float)drive);
}
// Bits high, downsample low, kept apart on the bus: the sampler's downsample is its read, not the module's.
static inline void voiceSetCrush(IAudioVoice& v, int packed) {
    v.params.setBase(PARAM_CRUSH,      (float)crushBitsOf(packed));
    v.params.setBase(PARAM_DOWNSAMPLE, (float)crushDownsampleOf(packed));
}

// REV / DEL
template <typename V> static inline void voiceSetSends(V& v, float rev, float dly) {
    v.reverbSend.set(rev, v.chain.started);
    v.delaySend.set(dly, v.chain.started);
}

// A sounding voice re-reads its instrument: a trigger copied it, so an edit is otherwise silent
// until the next note. ⚠️ It ends a live override an FX cell made on the same parameters.
template <typename V>
static inline void voiceReloadInstrument(V& v, const InstrumentParams& ip, float sampleRate) {
    // Mode before resonance: the mode write carries whatever resonance the voice holds.
    voiceSetFilterMode(v, ip.filterType, ip.filterCut, sampleRate);
    voiceSetFilterRes(v, ip.filterRes, sampleRate);
    voiceSetDrive(v, ip.drive);
    voiceSetCrush(v, ((ip.crush & 0x0F) << 4) | (ip.downsample & 0x0F));
    voiceSetSends(v, ip.reverbSend, ip.delaySend);
}

// A table PAN glides over PAN_GLIDE_SAMPLES (glide.h).
template <typename V> static inline void voiceGlidePan(V& v, float pan) {
    if (!v.chain.started) { v.setPan(pan); return; }   // the note's own set-up
    v.params.setBase(PARAM_PAN, pan);
    v.panGlide.set(pan, true, PAN_GLIDE_SAMPLES);
}

// Advance a pan glide by `frames`; true when it moved, the voice's new pan in `panGlide.value()`.
template <typename V> static inline bool voiceStepPanGlide(V& v, int frames) {
    if (!v.panGlide.moving()) return false;
    v.panGlide.skip(frames);
    return true;
}

// The gain a voice's last sample used.
static inline float lastVolGain(const Voice& v)          { return v.volRouteLast; }
static inline float lastVolGain(const SoundfontVoice& v) { return v.volGain; }

// A table VOL, by the glide rule (glide.h).
template <typename V> static inline void voiceGlideVol(V& v) {
    if (!v.chain.started) return;
    v.volGlideFrom = lastVolGain(v);
    v.volGlide.start(1.0f, 0.0f, GLIDE_SAMPLES);
}

// FIN writes PARAM_PITCH's base (zeroed at trigger); the mod half carries transpose, slides and
// vibrato. ⚠️ Both voice types must read it — the SoundFont voice counts it as active pitch.
template <typename V> static inline void voiceSetFineTune(V& v, int byteValue) {
    v.params.setBase(PARAM_PITCH, fineTuneSemitonesOf(byteValue));
}

// A 0-1 CC value back to the 00-FF byte the author typed.
static inline int filterByteOf(float value) {
    return std::max(0, std::min(255, (int)(value * 255.0f + 0.5f)));
}

// One per-voice CC (songcore/event.h), `value` 0-1 — from a cell, a ramp, a mapped knob or another
// PocketTracker. A new live parameter is a CC id and a case here, and follows the glide rule
// (glide.h). PAN reaches only the current note (applyParamUpdate).
template <typename V>
static inline void applyVoiceCc(V& v, int cc, float value, float sampleRate) {
    using namespace songcore;
    const int byte = filterByteOf(value);
    switch (cc) {
        case CC_REVERB_SEND: v.reverbSend.set(value, v.chain.started); break;
        case CC_DELAY_SEND:  v.delaySend.set(value, v.chain.started);  break;
        case CC_FILTER_CUT:  voiceSetFilterCut(v, byte, sampleRate); break;
        case CC_FILTER_RES:  voiceSetFilterRes(v, byte, sampleRate); break;
        // The id is the filter type and the value the cutoff: one record, so both land on one frame.
        case CC_FILTER_LP:
        case CC_FILTER_HP:
        case CC_FILTER_BP:   voiceSetFilterMode(v, cc_filter_mode(cc), byte, sampleRate); break;
        case CC_DRIVE:       voiceSetDrive(v, byte); break;
        case CC_CRUSH:       voiceSetCrush(v, byte); break;   // two nibbles — never interpolated
        // Retunes a sounding note: 0x80 is in tune, the ends a semitone either way.
        case CC_FINE_TUNE:   voiceSetFineTune(v, byte); break;
        case CC_LOOP_SLIDE:  voiceSlideLoop(v, byte); break;  // ⚠️ accumulates: two records slide twice
        default: break;
    }
}

// SEN and SLP: a sample's. A synth, a SoundFont and a granular source have no end or loop of this kind.
static inline void voiceSampleEnd(Voice& vo, int byte) {
    if (vo.ownLoopMode < 0 || vo.granularMode || vo.sampleLength < 2) return;
    if (vo.windowStartFrame >= 0) {   // the exact-frame window becomes the 0-255 pair
        vo.params.setBase(PARAM_SAMPLE_START, (float)(vo.windowStartFrame * 255.0 / vo.sampleLength));
        vo.windowStartFrame = vo.windowEndFrame = -1;
    }
    vo.params.setBase(PARAM_SAMPLE_END, (float)byte);
    if (vo.reverse && vo.voiceMods[0].age <= 1) {   // a backwards note starts at its end
        derive_sample_window(vo.params.base[PARAM_SAMPLE_START], (float)byte, vo.sampleLength, vo.actualStart, vo.actualEnd);
        vo.position = vo.firstFrame();
        vo.chordFollow();
    }
}
static inline void voiceSampleEnd(SoundfontVoice&, int) {}
static inline void voiceLoopMode(Voice& vo, int byte) {
    if (vo.ownLoopMode < 0 || vo.granularMode || byte > 3) return;
    vo.loopMode = byte == 0 ? vo.ownLoopMode : byte == 1 ? LOOP_MODE_OFF : byte == 2 ? LOOP_MODE_FORWARD : LOOP_MODE_PINGPONG;
    vo.loopingBack = false;
}
static inline void voiceLoopMode(SoundfontVoice&, int) {}

// EAT, EDC, ESU, ERL on the note's volume envelope: the first MOD of a kind that has one aimed at VOL.
// A note without one gets an ADSR in a free slot; with all four taken nothing happens.
static inline void voiceEnvelope(IAudioVoice& v, int code, int byte, float framesPerTic) {
    VoiceModSlot* env = nullptr;
    VoiceModSlot* spare = nullptr;
    for (VoiceModSlot& m : v.voiceMods) {
        const bool envelope = m.type == 1 || m.type == 2 || m.type == 4 || m.type == 5;
        if (!env && envelope && m.dest == 1) env = &m;
        if (!spare && m.type == 0) spare = &m;
    }
    if (!env && !spare) return;
    if (!env) {   // a new ADSR slot's own values (songcore ModSlot)
        env = spare;
        const int age = env->age;
        const bool held = env->held;
        *env = VoiceModSlot{};
        env->type = 2;
        env->dest = 1;
        env->amount = env->baseAmount = env->effectiveAmt = 1.0f;
        env->sustainLevel = 0x80 / 255.0f;
        env->age = age;
        env->held = held;
        env->stage = 2;               // mid-note it decays from full, so nothing jumps
        env->envValue = env->prevEnvValue = 1.0f;
    }
    const bool adsr = env->type == 2 || env->type == 5;
    const int frames = songcore::tics_to_frames(byte, framesPerTic);
    if (code == songcore::FX_EAT) env->attackSamples = frames;
    else if (code == songcore::FX_EDC) env->decaySamples = frames;
    else if (!adsr) return;
    else if (code == songcore::FX_ESU) env->sustainLevel = byte / 255.0f;
    else env->releaseSamples = frames;
    // The command lands one frame behind its note, which may already have run that frame.
    if (env->age <= 1) { env->stage = 1; env->stageCounter = 0; env->envValue = env->prevEnvValue = 0.0f; }
}

// MRT: a MOD from its start, its level gliding there from where it was. A released envelope stays released.
static inline void modRestart(VoiceModSlot& m, float sampleRate) {
    if (m.type == 0) return;
    m.held = false;
    if ((m.type == 2 || m.type == 5) && m.stage >= 4) return;
    if (m.type == 6) return;
    m.stage = 1;
    m.stageCounter = 0;
    if (m.type != 3) return;
    if (m.oscShape >= 8) m.lfoRandValue = xorshift32Bipolar(m.lfoRngState);
    if (m.lfoTrigMode == 2) {   // HOLD: the value the free-running LFO has reached
        const double cycles = m.lfoPhase / (2.0 * M_PI) + (double)m.age * m.lfoHz / sampleRate;
        m.envValue = m.oscShape >= 8 ? m.lfoRandValue : lfoShape((float)(fmod(cycles, 1.0) * 2.0 * M_PI), m.oscShape);
    } else {
        m.lfoPhase = 0.0f;
    }
}

// The commands that act on one note (songcore is_note_cmd), from a phrase or a table row. False when
// `code` is not one.
template <typename V>
static inline bool voiceNoteCommand(V& v, int code, int byte, float framesPerTic, float sampleRate) {
    using namespace songcore;
    if (!is_note_cmd(code)) return false;
    if (code <= songcore::FX_ERL) { voiceEnvelope(v, code, byte, framesPerTic); return true; }
    if (code == songcore::FX_SEN) { voiceSampleEnd(v, byte); return true; }
    if (code == songcore::FX_SLP) { voiceLoopMode(v, byte); return true; }
    for (int m = 0; m < 4; m++) {   // shortcut: four MODs a voice; MOD 5-8 when the engine has eight
        VoiceModSlot& mod = v.voiceMods[m];
        if (code == songcore::FX_M1A + m)
            mod.amount = std::max(0.0f, std::min(1.0f, mod.baseAmount + (byte - 0x80) / 255.0f));
        if (code == songcore::FX_MRT && (byte & (1 << m))) modRestart(mod, sampleRate);
        if (code == songcore::FX_MKL && (byte & (1 << m))) mod.held = true;
    }
    return true;
}

// The table's share of a voice's volume: the VOL column or command, moved by VSL.
template <typename V> static inline void voiceSetTableVol(V& v) {
    v.volSlideBy = std::max(-v.tableVolume, std::min(1.0f - v.tableVolume, v.volSlideBy));
    v.modSourceValues[MOD_SRC_TABLE_VOL] = (v.tableVolume + v.volSlideBy) * v.carryVolume;
}

// BCK: sampler only. With a note it restarts at the end the new direction reads from; mid-note it
// keeps its position, so the flip is continuous.
static inline void voiceReverse(Voice& vo, bool rev, bool restart) {
    vo.reverse = rev;
    if (restart) {
        vo.position = vo.firstFrame();
        vo.chordFollow();
    }
}
static inline void voiceReverse(SoundfontVoice&, bool, bool) {}

// Each way of ending a note, per voice type; a missing overload is a compile error.
static inline void voiceKeyRelease(Voice& v, int frame) { v.keyRelease(frame); }
static inline void voiceKeyRelease(SoundfontVoice& v, int frame) {
    v.noteOffAt(frame);   // TSF owns its release
}
// A declicked fade and gone: no envelope or SoundFont release outlives it. Also a table's KIL.
static inline void voiceCut(Voice& v, int frame)          { v.startFadeOut(KILL_FADE_SAMPLES, frame); }
static inline void voiceCut(SoundfontVoice& v, int frame) { v.startStopFade(KILL_FADE_SAMPLES, frame); }
static inline void voiceKill(Voice& v, int frame)          { v.startFadeOut(KILL_FADE_SAMPLES, frame); }
static inline void voiceKill(SoundfontVoice& v, int frame) {
    v.noteOffAt(frame);   // soft, so TSF's own release envelope can play out
}

// The row a TIC00 retrigger continues from: the next — ⚠️ unless the current row was never applied
// (just triggered, a HOP target, THO), then that one; skipping it drops a HOP's loop.
static inline int tic00RowAfter(int tableRow, int lastProcessedRow) {
    return (lastProcessedRow != tableRow) ? tableRow : (tableRow + 1) % 16;
}
static inline int tic00RowAfter(const TableLane& lane) {
    return tic00RowAfter(lane.row, lane.lastProcessed);
}
