/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * rename() of a directory while other threads stat() files below it and elsewhere does not crash, and no file is lost:
 * POSIX lets them run at once. In Darling each stat() notes the path for fsgetpath() and each rename() rewrites the noted
 * paths below it (see id_paths.c).
 */

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define FILES 1500
#define THREADS 8

static // the longer paths still fit the emulation's table of paths by file ID, which takes host paths below 360 bytes
static char root[64], longdir[1024], moved[1024];
static volatile int stop;

static void* churn(void* arg)
{
	unsigned seed = (unsigned) (long) arg;
	char path[1100];
	struct stat st;

	while (!stop) {
		int i = rand_r(&seed) % FILES;

		// files of the directory that is renamed, and files with much shorter paths
		snprintf(path, sizeof(path), "%s/%d", (i & 1) ? longdir : root, i);
		stat(path, &st);
	}
	return NULL;
}

static int create(const char* path)
{
	FILE* f = fopen(path, "w");

	if (f == NULL) {
		perror(path);
		return -1;
	}
	return fclose(f);
}

int main(void)
{
	char path[1100], component[101];
	pthread_t threads[THREADS];
	long renames = 0;

	strcpy(root, "/private/tmp/rename-stat.XXXXXX");
	if (mkdtemp(root) == NULL) {
		perror("mkdtemp");
		return 1;
	}
	memset(component, 'd', 100);
	component[100] = 0;
	strcpy(longdir, root);
	for (int i = 0; i < 2; i++) {
		strcat(longdir, "/");
		strcat(longdir, component);
		if (mkdir(longdir, 0755) != 0) {
			perror(longdir);
			return 1;
		}
	}
	strcpy(moved, longdir);
	moved[strlen(moved) - 1] = 'e';
	for (int i = 0; i < FILES; i++) {
		snprintf(path, sizeof(path), "%s/%d", (i & 1) ? longdir : root, i);
		if (create(path) != 0)
			return 1;
	}

	for (long i = 0; i < THREADS; i++)
		pthread_create(&threads[i], NULL, churn, (void*) (i + 1));
	for (time_t end = time(NULL) + 20; time(NULL) < end; renames += 2) {
		if (rename(longdir, moved) != 0 || rename(moved, longdir) != 0) {
			printf("FAIL rename: %s\n", strerror(errno));
			return 1;
		}
	}
	stop = 1;
	for (int i = 0; i < THREADS; i++)
		pthread_join(threads[i], NULL);

	for (int i = 0; i < FILES; i++) {
		struct stat st;

		snprintf(path, sizeof(path), "%s/%d", (i & 1) ? longdir : root, i);
		if (stat(path, &st) != 0) {
			printf("FAIL lost: %s\n", path);
			return 1;
		}
		unlink(path);
	}
	for (int i = 0; i < 2; i++) {
		rmdir(longdir);
		*strrchr(longdir, '/') = 0;
	}
	rmdir(root);
	printf("PASS fsgetpath-rename-stat-race, %ld renames\n", renames);
	return 0;
}
