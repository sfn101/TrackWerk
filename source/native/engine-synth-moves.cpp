// The synth commands on the audio thread (specs/synth-control-commands.md): MCA-MCC, SLE, P01-P16, and the
// rack's RK1-RK4 (specs/instrument-effects.md).
#include "audio-engine.h"
#include "studio/synth.h"
#include "studio/synth_controls.h"
#include "studio/folder_synth.h"
#include "songcore/event.h"
#include "songcore/effects.h"

static_assert(songcore::SYNTH_CMD_COUNT == songcore::FX_P01 - songcore::FX_RK1 + kSynthMoveKnobs, "one command per knob");

SynthMoveTable::SynthMoveTable() {
    int choices[studio::kMaxChoices];
    for (int model = 0; model < 256; ++model) {
        if (model < studio::kFirstFolderModel ? model >= studio::model_count() : !studio::folder_registered(model)) continue;
        const int count = std::min(studio::synth_control_count(model), kSynthMoveKnobs);
        for (int k = 0; k < count; ++k) {
            const studio::SynthControl c = studio::synth_control(model, k);
            if (c.slot < 0 || c.slot >= studio::kSynthParams) continue;
            Control& out = control[model][k];
            out.slot    = static_cast<int16_t>(c.slot);
            out.slow    = c.slow;
            out.choices = static_cast<int16_t>(studio::synth_control_choices(model, k, choices));
            out.at      = static_cast<uint32_t>(values.size());
            for (int i = 0; i < out.choices; ++i) values.push_back(static_cast<uint8_t>(std::clamp(choices[i], 0, 255)));
        }
    }
}
const SynthMoveTable& SynthMoveTable::get() {
    static const SynthMoveTable table;
    return table;
}

void SynthMoves::set(int control, int byte, int64_t frame, float ticFrames, int now, float step) {
    Move& m = move[control];
    if (step > 0.0f && has(control) && byte != m.to && m.start >= onset && static_cast<float>(frame - m.start) < step) return;
    m.row = frame;
    if (has(control) && byte == m.to) return;   // already there, or on its way
    m.from   = now;
    m.to     = byte;
    m.start  = frame;
    m.frames = static_cast<int>(std::lround(sle * ticFrames));
    on |= 1u << control;
    if (m.frames > 0) slideEnd = std::max(slideEnd, frame + m.frames + kSynthSlidePiece);
}

void SynthMoves::setGlide(int tics, int64_t frame, float ticFrames) {
    sle    = tics;
    sleRow = frame;
    const int frames = static_cast<int>(std::lround(tics * ticFrames));
    for (int c = 0; c < kSynthMoveControls; ++c)   // the moves of this very row, whichever column came first
        if (has(c) && move[c].start == frame) move[c].frames = frames;
    if (frames > 0) slideEnd = std::max(slideEnd, frame + frames + kSynthSlidePiece);
}

void SynthMoves::strike(int instrument, int64_t frame, bool fresh) {
    if (fresh || (instr >= 0 && instr != instrument)) {
        for (int c = 0; c < kSynthMoveControls; ++c) {
            if (!has(c)) continue;
            Move& m = move[c];
            if (m.row != frame) { on &= ~(1u << c); continue; }
            m.from = -1;
            if (m.start != frame) { m.start = frame; m.frames = 0; }
        }
        if (fresh && sleRow != frame) sle = 0;
    }
    instr = instrument;
    onset = frame;
}

// The value a control plays now, as an authored byte; -1 when no command holds it.
int AudioEngine::synthMoveByte(const SynthMoves& m, int control, int64_t frame) const {
    if (!m.has(control)) return -1;
    return static_cast<int>(std::lround(m.byteAt(control, frame, synthOwnByte(m, control))));
}

