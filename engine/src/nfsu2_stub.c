/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * Migration step T2 only: the step lock with no NFS Underground 2 facts yet. Off: the title's own frame time.
 * Replaced by nfsu2_steplock.c, written for NFSU2 in step T6. The host helpers are in nfsu2_host.c. */
#include "nfsu2_game.h"

volatile int nfsu2_fps60_want;


int nfsu2_steplock_on(void) { return 0; }
void nfsu2_steplock_vblank(void) {}
float nfsu2_steplock_dt(float measured) { return measured; }
void nfsu2_steplock_after_step(void) {}
unsigned nfsu2_steplock_flip(unsigned field) { return field; }
void nfsu2_steplock_pad_state(uint32_t state) { (void)state; }
uint32_t nfsu2_steplock_clock(uint32_t real, uint32_t from) { (void)from; return real; }
int nfsu2_steplock_seed(uint32_t *seed) { (void)seed; return 0; }
long nfsu2_steplock_race_step(void) { return -1; }
unsigned long long nfsu2_steplock_steps(void) { return 0; }
void nfsu2_steplock_probe(int kind, uint32_t ret, uint32_t ret2) { (void)kind; (void)ret; (void)ret2; }
