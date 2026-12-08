// Compiles emu76489 (upstream/, MIT) into its own namespace. GPL-3.0-or-later.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace tw_emu76489 {
#include "upstream/emu76489.c"
}
