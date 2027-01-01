// SPDX-License-Identifier: GPL-3.0-only
#include "dhb_test.h"
#include <string.h>

Fake *fake;
int failed, ran;

static int32_t fConnect(uint32_t *c, uint32_t *m) { return fake->connect(c, m); }
static int32_t fOpen(uint32_t c, dh_audio_desc *d, uint32_t *ch) { return fake->open(c, d, ch); }
static int32_t fWrite(uint32_t c, uint32_t ch, const void *b, uint32_t n, uint32_t t, uint32_t *w) { return fake->write(c, ch, b, n, t, w); }
static int32_t fClock(uint32_t c, uint32_t ch, dh_audio_clock_t *o) { return fake->clock(c, ch, o); }
static int32_t fClose(uint32_t c, uint32_t ch) { return fake->close(c, ch); }
const DHApi &DHGetApi() { static const DHApi api = { fConnect, fOpen, fWrite, fClock, fClose }; return api; }

static void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

void link()
{
	{	// a provider that is there: one connect, one open and close at the first question, none at the next
		World w;
		CHECK("nothing asked at creation", fake->connects + fake->opens, 0);
		DHHandle h;
		CHECK("ready", w.ensure(&h), kDHReady);
		CHECK("one connect", fake->connects, 1);
		CHECK("one probe open", fake->opens, 1);
		CHECK("and its close", fake->closes, 1);
		CHECK("rate of the provider", h.fmt.rate, 48000);
		CHECK("period of the provider", h.fmt.period, 480);
		CHECK("latency of the provider", h.fmt.latencyUs, 20000);
		CHECK("not offscreen", h.offscreen, 0);
		CHECK("ready again", w.ensure(), kDHReady);
		CHECK("still one open", fake->opens, 1);
		CHECK("still one connect", fake->connects, 1);
	}
	{	// an offscreen provider is known as such
		World w;
		fake->mode = DH_MODE_OFFSCREEN;
		DHHandle h;
		w.ensure(&h);
		CHECK("offscreen", h.offscreen, 1);
	}
	{	// no provider yet: asked again only after the retry time, found when it comes
		World w;
		fake->connectRc = DH_E_PROVIDER;
		CHECK("no provider: none", w.ensure(), kDHNone);
		CHECK("no provider: none again", w.ensure(), kDHNone);
		CHECK("asked once, not for every question", fake->connects, 1);
		fake->connectRc = DH_OK;
		sleepMs(100);
		CHECK("after the retry time the device is there", w.ensure(), kDHReady);
	}
	{	// the first open fails because the Mac has no output: none, later yes
		World w;
		fake->openScript.push_back(DH_E_PROVIDER);
		CHECK("open fails with DH_E_PROVIDER: none", w.ensure(), kDHNone);
		sleepMs(100);
		CHECK("and then it works", w.ensure(), kDHReady);
		CHECK("the connection was made once", fake->connects, 1);
	}
	{	// the provider is gone: final, never asked again
		World w;
		fake->connectRc = DH_E_PROVIDER_GONE;
		CHECK("gone", w.ensure(), kDHGone);
		fake->connectRc = DH_OK;
		sleepMs(100);
		CHECK("gone: still gone after the retry time", w.ensure(), kDHGone);
		CHECK("gone: not asked again", fake->connects, 1);
	}
	{	// an open right after a close can be DH_E_LIMIT: tried again for a short time
		World w;
		for (int i = 0; i < 5; i++) fake->openScript.push_back(DH_E_LIMIT);
		CHECK("LIMIT then ok", w.ensure(), kDHReady);
		CHECK("five refused, one taken", fake->opens, 6);
	}
	{	// the provider's words are input
		World w;
		fake->rate = 0;
		CHECK("rate 0: none", w.ensure(), kDHNone);
		CHECK("rate 0: the probe channel was closed", fake->closes, 1);
	}
	{
		World w;
		fake->rate = 1000000;
		CHECK("rate 1e6: none", w.ensure(), kDHNone);
	}
	{	// the format of the device changes after a start
		World w;
		DHHandle h;
		w.ensure(&h);
		DHFormat f = h.fmt; f.rate = 44100;
		DHSetFormat(f);
		DHHandle h2;
		w.ensure(&h2);
		CHECK("a new format is kept", h2.fmt.rate, 44100);
	}
	{	// no device any more: the next question asks after the retry time, and the first to say so is told
		World w;
		w.ensure();
		CHECK("dead: the first is told", DHMarkDead(), 1);
		CHECK("dead: the second is not", DHMarkDead(), 0);
		CHECK("dead: none", w.ensure(), kDHNone);
		sleepMs(100);
		CHECK("dead: alive again after the retry time", w.ensure(), kDHReady);
	}
}

int main(int argc, char **argv)
{
	const char *only = argc > 1 ? argv[1] : "";
	auto on = [&](const char *n) { return !*only || !strcmp(only, n); };
	if (on("link")) link();
	printf("%d checks, %d failed\n", ran, failed);
	return failed ? 1 : 0;
}
