// TrackWerk's additions to STK (GPL-3.0-or-later): set STK up for a voice, and play its rawwaves from memory.
//
// STK reads ModalBar's strike, Mandolin's body and Wurley's waves from rawwave files (FileWvIn / FileLoop). Here
// they are compiled in (tw_rawwaves.cpp) and shared by every voice: MemWvIn / MemLoop are STK's FileWvIn / FileLoop
// playing such a table, with no file and no copy. The three instruments use them where marked `// TrackWerk:`.
#ifndef TW_STK_H
#define TW_STK_H
#include "FileLoop.h"

namespace tw_stk {

// A rawwave: 16-bit samples at 22050 Hz, as STK's .raw files hold them; `peak` is the largest |sample|, so that
// sample / peak is what STK's FileWvIn gives after its normalize().
struct RawWave { const short* data; unsigned long size; int peak; };
extern const RawWave marmstk1, sinewave, fwavblnk;
extern const RawWave* const mandolin[12];   // mand1.raw .. mand12.raw

// STK set up for TrackWerk: 48 kHz, no warnings or error text printed. Call before making any STK object (a voice's
// first member does it); it changes nothing after the first call, so it is safe on the audio thread.
inline void init() {
    stk::Stk::setSampleRate(48000.0);
    stk::Stk::showWarnings(false);
    stk::Stk::printErrors(false);
}
struct Init { Init() { init(); } };

// FileWvIn on a RawWave: plays it once at the rate set (FileWvIn::tick without file chunks).
class MemWvIn : public stk::FileWvIn {
public:
    MemWvIn() = default;
    explicit MemWvIn(const RawWave& wave) { setWave(wave); }
    void setWave(const RawWave& wave);
    using stk::FileWvIn::tick;
    stk::StkFloat tick(unsigned int channel = 0) override;
private:
    const RawWave* wave_ = nullptr;
    stk::StkFloat scale_ = 0.0;
};

// FileLoop on a RawWave: loops it (FileLoop::tick without file chunks), the frequency and phase offset as FileLoop's.
class MemLoop : public stk::FileLoop {
public:
    MemLoop() = default;
    explicit MemLoop(const RawWave& wave) { setWave(wave); }
    void setWave(const RawWave& wave);
    using stk::FileWvIn::tick;
    stk::StkFloat tick(unsigned int channel = 0) override;
private:
    const RawWave* wave_ = nullptr;
    stk::StkFloat scale_ = 0.0;
};

}  // namespace tw_stk

#endif
