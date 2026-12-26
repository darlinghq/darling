// SPDX-License-Identifier: GPL-3.0-only
// Helper dylib supplying 320 real __eh_frame FDEs on arm64; cxx_threads_main registers them via __unw_add_dynamic_fde to grow DwarfFDECache past 64 and 256 entries.
#define EXPORT __attribute__((__visibility__("default")))

template <int N>
static __attribute__((noinline)) void dwarf_leaf(int v) {
	alignas(64) int pad[8];
	pad[0] = v + N;
	__asm__ volatile("" : "+m"(pad) : "r"(v) : "x19", "x21", "x23", "x25", "x27", "d8", "d10", "d12", "d14");
	throw pad[0] - N;
}

template <int N>
static __attribute__((noinline)) int dwarf_site(int v) {
	alignas(64) int pad[8];
	pad[0] = v;
	try {
		__asm__ volatile("" : "+m"(pad) :: "x19", "x21", "x23", "x25", "x27", "d8", "d10", "d12", "d14");
		dwarf_leaf<N>(pad[0]);
	} catch (int x) {
		return x;
	}
	return -1;
}

template <int... Is>
static int dispatch_impl(int idx, int v) {
	using Fn = int (*)(int);
	static constexpr Fn table[] = { &dwarf_site<Is>... };
	return table[static_cast<unsigned>(idx) % static_cast<unsigned>(sizeof...(Is))](v);
}

template <int N, int... Is>
struct Seq : Seq<N - 1, N - 1, Is...> {};
template <int... Is>
struct Seq<0, Is...> {
	static int call(int idx, int v) { return dispatch_impl<Is...>(idx, v); }
};

extern "C" EXPORT int cxx_dwarf_throw(int idx, int v) {
	return Seq<320>::call(idx, v);
}