float AudioEngine::synthOwnByte(const SynthMoves& m, int control) const {
    const int code = m.instr >= 0 && m.instr < 256 ? liveStudioCode(m.instr) : -1;
    if (code < 0) return static_cast<float>(m.move[control].to);
    if (control < kSynthMoveMacros) return studio::synth_played_macros(code)[control] * 255.0f / 127.0f;
    const auto* c = SynthMoveTable::get().find(studio::preset_model(code), control - kSynthMoveMacros);
    if (!c) return static_cast<float>(m.move[control].to);
    const int set = liveStudioParams(m.instr)[c->slot];
    return static_cast<float>(set >= 0 ? std::min(set, 255) : studio::synth_played_param(code, control - kSynthMoveMacros));
}

void AudioEngine::synthCommand(SynthMoves& m, int command, int byte, int64_t frame, bool fromTable) {
    const float tic = songcore::frames_per_tic_f(currentTempo.load(std::memory_order_relaxed), synthMoveRate);
    byte = std::clamp(byte, 0, 255);
    if (command == songcore::FX_SLE - songcore::SYNTH_CMD_FIRST) { m.setGlide(byte, frame, tic); return; }
    const int knob = command - (songcore::FX_P01 - songcore::SYNTH_CMD_FIRST);
    const int macro = command - (songcore::FX_MCA - songcore::SYNTH_CMD_FIRST);
    const int control = macro < kSynthMoveMacros ? macro : knob + kSynthMoveMacros;
    if (macro < 0 || (macro >= kSynthMoveMacros && (knob < 0 || knob >= kSynthMoveKnobs))) return;
    float step = 0.0f;
    if (fromTable && knob >= 0 && m.instr >= 0 && m.instr < 256) {
        const int code = liveStudioCode(m.instr);
        const auto* c = code < 0 ? nullptr : SynthMoveTable::get().find(studio::preset_model(code), knob);
        if (c && c->slow) step = tic * (songcore::TICS_PER_STEP - 0.5f);
    }
    m.set(control, byte, frame, tic, synthMoveByte(m, control, frame), step);
}

// RK1-RK4 on the rack of the track's instrument, TK1-TK4 on the track's own, and SLE on both.
void AudioEngine::rackCommand(int track, int command, int byte, int64_t frame) {
    SynthMoves& m = rackMoves[track];
    const float tic = songcore::frames_per_tic_f(currentTempo.load(std::memory_order_relaxed), synthMoveRate);
    byte = std::clamp(byte, 0, 255);
    SynthMoves& own = trackRackMoves[track];
    const int tk = command - songcore::SYNTH_CMD_COUNT;
    if (tk >= 0 && tk < 2 * fxrack::kTrackSlots) { own.set(tk, byte, frame, tic, trackRackByte(track, tk, frame), 0.0f); return; }
    if (command == songcore::FX_SLE - songcore::SYNTH_CMD_FIRST) { m.setGlide(byte, frame, tic); own.setGlide(byte, frame, tic); return; }
    if (command >= 0 && command < fxrack::kSlots) m.set(command, byte, frame, tic, rackMoveByte(m, command, frame), 0.0f);
}

int AudioEngine::rackMoveByte(const SynthMoves& m, int slot, int64_t frame) const {
    if (!m.has(slot)) return -1;
    const int own = m.instr >= 0 && m.instr < 256
        ? fxrack::main_value(instrumentRacks[m.instr].slots[static_cast<size_t>(slot)]) : m.move[slot].to;
    return static_cast<int>(std::lround(m.byteAt(slot, frame, static_cast<float>(own))));
}

// TK1 / TK2's knob (control 0, 1) or TK3 / TK4's MIX (2, 3) now; -1 when no command holds it.
int AudioEngine::trackRackByte(int track, int control, int64_t frame) const {
    const SynthMoves& m = trackRackMoves[track];
    if (!m.has(control)) return -1;
    const fxrack::SlotSettings& slot = trackInserts[track].slots[static_cast<size_t>(control % fxrack::kTrackSlots)];
    return static_cast<int>(std::lround(m.byteAt(control, frame, static_cast<float>(control < fxrack::kTrackSlots ? fxrack::main_value(slot) : slot.mix))));
}

