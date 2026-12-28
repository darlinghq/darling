/* SPDX-License-Identifier: GPL-3.0-only */
/* Test driver for the guest rows of macho_map (i386, x86_64fex): maps a Mach-O into a gmem window and prints
 * what an emulation engine would see. Never runs the guest.
 * Usage: driver_gm ROW FILE [peek ADDR LEN | hole ADDR]... [then ROW FILE]
 * ROW is i386, x86_64fex, or arm64 (a host row, which must be refused with a window base).
 * Output: "entry A", "seg NAME guest A size S prot P gmem Q" (Q = gmem_query, P = Mach-O initprot),
 * "peek A: hex bytes", "hole A gmem Q". */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "gmem.h"
#include "macho_map.h"

static const struct macho_arch *row(const char *n)
{
	if (!strcmp(n, "i386")) return &macho_arch_i386;
	if (!strcmp(n, "x86_64fex")) return &macho_arch_x86_64_fex;
	if (!strcmp(n, "arm64")) return &macho_arch_arm64;
	fprintf(stderr, "driver_gm: unknown row %s\n", n);
	exit(2);
}

static void map(const struct macho_arch *a, uint64_t base, const char *file)
{
	static struct macho_image img;
	macho_map_image_as(a, base, file, &img);
	printf("entry 0x%" PRIx64 "\n", img.entry);
	const uint8_t *fp = macho_file_ptr(&img, 0x200, 5); /* the 5 file bytes at 0x200, wherever they were mapped */
	printf("fileptr 0x200:");
	if (fp && gmem_check((uint64_t)fp, 5, GMEM_PROT_READ) != 0) printf(" outside the window");
	else for (int i = 0; fp && i < 5; i++) printf(" %02x", fp[i]);
	printf("\n");
	for (int i = 0; i < img.nsegs; i++) {
		const struct macho_seg *s = &img.segs[i];
		if (!s->mapped) { printf("seg %s unmapped\n", s->name); continue; }
		printf("seg %s guest 0x%" PRIx64 " size 0x%" PRIx64 " prot %u gmem %ld\n", s->name, s->vmaddr, s->vmsize, s->prot,
			gmem_query(base + s->vmaddr));
	}
}

int main(int argc, char **argv)
{
	if (argc < 3) return 2;
	const struct macho_arch *a = row(argv[1]);
	uint64_t size = a->guest_mem ? a->guest_hi : 1ull << 32; /* a host row only gets to refuse */
	void *w = mmap(NULL, size, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
	if (w == MAP_FAILED) { perror("reserve"); return 2; }
	uint64_t base = (uint64_t)w;
	munmap(w, size);
	if (gmem_init(base, size) < 0) { fprintf(stderr, "driver_gm: gmem_init failed\n"); return 2; }
	map(a, base, argv[2]);
	for (int i = 3; i < argc;) {
		if (!strcmp(argv[i], "peek") && i + 2 < argc) {
			uint64_t g = strtoull(argv[i + 1], 0, 0), n = strtoull(argv[i + 2], 0, 0);
			printf("peek 0x%" PRIx64 ":", g);
			if (gmem_check(base + g, n, GMEM_PROT_READ) != 0) printf(" unmapped");
			else for (uint64_t k = 0; k < n; k++) printf(" %02x", ((uint8_t *)(base + g))[k]);
			printf("\n");
			i += 3;
		} else if (!strcmp(argv[i], "hole") && i + 1 < argc) {
			uint64_t g = strtoull(argv[i + 1], 0, 0);
			printf("hole 0x%" PRIx64 " gmem %ld\n", g, gmem_query(base + g));
			i += 2;
		} else if (!strcmp(argv[i], "then") && i + 2 < argc) {
			map(row(argv[i + 1]), base, argv[i + 2]);
			i += 3;
		} else {
			return 2;
		}
	}
	return 0;
}
