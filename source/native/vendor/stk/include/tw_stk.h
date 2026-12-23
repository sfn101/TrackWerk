// TrackWerk's addition to STK (GPL-3.0-or-later): set STK up for a voice.
#ifndef TW_STK_H
#define TW_STK_H
#include "Stk.h"

namespace tw_stk {

// STK set up for TrackWerk: 48 kHz, no warnings or error text printed. Call before making any STK object (a voice's
// first member does it); it changes nothing after the first call, so it is safe on the audio thread.
inline void init() {
    stk::Stk::setSampleRate(48000.0);
    stk::Stk::showWarnings(false);
    stk::Stk::printErrors(false);
}
struct Init { Init() { init(); } };

}  // namespace tw_stk

#endif
