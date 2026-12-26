// New-note action (specs/new-note-action.md): notes left ringing under the ones that follow them on a track.
// A sampler or synth tail stays in its own voice, marked; a SoundFont tail moves to a voice and MIDI channel past
// the lanes. Audio thread only: every voice was made beforehand (makeChordSynths).
#include "audio-engine.h"
#include "engine-voice-ops.h"

int AudioEngine::nnaOf(const ScheduledNote& note) const {
    if (note.noteOn.nna > 0 && note.noteOn.nna <= NNA_COUNT) return note.noteOn.nna - 1;
    return note.sampleId >= 0 && note.sampleId < 256 ? std::clamp(instrumentParams[note.sampleId].nna, 0, NNA_COUNT - 1) : 0;
}

void AudioEngine::actOnTail(int v, int action, int frame) {
    Voice& voice = voices[v];
    if (action == TAIL_CUT) {
        // Over a fade already running, from where it is: such a fade is on frame 0.
        const bool fading = voice.isFadingOut;
        if (!fading) voice.fadeStartFrame = frame;
        voice.fadeOut.start(fading ? voice.fadeOut.value() : 1.0f, 0.0f, KILL_FADE_SAMPLES);
        voice.isFadingOut = true;
        voice.isTail = false;
    } else if (action == TAIL_RELEASE) {
        if (studioVoices[v].active() && studioVoices[v].owns_release()) {
            releaseSynth(v);
            voice.releaseVolMods();
        } else {
            voice.noteOffAt(frame);
        }
    } else if (action == TAIL_FADE) {
        voice.startFadeOut((int)(0.12f * deviceSampleRate.load(std::memory_order_relaxed)), frame);
    }
}

void AudioEngine::actOnTail(SoundfontVoice& sv, int action, int frame) {
    if (action == TAIL_CUT) {
        const bool fading = sv.stopFade.moving();
        if (!fading) sv.stopFadeStartFrame = frame;
        sv.stopFade.start(fading ? sv.stopFade.value() : 1.0f, 0.0f, KILL_FADE_SAMPLES);
        sv.isTail = false;
    } else if (action == TAIL_RELEASE) {
        if (!sv.isReleasingOnly) sv.noteOffAt(frame);
    } else if (action == TAIL_FADE) {
        sv.startStopFade((int)(0.12f * deviceSampleRate.load(std::memory_order_relaxed)), frame);
    }
}

// track -1: every track.
void AudioEngine::actOnTails(int track, int action, int frame) {
    if (action <= TAIL_LEAVE || action >= TAIL_ACTION_COUNT) return;
    for (int v = 0; v < MAX_VOICES; ++v)
        if (voices[v].isActive && voices[v].isTail && (track < 0 || voices[v].trackId == track)) actOnTail(v, action, frame);
    for (int t = SF_VOICE_COUNT; t < SF_ALL_VOICES; ++t)
        if (sfVoices[t].isActive && sfVoices[t].isTail && (track < 0 || sfVoices[t]._trackId == track))
            actOnTail(sfVoices[t], action, frame);
}

int AudioEngine::extraVoicesInUse() const {
    int n = 0;
    for (const Voice& v : voices) {
        if (v.isActive && v.isTail) ++n;
        if (v.synthChord == Voice::SynthChord::Voices && (v.holdsNote() || (v.isActive && v.isTail))) n += v.chordExtra;
    }
    for (int t = SF_VOICE_COUNT; t < SF_ALL_VOICES; ++t) n += sfVoices[t].isActive && sfVoices[t].isTail;
    return n;
}

// The quietest tail makes room, which takes the ones below -80 dB first. False when nothing rings on.
bool AudioEngine::dropQuietestTail(int frame) {
    int quietest = -1;
    float level = INFINITY;
    for (int v = 0; v < MAX_VOICES; ++v)
        if (voices[v].isActive && voices[v].isTail && voices[v].level < level) { quietest = v; level = voices[v].level; }
    int sf = -1;
    for (int t = SF_VOICE_COUNT; t < SF_ALL_VOICES; ++t)
        if (sfVoices[t].isActive && sfVoices[t].isTail && sfVoices[t].level < level) { sf = t; level = sfVoices[t].level; }
    if (sf >= 0)            actOnTail(sfVoices[sf], TAIL_CUT, frame);
    else if (quietest >= 0) actOnTail(quietest, TAIL_CUT, frame);
    return sf >= 0 || quietest >= 0;
}

