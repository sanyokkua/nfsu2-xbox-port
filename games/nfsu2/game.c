/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * game.c -- NFS Underground 2 (Xbox, USA): identity and boot (the boot itself is engine/src/common/boot.c). */
#include "common/boot.h"
#include "common/game_api.h"
#include "nfsu2.h"

#include <stdlib.h>

const char *game_title(void) { return "NFS Underground 2"; }
const char *game_log_name(void) { return "nfsu2"; }

/* The sticks pass as they are: the game has its own dead zone and range. */
int game_stick_range(void) { return 0; }

static void game_init(void)
{
    nfsu2_options_load();
    nfsu2_host_init();
}

int game_main(void)
{
    /* The Xbox Live account sign-up stops the game's workers and frees its buffers before it asks the dashboard for its
     * page: refused and back in the title, the game calls freed objects and crashes (2026-12-19). The app exits there, as
     * the Xbox leaves the game for the dashboard. */
    setenv("RECOMP_DASHBOARD_LAUNCH", "exit", 0);
    return recomp_boot("Need for Speed: Underground 2 (Xbox)", game_init);
}
