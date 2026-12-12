// SPDX-License-Identifier: GPL-3.0-or-later
#include "lang.h"
#define X(id, t, e) {t, e},
static const char *const table[STR_N][LANG_N] = {STRINGS(X)};
const char *tr(int lang, int id) { return table[id][lang]; }
