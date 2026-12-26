#ifndef POCKETTRACKER_SONGCORE_PHRASE_COMMANDS_H
#define POCKETTRACKER_SONGCORE_PHRASE_COMMANDS_H

// The arithmetic of the row-rewriting phrase commands (RNN, RNS, EUC, REP / RTO, SPD), apart from the
// walk so it can be checked by hand. Every draw is PRB's hash: a row, a pass, always the same answer.

#include <algorithm>
#include <cstdint>

#include "effects.h"

namespace songcore {

// ─── EUC ─────────────────────────────────────────────────────────────────────────────────────────

/** `hits` spread over `rows` (1-16) by Bjorklund, bit N = row N; the first row always has one. */
inline constexpr uint32_t euclid_mask(int hits, int rows) {
    rows = rows < 1 ? 1 : rows > 16 ? 16 : rows;
    hits = hits < 0 ? 0 : hits > rows ? rows : hits;
    if (hits == 0) return 0;
    // Two kinds of group at any time: `a` (na of them) and the remainder `b` (nb).
    uint32_t a = 1, b = 0;
    int aLen = 1, bLen = 1, na = hits, nb = rows - hits;
    while (nb > 1) {
        const int      pairs  = na < nb ? na : nb;
        const uint32_t joined = a | (b << aLen);
        const int      len    = aLen + bLen;
        if (na > nb) { b = a; bLen = aLen; }
        nb = na > nb ? na - nb : nb - na;
        na = pairs; a = joined; aLen = len;
    }
    uint32_t mask = 0;
    int at = 0;
    for (int i = 0; i < na; ++i, at += aLen) mask |= a << at;
    for (int i = 0; i < nb; ++i, at += bLen) mask |= b << at;
    return mask;
}

// ─── SPD ─────────────────────────────────────────────────────────────────────────────────────────

/** Half-speeds: 1 = ÷2, 2 = ×1, 4 = ×2. Other bytes are the nearest of them. */
inline constexpr int track_speed(int value) { return value <= 1 ? 1 : value <= 3 ? 2 : 4; }

// ─── RNN and RNS ─────────────────────────────────────────────────────────────────────────────────

/** The draw of the random command in `slot` of a row (`salt`: prb_salt), on this pass. */
inline constexpr uint32_t row_draw(uint32_t salt, int slot, int pass) {
    return prb_hash(salt ^ static_cast<uint32_t>(slot) * 0x5BD1E995u, pass);
}

/** RNN xy: a note within y of `midi`; x 1 = only what `inScale(midi)` accepts, 2 = whole octaves. */
template <typename InScale>
int random_note(int midi, int value, uint32_t draw, const InScale& inScale) {
    const int mode = (value >> 4) & 0x0F, reach = value & 0x0F;
    int found[31], n = 0;
    for (int d = -reach; d <= reach; ++d) {
        const int m = midi + (mode == 2 ? 12 * d : d);
        if (m >= 0 && m <= 127 && (mode != 1 || inScale(m))) found[n++] = m;
    }
    return n > 0 ? found[draw % static_cast<uint32_t>(n)] : midi;
}

/** RNS xy: a slice from x to y, either way round. */
inline constexpr int random_slice(int value, uint32_t draw) {
    const int x = (value >> 4) & 0x0F, y = value & 0x0F;
    const int lo = x < y ? x : y, hi = x < y ? y : x;
    return lo + static_cast<int>(draw % static_cast<uint32_t>(hi - lo + 1));
}

// ─── REP and RTO ─────────────────────────────────────────────────────────────────────────────────

/** What a REP repeats down its own column. `type` 0 = nothing. */
struct RepColumn { int type = 0, value = 0, step = 0, lo = 0, hi = 0; };

/** Commands that are about the row or the column itself, which a REP does not copy. */
inline constexpr bool fx_repeats(int type) {
    return type != FX_NONE && type != FX_AUS && type != FX_AUF && type != FX_NTH && type != FX_PRB &&
           type != FX_REP && type != FX_RTO && !is_condition(type);
}

/** One row past the REPs of a phrase (`rep[1..3]`): fills `step`'s empty columns and arms new ones.
 *  `authored` = the row as written, `plays` = its NTH / PRB let it play (a held row still counts). */
inline void repeat_columns(RepColumn (&rep)[4], const PhraseStep& authored, bool plays, PhraseStep& step) {
    for (int slot = 1; slot <= 3; ++slot) {
        RepColumn& r = rep[slot];
        if (step_fx_type(authored, slot) != FX_NONE) { r = RepColumn{}; continue; }
        if (r.type == FX_NONE) continue;
        r.value = std::clamp(r.value + r.step, r.lo, r.hi);
        if (plays) step_set_fx(step, slot, r.type, r.value);
    }
    if (!plays) return;
    for (int slot = 2; slot <= 3; ++slot) {
        if (step_fx_type(step, slot) != FX_REP || !fx_repeats(step_fx_type(step, slot - 1))) continue;
        RepColumn& r = rep[slot];
        r.type  = step_fx_type(step, slot - 1);
        const int most = effect_value_max(r.type);
        r.value = std::clamp(step_fx_value(step, slot - 1), 0, most);
        r.step  = (step_fx_value(step, slot) & 0xFF) - 0x80;
        int limit = r.step < 0 ? 0 : most;
        for (int s = 1; s <= 3; ++s)
            if (step_fx_type(step, s) == FX_RTO) limit = std::min(step_fx_value(step, s) & 0xFF, most);
        r.lo = r.step < 0 ? std::min(limit, r.value) : 0;
        r.hi = r.step < 0 ? r.value : std::max(limit, r.value);
    }
}

}  // namespace songcore

#endif
