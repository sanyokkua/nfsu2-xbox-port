/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * Helpers that run on host threads or after the title's pad read and never execute guest code: the save search and
 * the settings menu's pause (overlay_host_pause; the decision is nfsu2_pause_read in nfsu2_logic.c). They read and
 * write guest memory directly, in single aligned words or bytes. NFSU1's timer watchdog is not here: NFS Underground 2
 * has no such timer table (docs/research/world-facts.md, R5). */
#include "nfsu2_game.h"

#include <stdio.h>
#include <stdlib.h>

#include <xbox/xboxrecomp.h>

#define G16(va) (*(volatile uint16_t *)((uint8_t *)xbox_GetMemoryOffset() + (uint32_t)(va)))
#define G32(va) (*(volatile uint32_t *)((uint8_t *)xbox_GetMemoryOffset() + (uint32_t)(va)))

const char *nfsu2_game_dir(void)
{
    const char *d = getenv("NFSU2_GAME_DIR");
    return d && *d ? d : "game";
}

/* ---- save search --------------------------------------------------------------------------------------------- */

int nfsu2_newest_save(char *stem, size_t cap)
{
    (void)stem;
    (void)cap;
    return 0;                          /* NFSU2's save folder is not wired yet (another migration step) */
}

void nfsu2_host_init(void) {}

/* ---- the settings menu pauses a race ------------------------------------------------------------------------- */

/* Game facts (docs/research/world-facts.md, R5): the flow state, 6 in a race; the step count, +1 a game step; the
 * race's world clock, +1 a world step, frozen while the title's pause menu is up. Unlike NFSU1's race clock it runs
 * from the race's load. The "playing" words of a scripted camera sequence stay set from the race intro through the
 * start countdown to about 3 s after the green light (play test round 1). Tested on the Quick Race grid: Start in the
 * intro's fly-by is ignored by the title (the race comes out identical), Start in the countdown opens the title's
 * pause, which holds the whole race (resumed, it goes on step for step as if never stopped). So Start is sent
 * whenever the world clock runs, and while those words are set a press the title did not take is sent again. */
#define FLOW_STATE  0x00428E34u
#define FLOW_RACE   6u
#define STEP_COUNT  0x004289C0u
#define RACE_CLOCK  0x003A4C74u    /* world steps since the race was loaded; frozen in the title's pause */
#define NIS_PLAYING 0x0038DBB0u    /* three words, +0 +0x18 +0x30: a scripted camera sequence (race intro) runs */

static unsigned s_pause_gen;          /* menu openings (render thread writes, game thread reads) */
static unsigned s_pause_retry;        /* game thread: presses re-armed during the intro and countdown */
static int s_pause_open;

/* The kit overlay, render thread: 1 when the menu opens, 0 when it closes. Only records the request; the press is
 * made on the game thread at the title's next pad read. Defining it also tells the overlay the game can pause. */
void overlay_host_pause(int paused)
{
    if (paused)
        __atomic_add_fetch(&s_pause_gen, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&s_pause_open, paused != 0, __ATOMIC_RELEASE);
}

static uint32_t race_clock(void)
{
    return G32(RACE_CLOCK);
}

static int intro_playing(void)
{
    return G32(NIS_PLAYING) || G32(NIS_PLAYING + 0x18) || G32(NIS_PLAYING + 0x30);
}

/* Game thread, after the title's XInputGetState (sub_00337EEC, called from its pad poll at 0x001C2322) filled the
 * XINPUT_STATE at `state` (+0 packet number, +4 buttons). Only the first read of a game step counts. With the menu
 * never opened this only reads guest memory. */
void nfsu2_pause_pad_state(uint32_t state)
{
    static Nfsu2Pause s;
    static uint32_t last_step = ~0u, last_rc;
    static int have_rc;
    uint32_t step = G32(STEP_COUNT), flow, rc;
    int in_race, driving, clock_still, event, open;
    unsigned add;

    if (step == last_step)
        return;
    last_step = step;
    flow = G32(FLOW_STATE);
    in_race = flow == FLOW_RACE;
    rc = in_race ? race_clock() : 0;
    driving = in_race && have_rc && rc != 0 && rc != last_rc;
    clock_still = in_race && have_rc && rc != 0 && rc == last_rc;
    open = __atomic_load_n(&s_pause_open, __ATOMIC_ACQUIRE);
    add = nfsu2_pause_read(&s, __atomic_load_n(&s_pause_gen, __ATOMIC_ACQUIRE) + s_pause_retry, open, driving,
                           clock_still, &event);
    last_rc = rc;
    have_rc = in_race;
    if (add && state) {
        G16(state + 4) |= (uint16_t)add;
        G32(state) ^= 0x80000000u;     /* a packet number the title has not seen */
    }
    if (event == NFSU2_PEV_PRESSED)
        fprintf(stderr, "[pause] menu opened while driving (race clock %u, step %u): Start sent\n", rc, step);
    else if (event == NFSU2_PEV_SKIPPED)
        fprintf(stderr, "[pause] menu opened, no Start: not driving (flow %u, race clock %u%s)\n", flow, rc,
                clock_still ? ", stopped: paused or finished" : in_race && rc == 0 ? ", not loaded" : "");
    else if (event == NFSU2_PEV_CONFIRMED)
        fprintf(stderr, "[pause] the game is paused (race clock stopped at %u, step %u)\n", rc, step);
    else if (event == NFSU2_PEV_NOT_CONFIRMED && open && in_race && intro_playing()) {
        s_pause_retry++;               /* the intro's fly-by ignores Start; the countdown takes it */
        fprintf(stderr, "[pause] not taken yet (race intro, race clock %u); Start again while the menu is open\n", rc);
    } else if (event == NFSU2_PEV_NOT_CONFIRMED)
        fprintf(stderr, "[pause] not confirmed: the race clock kept running (%u); not retried\n", rc);
}
