// TrackWerk (GPL-3.0-or-later): compiles DigiSophie's sophie.c (upstream/, MIT, unchanged) as C++ inside namespace
// tw_sophie. MSVC has no __attribute__ or __builtin_expect: they mean nothing to the sound (inlining hints), so they
// are defined away here, for this file only. GCC and Clang read them as they are.
#include <stdint.h>
#if defined(_MSC_VER) && !defined(__clang__)
#define __attribute__(x)
#define __builtin_expect(x, expected) (x)
#endif

namespace tw_sophie {
#include "upstream/sophie.c"
}  // namespace tw_sophie
