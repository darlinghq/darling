// SPDX-License-Identifier: GPL-3.0-only
// Tests of the libdarlinghost backend of CoreAudio (src/CoreAudio/CoreAudio/darlinghost/) against the scripted provider of dhb_fake.h.
// One line per check: "ok   name" or "FAIL name: got X, want Y". Host program; dhb.sh builds and runs it.
#pragma once
#include <stdio.h>
#include <CarbonCore/MacErrors.h>
#include <memory>
#include <unordered_map>
#include "dhb_fake.h"

extern Fake *fake;
extern int failed, ran;
#define CHECK(name, got, want) do { long long g_ = (long long)(got), w_ = (long long)(want); ran++; \
	if (g_ == w_) printf("ok   %s\n", name); else { failed++; printf("FAIL %s: got %lld, want %lld\n", name, g_, w_); } } while (0)

// A new provider, short retry times.
struct World
{
	Fake f;
	World() { fake = &f; DHResetForTest(); DHGetTuning() = DHTuning(); DHGetTuning().retryMs = 60; DHGetTuning().limitRetryMs = 300; }
	~World() { DHDrain(); fake = nullptr; }
	DHLink ensure(DHHandle *h = nullptr) { DHHandle x; return DHEnsure(h ? h : &x); }
};

void link();
