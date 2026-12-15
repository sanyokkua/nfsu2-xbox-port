/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * Migration step T2 only: the game layer's host helpers with no NFS Underground 2 facts yet: no pause, no watchdog.
 * Replaced by nfsu2_host.c, written for NFSU2 in step T5. The step lock is nfsu2_steplock.c. */
#include "nfsu2_game.h"

#include <stdlib.h>

volatile float nfsu2_detail_distance = 1.0f;

const char *nfsu2_game_dir(void)
{
    const char *d = getenv("NFSU2_GAME_DIR");
    return d && *d ? d : "game";
}

int nfsu2_newest_save(char *stem, size_t cap) { (void)stem; (void)cap; return 0; }
void nfsu2_host_init(void) {}
void nfsu2_pause_pad_state(uint32_t state) { (void)state; }
