// src/CoreAudio/CoreAudio/tests/AudioHardwareListenerRegistryTest.cpp
#include "../AudioHardwareListenerRegistry.h"
#include <cassert>
#include <cstdio>
#include <vector>

int main()
{
	AudioHardwareListenerRegistry registry;

	std::vector<std::pair<uint32_t, void*>> fired;
	void (*proc1)(uint32_t, void*) = [](uint32_t selector, void* ctx) {
		static_cast<std::vector<std::pair<uint32_t, void*>>*>(ctx)->push_back({selector, ctx});
	};

	int ctxA = 1, ctxB = 2;
	registry.add(/*selector=*/'vol ', (void*)proc1, &ctxA);
	registry.add(/*selector=*/'vol ', (void*)proc1, &ctxB);
	registry.add(/*selector=*/'dev#', (void*)proc1, &ctxA);

	int firedCountVol = 0, firedCountDev = 0;
	registry.fire('vol ', [&](void* /*proc*/, void* /*ctx*/) { firedCountVol++; });
	registry.fire('dev#', [&](void* /*proc*/, void* /*ctx*/) { firedCountDev++; });
	registry.fire('xxxx', [&](void* /*proc*/, void* /*ctx*/) { firedCountVol++; firedCountDev++; });

	assert(firedCountVol == 2); // two listeners on 'vol '
	assert(firedCountDev == 1); // one listener on 'dev#'

	registry.remove('vol ', (void*)proc1, &ctxA);
	firedCountVol = 0;
	registry.fire('vol ', [&](void*, void*) { firedCountVol++; });
	assert(firedCountVol == 1); // only ctxB's listener remains

	// A listener on one scope and element is called for that address and for wildcards only.
	AudioHardwareListenerRegistry scoped;
	scoped.add('volm', 'inpt', 1, (void*)proc1, &ctxA);
	assert(scoped.empty() == false);
	int hits = 0;
	scoped.fire('volm', 'inpt', 1, [&](void*, void*) { hits++; });
	scoped.fire('volm', 'outp', 1, [&](void*, void*) { hits += 10; });
	scoped.fire('volm', 'inpt', 2, [&](void*, void*) { hits += 100; });
	scoped.fire('volm', 0x2a2a2a2a, 0xffffffffu, [&](void*, void*) { hits += 1000; });
	assert(hits == 1001);
	scoped.remove('volm', (void*)proc1, &ctxA); // another scope and element: removes nothing
	assert(scoped.empty() == false);
	scoped.remove('volm', 'inpt', 1, (void*)proc1, &ctxA);
	assert(scoped.empty());

	// The legacy AudioDevice listeners: their own channel and section only.
	auto wants = AudioHardwareListenerRegistry::legacyListenerWants;
	assert(wants(1, 0, 'outp', 1));
	assert(!wants(1, 0, 'outp', 2));
	assert(!wants(1, 0, 'outp', 0));
	assert(!wants(1, 0, 'inpt', 1));
	assert(!wants(1, 0, 'glob', 0));
	assert(wants(0, 0, 'glob', 0));
	assert(wants(0, 1, 'glob', 0));
	assert(wants(0xffffffffu, 0, 'outp', 2));
	assert(wants(2, 0xff, 'inpt', 2));

	printf("AudioHardwareListenerRegistryTest: OK\n");
	return 0;
}