// A phrase's command: the track's next notes, and the note it plays now — unless the row brings its own.
void AudioEngine::synthTrackCommand(int track, int command, int byte, int64_t frame) {
    if (track < 0 || track >= LANE_VOICES) return;
    rackCommand(track, command, byte, frame);
    synthCommand(trackMoves[track], command, byte, frame, false);
    for (const ScheduledNote& n : noteBatch)
        if (n.trackId == track && n.targetFrame == frame) return;
    for (int v = 0; v < MAX_VOICES; ++v)
        if (voices[v].isActive && !voices[v].isTail && !voices[v].isFadingOut && voices[v].trackId == track)
            synthCommand(voiceMoves[v], command, byte, frame, false);
}

// A table row's: its own note, and the track while that note is the track's. A tail's table moves the tail alone.
void AudioEngine::synthTableCommand(const Voice& voice, int command, int byte, int64_t frame) {
    synthCommand(voiceMoves[&voice - voices], command, byte, frame, true);
    if (!voice.isTail && !voice.isFadingOut && voice.trackId >= 0 && voice.trackId < LANE_VOICES) {
        rackCommand(voice.trackId, command, byte, frame);
        synthCommand(trackMoves[voice.trackId], command, byte, frame, true);
    }
}

// A SoundFont note has no synth, only its track's rack.
void AudioEngine::synthTableCommand(const SoundfontVoice& voice, int command, int byte, int64_t frame) {
    if (!voice.isTail && voice._trackId >= 0 && voice._trackId < LANE_VOICES) rackCommand(voice._trackId, command, byte, frame);
}

// Such a table may turn a knob that makes the engine draw the shared random numbers (Braids DRIFT) mid-block.
bool AudioEngine::tableMovesSynth(const Voice& voice) const {
    TableRow rows[16];
    if (voice.tableId < 0 || !tables.read(voice.tableId, rows)) return false;
    for (const TableRow& r : rows)
        if (songcore::is_synth_cmd(r.fx1Type) || songcore::is_synth_cmd(r.fx2Type) || songcore::is_synth_cmd(r.fx3Type)) return true;
    return false;
}

void AudioEngine::clearSynthMoves() {
    for (SynthMoves& m : trackMoves) m = SynthMoves{};
    for (SynthMoves& m : rackMoves) m = SynthMoves{};
    for (SynthMoves& m : trackRackMoves) m = SynthMoves{};
}

const studio::SynthParams& AudioEngine::playedSynthParams(const Voice& voice, int64_t frame, studio::SynthParams& moved) const {
    const studio::SynthParams& own = liveStudioParams(voice.instrId);
    const SynthMoves& m = voiceMoves[&voice - voices];
    if (!(m.on >> kSynthMoveMacros)) return own;
    const int code = liveStudioCode(voice.instrId);
    if (code < 0) return own;
    const SynthMoveTable& table = SynthMoveTable::get();
    moved = own;
    for (int k = 0; k < kSynthMoveKnobs; ++k) {
        const int control = k + kSynthMoveMacros;
        const auto* c = m.has(control) ? table.find(studio::preset_model(code), k) : nullptr;
        if (!c) continue;
        const int to = m.move[control].to;
        moved[c->slot] = c->choices ? table.values[c->at + std::min(to, c->choices - 1)] : c->slow ? to : synthMoveByte(m, control, frame);
    }
    return moved;
}

// The macros commands hold, 0..127 as a custom sound keeps them (-1 the sound's own); nullptr when there are none.
const float* AudioEngine::playedSynthMacros(const Voice& voice, int64_t frame, float (&out)[kSynthMoveMacros]) const {
    const SynthMoves& m = voiceMoves[&voice - voices];
    if (!(m.on & ((1u << kSynthMoveMacros) - 1))) return nullptr;
    for (int k = 0; k < kSynthMoveMacros; ++k) {
        if (!m.has(k)) { out[k] = -1.0f; continue; }
        const SynthMoves::Move& v = m.move[k];
        out[k] = v.frames > 0 && frame < v.start + v.frames ? m.byteAt(k, frame, synthOwnByte(m, k)) * 127.0f / 255.0f
                                                             : static_cast<float>(v.to / 2);
    }
    return out;
}
