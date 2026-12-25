// Copyright 2016 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// Chord bank shared by several engines.

#ifndef PLAITS_DSP_CHORDS_CHORD_BANK_H_
#define PLAITS_DSP_CHORDS_CHORD_BANK_H_

#include "stmlib/dsp/hysteresis_quantizer.h"

#include "stmlib/utils/buffer_allocator.h"

#include <algorithm>

namespace plaits {

const int kChordNumNotes = 4;
const int kChordNumVoices = kChordNumNotes + 1;

// #define JON_CHORDS

#ifdef JON_CHORDS
const int kChordNumChords = 17;
#else
const int kChordNumChords = 11;
#endif  // JON_CHORDS

class ChordBank {
 public:
  ChordBank() { }
  ~ChordBank() { }
  
  void Init(stmlib::BufferAllocator* allocator);
  void Reset();
  
  int ComputeChordInversion(
      float inversion, float* ratios, float* amplitudes);

  // TrackWerk: a chord command's notes (specs/chords-on-synths.md), ratios to
  // the played note, ascending, played instead of the chord table. count 0: the table.
  inline void use_notes(const float* ratios, int count) {
    own_count_ = count < 0 ? 0 : (count > kChordNumNotes ? kChordNumNotes : count);
    for (int i = 0; i < kChordNumNotes; ++i) {
      own_[i] = i < own_count_ ? ratios[i] : 1.0f;
    }
  }
  inline bool own_notes() const { return own_count_ > 0; }
  // One note's gain: the table's four at 0.25, the same power whatever the count.
  inline float note_gain(int note) const {
    static const float kGain[kChordNumNotes] = { 0.5f, 0.353553f, 0.288675f, 0.25f };
    return !own_count_ ? 0.25f : (note < own_count_ ? kGain[own_count_ - 1] : 0.0f);
  }
  
  inline void Sort() {
    for (int i = 0; i < kChordNumNotes; ++i) {
      float r = ratio(i);
      while (r > 2.0f) {
        r *= 0.5f;
      }
      sorted_ratios_[i] = r;
    }
    std::sort(&sorted_ratios_[0], &sorted_ratios_[kChordNumNotes]);
  }
  
  inline void set_chord(float parameter) {
    chord_index_quantizer_.Process(parameter * 1.02f);
  }
  
  inline int chord_index() const {
    return chord_index_quantizer_.quantized_value();
  }
  
  inline const float* ratios() const {
    return &ratios_[chord_index() * kChordNumNotes];
  }

  inline float ratio(int note) const {
    if (own_count_) return own_[note];
    return ratios_[chord_index() * kChordNumNotes + note];
  }

  inline float sorted_ratio(int note) const {
    if (own_count_) return own_[note];
    return sorted_ratios_[note];
  }
  
  inline int num_notes() const {
    if (own_count_) return own_count_;
    return note_count_[chord_index()];
  }

 private:
  stmlib::HysteresisQuantizer2 chord_index_quantizer_;
  
  float* ratios_;
  float* sorted_ratios_;
  int* note_count_;
  float own_[kChordNumNotes] = {};  // TrackWerk: use_notes()
  int own_count_ = 0;
  
  static const float chords_[kChordNumChords][kChordNumNotes];
  
  DISALLOW_COPY_AND_ASSIGN(ChordBank);
};

}  // namespace plaits

#endif  // PLAITS_DSP_CHORDS_CHORD_BANK_H_