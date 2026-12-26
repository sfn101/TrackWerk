// The instruments' effects racks on the tracks (specs/instrument-effects.md). A track has one rack and plays the settings
// of the instrument that last struck it; the preview lane has its own.
#include "audio-engine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

// shortcut: an effect is made on all nine lanes when an instrument first asks for it (a delay is 768 KB a lane); make
// it per track the song uses it on if a handheld ever runs short.
void AudioEngine::setInstrumentRack(int sampleId, const fxrack::Settings& slots) {
    if (sampleId < 0 || sampleId >= 256) return;
    InstrumentRack row;
    for (size_t k = 0; k < slots.size(); ++k) {
        row.slots[k] = fxrack::clamped(slots[k]);
        row.active |= row.slots[k].effect != fxrack::NONE && row.slots[k].on;
    }
    if (row.slots == instrumentRacks.staged(sampleId).slots) return;   // called before every note
    for (RackLane& lane : rackLanes) lane.rack.prepare(row.slots);
    instrumentRacks.edit(sampleId) = row;
    instrumentRacks.publish(sampleId);
}

// After the block's events: every note it starts is known. Only a rack with an effect on takes any sound, so without
// one the block is what it always was.
void AudioEngine::chooseTrackRacks(BlockMix& b) {
    const bool restart = rackRestart.exchange(false, std::memory_order_acquire);
    for (int t = 0; t < LANE_VOICES; ++t) {
        RackLane& lane = rackLanes[t];
        fxrack::Rack* const external = t < 8 ? trackRacks[t].load(std::memory_order_acquire) : nullptr;
        b.rackAll[t] = external && external->active();
        const int struck = rackMoves[t].instr;
        const auto active = [&](int instr) { return instr >= 0 && instr < 256 && instrumentRacks[instr].active; };
        if (restart) lane.owner = -1;
        lane.next = b.rackAll[t] ? -1 : active(struck) ? struck : active(lane.owner) ? lane.owner : -1;
        if (restart || lane.next < 0) {   // what it held must not sound when it is next used
            lane.rack.restart();
            lane.owner = -1;
            lane.fixLeft = 0;
        }
        b.rack[t] = b.rackAll[t] ? external : lane.next >= 0 ? &lane.rack : nullptr;
        if (b.rack[t]) std::memset(rackBus[t], 0, 2 * sizeof(float) * static_cast<size_t>(b.numFrames));
    }
}

// The lane's rack over the block, in pieces: another instrument takes over at its note's own frame, a command moves its
// knob at its own, and a glide steps every kSynthSlidePiece.
// shortcut: a takeover ends the tail of every effect the new rack has not got in the same slot, with a short fade of
// the step; a second rack per track would let it ring, for twice the CPU.
void AudioEngine::processLaneRack(int t, const BlockMix& b) {
    RackLane& lane = rackLanes[t];
    const SynthMoves& moves = rackMoves[t];
    float* const bus = rackBus[t];
    constexpr int kFix = 256;
    lane.rack.set_tempo(static_cast<float>(currentTempo.load(std::memory_order_relaxed)));
    for (int from = 0, to; from < b.numFrames; from = to) {
        to = b.numFrames;
        const int64_t at = b.startFrame + from;
        const bool before = moves.onset > at;   // ahead of the block's note: all stays as it was
        if (before) to = static_cast<int>(std::min<int64_t>(to, moves.onset - b.startFrame));
        bool tookOver = false;
        if (lane.owner != lane.next && (!before || lane.owner < 0)) {
            tookOver = lane.owner >= 0;
            lane.owner = lane.next;
            std::fill(std::begin(lane.held), std::end(lane.held), -1);
        }
        fxrack::Settings slots = instrumentRacks[lane.owner].slots;
        for (int c = 0; c < fxrack::kSlots; ++c) {
            fxrack::SlotSettings& slot = slots[static_cast<size_t>(c)];
            if (!before && moves.instr == lane.owner) {
                const SynthMoves::Move& m = moves.move[c];
                if (!moves.has(c)) lane.held[c] = -1;
                else if (m.start > at) to = static_cast<int>(std::min<int64_t>(to, m.start - b.startFrame));
                else {
                    lane.held[c] = static_cast<int>(std::lround(moves.byteAt(c, at, static_cast<float>(fxrack::main_value(slot)))));
                    if (at < m.start + m.frames) to = std::min(to, from + kSynthSlidePiece);
                }
            }
            if (lane.held[c] >= 0) fxrack::set_main(slot, lane.held[c]);
        }
        lane.rack.apply(slots);
        lane.rack.process(bus + 2 * from, to - from, b.sampleRate);
        if (tookOver) {
            lane.fixL = lane.lastL - bus[2 * from];
            lane.fixR = lane.lastR - bus[2 * from + 1];
            lane.fixLeft = kFix;
        }
        for (int i = from; i < to && lane.fixLeft > 0; ++i, --lane.fixLeft) {
            const float g = static_cast<float>(lane.fixLeft) / kFix;
            bus[2 * i]     += lane.fixL * g;
            bus[2 * i + 1] += lane.fixR * g;
        }
        lane.lastL = bus[2 * to - 2];
        lane.lastR = bus[2 * to - 1];
    }
}