// Gives the voice up to `count` chord synths no sounding voice plays on, its lane's own first; returns how many.
int AudioEngine::claimChordSynths(Voice& voice, int count) {
    bool taken[CHORD_SYNTHS] = {};
    for (const Voice& o : voices)
        if (&o != &voice && o.isActive && o.synthChord == Voice::SynthChord::Voices)
            for (int k = 0; k < o.chordExtra; ++k) taken[o.chordSlot[k]] = true;
    const int slot = (int)(&voice - voices);
    int got = 0;
    for (; got < count; ++got) {
        int pick = slot * Voice::CHORD_EXTRA + got;
        if (slot >= LANE_VOICES || taken[pick])
            for (pick = CHORD_SYNTHS - 1; pick >= 0 && taken[pick]; --pick) {}
        if (pick < 0) break;
        taken[pick] = true;
        voice.chordSlot[got] = (int8_t)pick;
    }
    return got;
}

// The sampler or synth note playing on the track makes way for a new one. A cut fades from `cutFrame`.
void AudioEngine::retireNote(int track, int frame, int cutFrame) {
    const bool mayRing = track >= 0 && track < SONG_SAMPLE_VOICES && poly();
    for (int v = 0; v < MAX_VOICES; ++v) {
        Voice& voice = voices[v];
        if (voice.trackId != track || !voice.isActive || voice.isFadingOut || voice.isTail) continue;
        if (!mayRing || voice.nna == NNA_CUT) { voice.startFadeOut(DECLICK_SAMPLES, cutFrame); continue; }
        while (extraVoicesInUse() >= MAX_CHORD_SYNTHS && dropQuietestTail(frame)) {}
        voice.isTail = true;
        voice.level  = 1.0f;
        actOnTail(v, (voice.nna + 1) & 3, frame);
    }
}

// The SoundFont one. False when it is cut instead, which the caller does.
bool AudioEngine::retireSoundfont(int track, int frame) {
    if (track < 0 || track >= SONG_SAMPLE_VOICES || !poly()) return false;
    SoundfontVoice& sv = sfVoices[track];
    if (!sv.isActive || sv.hasArmedNote || sv.nna == NNA_CUT) return false;
    while (extraVoicesInUse() >= MAX_CHORD_SYNTHS && dropQuietestTail(frame)) {}
    for (int t = SF_VOICE_COUNT; t < SF_ALL_VOICES; ++t) {
        SoundfontVoice& tail = sfVoices[t];
        if (tail.isActive) continue;
        if (!sv.moveTo(tail, t)) return false;
        tail.isTail = true;
        tail.level  = 1.0f;
        actOnTail(tail, (tail.nna + 1) & 3, frame);
        return true;
    }
    return false;
}

// DUP: the same note of the same instrument, still ringing on this track.
void AudioEngine::cutDuplicates(const ScheduledNote& note, int frame) {
    if (note.sampleId < 0 || note.sampleId >= 256) return;
    const int action = instrumentParams[note.sampleId].dup;
    if (action <= TAIL_LEAVE || action >= TAIL_ACTION_COUNT) return;
    const int pitch = note.noteOctave * 12 + note.notePitch;
    const auto same = [&](const auto& v) {
        return v.isActive && v.isTail && v.getTrackId() == note.trackId && v.instrId == note.sampleId &&
               v.noteOctave * 12 + v.notePitch == pitch;
    };
    for (int v = 0; v < MAX_VOICES; ++v)
        if (same(voices[v])) actOnTail(v, action, frame);
    for (int t = SF_VOICE_COUNT; t < SF_ALL_VOICES; ++t)
        if (same(sfVoices[t])) actOnTail(sfVoices[t], action, frame);
}
