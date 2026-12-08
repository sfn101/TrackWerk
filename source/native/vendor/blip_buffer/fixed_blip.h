// TrackWerk (GPL-3.0-or-later): a Blip_Buffer on a buffer of its own, for chip voices made on the audio thread.
// Blip_Buffer::set_sample_rate() reallocs its buffer unless the size already matches, so this sets the buffer
// and the matching size first: set_sample_rate() then allocates nothing, and the destructor frees nothing.
#pragma once
#include "Blip_Buffer.h"

template <long Rate, int Msec>
class FixedBlip : public Blip_Buffer {
public:
    static constexpr long kSize = (Rate * (Msec + 1) + 999) / 1000;   // set_sample_rate()'s own formula
    explicit FixedBlip(long clockRate) {
        buffer_ = storage_;
        buffer_size_ = kSize;
        set_sample_rate(Rate, Msec);
        clock_rate(static_cast<uint32_t>(clockRate));
    }
    ~FixedBlip() { buffer_ = nullptr; }   // the base's free(buffer_) is then free(nullptr)

private:
    buf_t_ storage_[kSize + blip_buffer_extra_];
};