// The tracks' effects racks (specs/instrument-effects.md): each active rack runs on what its track's voices left after
// their pan, then the track's mute gate, the sends (tapped above the fader, as a sampler voice's are), the fader, the
// output, the meters and the scopes, as a voice on a track without a rack does them.
// shortcut: one send level per track, the sounding voice's (the newest note's instrument); per-voice send levels
// would need a bus per send, if two instruments ever share a racked track with different sends.
void AudioEngine::mixTrackRacks(const BlockMix& b) {
    const int n = b.numFrames;
    for (int t = 0; t < LANE_VOICES; t++) {
        if (!b.rack[t]) continue;
        float* const bus = rackBus[t];
        if (b.rackAll[t]) b.rack[t]->process(bus, n, b.sampleRate);
        else processLaneRack(t, b);
        if (sfVoices[t].isActive && racked(b, t, sfVoices[t].instrId)) {
            rackRevLevel[t] = sfVoices[t].reverbSend.goal;
            rackDlyLevel[t] = sfVoices[t].delaySend.goal;
        } else {
            for (int v = 0; v < MAX_VOICES; v++)
                if (voices[v].isActive && !voices[v].isTail && !voices[v].isFadingOut && voices[v].trackId == t &&
                    racked(b, t, voices[v].instrId)) {
                    rackRevLevel[t] = voices[v].reverbSend.goal;
                    rackDlyLevel[t] = voices[v].delaySend.goal;
                }
        }
        const bool toSends  = stemsMode == 0 || stemsMode >= 9;
        const bool toOutput = stemsMode == 0 || t == stemsMode - 1;
        const float rev = toSends ? rackRevLevel[t] : 0.0f, dly = toSends ? rackDlyLevel[t] : 0.0f;
        float peakL = 0.0f, peakR = 0.0f;
        for (int i = 0; i < n; i++) {
            const float k    = (float)(i + 1) / (float)n;
            const float gate = b.gateStart[t] + (b.gateEnd[t] - b.gateStart[t]) * k;
            const float vol  = b.trackVolStart[t] + (b.trackVolEnd[t] - b.trackVolStart[t]) * k;
            const float l = bus[i * 2] * gate, r = bus[i * 2 + 1] * gate;
            if (rev > 0.0f) { revSendBufL[i] += l * rev; revSendBufR[i] += r * rev; }
            if (dly > 0.0f) { dlySendBufL[i] += l * dly; dlySendBufR[i] += r * dly; }
            const float outL = l * vol, outR = r * vol;
            if (toOutput) {
                b.output[i * 2]     += outL;
                b.output[i * 2 + 1] += outR;
            }
            peakL = fmaxf(peakL, fabsf(outL));
            peakR = fmaxf(peakR, fabsf(outR));
            if (b.octaWanted) {
                trackWaveAccumL[t][i] += outL;
                trackWaveAccumR[t][i] += outR;
            }
        }
        if (t < 8) {
            framePeaksPerTrackL[t] = fmaxf(framePeaksPerTrackL[t], peakL);
            framePeaksPerTrackR[t] = fmaxf(framePeaksPerTrackR[t], peakR);
        }
        if (b.octaWanted && (peakL > 0.0f || peakR > 0.0f)) trackWasActive[t] = true;
    }
}
