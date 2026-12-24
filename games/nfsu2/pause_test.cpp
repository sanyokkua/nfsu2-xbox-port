// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The NFS Underground 2 (Xbox) port authors
//
// pause_test.cpp: dev only. NFSU2_PAUSE_TEST="<race step>:open|close|shot,..." (a proof tool for the menu's pause)
// presses F1, or takes an overlay shot (NFSU2_OVERLAY_SHOT), at those race steps.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "core/overlay_core.h"
#include "overlay.h"

using namespace ov;

extern "C" {

// Game thread, after each game step: NFSU2_PAUSE_TEST. The F1 press goes through the overlay's own key path.
void nfsu2_overlay_test_step(long race_step) {
  struct Step { long at; char what; };
  static std::vector<Step> steps;
  static int parsed;
  if (!parsed) {
    parsed = 1;
    const char *p = getenv("NFSU2_PAUSE_TEST");
    while (p && *p) {
      char *end;
      long at = strtol(p, &end, 10);
      if (*end != ':') break;
      steps.push_back({at, end[1]});
      p = strchr(end, ',');
      p = p ? p + 1 : nullptr;
    }
    if (!steps.empty()) std::fprintf(stderr, "[pause] test: %d steps by race step\n", (int)steps.size());
  }
  for (const Step &s : steps) {
    if (s.at != race_step) continue;
    std::fprintf(stderr, "[pause] test: %s at race step %ld\n", s.what == 's' ? "shot" : "F1", race_step);
    if (s.what == 's') {
      __atomic_add_fetch(&core().shot_pending, 1, __ATOMIC_RELAXED);   // dev only: the render thread takes it
    } else {
      post_key("F1", true, 0);
      post_key("F1", false, 0);
    }
  }
}

// NFSU2_WATCH (hooks.c): 's' takes an overlay shot (NFSU2_OVERLAY_SHOT), 'f' presses F1.
void nfsu2_dev_overlay(char what) {
  if (what == 's') {
    __atomic_add_fetch(&core().shot_pending, 1, __ATOMIC_RELAXED);
  } else if (what == 'f') {
    post_key("F1", true, 0);
    post_key("F1", false, 0);
  }
}

void nfsu2_dev_key(const char *name) {
  post_key(name, true, 0);
  post_key(name, false, 0);
}

}  // extern "C"
