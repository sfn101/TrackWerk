// Compiles ayumi (upstream/, MIT) into its own namespace: its update_envelope() isn't static. GPL-3.0-or-later.
#include <math.h>
#include <string.h>
namespace tw_ayumi {
#include "upstream/ayumi.c"

// TrackWerk: ayumi_process() for the left side only. The voice is mono (channel A panned fully left), so the
// right side's interpolation and its 192-tap decimation FIR are skipped: half the work. Otherwise line for line
// ayumi_process(); ay->right is left untouched.
void ayumi_process_left(struct ayumi* ay) {
  int i;
  double y1;
  double* c_left = ay->interpolator_left.c;
  double* y_left = ay->interpolator_left.y;
  double* fir_left = &ay->fir_left[FIR_SIZE - ay->fir_index * DECIMATE_FACTOR];
  ay->fir_index = (ay->fir_index + 1) % (FIR_SIZE / DECIMATE_FACTOR - 1);
  for (i = DECIMATE_FACTOR - 1; i >= 0; i -= 1) {
    ay->x += ay->step;
    if (ay->x >= 1) {
      ay->x -= 1;
      y_left[0] = y_left[1];
      y_left[1] = y_left[2];
      y_left[2] = y_left[3];
      update_mixer(ay);
      y_left[3] = ay->left;
      y1 = y_left[2] - y_left[0];
      c_left[0] = 0.5 * y_left[1] + 0.25 * (y_left[0] + y_left[2]);
      c_left[1] = 0.5 * y1;
      c_left[2] = 0.25 * (y_left[3] - y_left[1] - y1);
    }
    fir_left[i] = (c_left[2] * ay->x + c_left[1]) * ay->x + c_left[0];
  }
  ay->left = decimate(fir_left);
}
}  // namespace tw_ayumi
