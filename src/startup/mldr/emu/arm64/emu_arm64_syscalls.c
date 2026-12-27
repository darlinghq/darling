/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "emu_arm64_blocking.h"
#include "emu_arm64_syscalls.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>

enum sc_kind {
	SC_NONE,
	SC_INT,
	SC_PATH,
	SC_STR,
	SC_OFLAGS,
	SC_IN,
	SC_OUT,
	SC_INOUT,
	SC_IOV_IN,
	SC_IOV_OUT,
	SC_RANGE,
	SC_DIRECT,
};

enum sc_size_kind { SC_SIZE_FIXED, SC_SIZE_ARG, SC_SIZE_BITS, SC_SIZE_PAGES };

struct sc_size {
	uint8_t kind;
	uint8_t arg;
	uint16_t scale;
	uint32_t add; // the fixed size, or what is added to the scaled argument
};

#define SC_FIXED(n) { SC_SIZE_FIXED, 0, 0, (n) }
#define SC_ARG(k, scale, add) { SC_SIZE_ARG, (k), (scale), (add) }
#define SC_BITS(k) { SC_SIZE_BITS, (k), 0, 0 }
#define SC_PAGES(k) { SC_SIZE_PAGES, (k), 0, 0 }

struct sc_arg {
	uint8_t kind;
	struct sc_size size;
};

struct sc_entry {
	const char* name;
	long host;
	int error;
	uint8_t count;
	struct sc_arg args[6];
};

static const struct sc_entry entries[] = {
#include "emu_arm64_syscalls.inc"
};

// The largest buffer a described argument may have: a larger one fails as the kernel's allocation would.
#define SC_MAX_BUFFER (64u << 20)
// UIO_MAXIOV
#define SC_MAX_IOV 1024

static bool arg_size(const struct sc_size* size, const uint64_t* x, size_t* out)
{
	uint64_t bytes;
	switch (size->kind) {
	case SC_SIZE_FIXED:
		bytes = size->add;
		break;
	case SC_SIZE_ARG:
		if (__builtin_mul_overflow(x[size->arg], (uint64_t)size->scale, &bytes) ||
			__builtin_add_overflow(bytes, (uint64_t)size->add, &bytes))
			return false;
		break;
	case SC_SIZE_PAGES: {
		// The ARM64 address space has the host's page size (emu_arm64_vm.c).
		const uint64_t page = (uint64_t)sysconf(_SC_PAGESIZE);
		if (x[size->arg] > UINT64_MAX - page)
			return false;
		bytes = (x[size->arg] + page - 1) / page;
		break;
	}
	default:
		// a node mask of x[k] bits, in longs
		if (x[size->arg] > (uint64_t)SC_MAX_BUFFER * 8)
			return false;
		bytes = (x[size->arg] + 63) / 64 * 8;
		break;
	}
	if (bytes > SC_MAX_BUFFER)
		return false;
	*out = (size_t)bytes;
	return true;
}

struct sc_call {
	void* buffers[6];
	struct iovec* iov[6];
	size_t iov_count[6];
	size_t sizes[6];
};

static void release(struct sc_call* call)
{
	for (int i = 0; i < 6; i++) {
		if (call->iov[i]) {
			for (size_t j = 0; j < call->iov_count[i]; j++)
				free(call->iov[i][j].iov_base);
			free(call->iov[i]);
		}
		free(call->buffers[i]);
	}
}

// An iovec array: each buffer gets a host copy, read from the guest when the kernel reads it.
static long prepare_iov(struct emu_arm64_vm* vm, struct sc_call* call, int i, uint64_t address, uint64_t count,
	bool kernel_reads)
{
	if (count > SC_MAX_IOV)
		return -EINVAL;
	if (!count)
		return 0;
	struct iovec* guest = calloc(count, sizeof(*guest));
	struct iovec* host = calloc(count, sizeof(*host));
	if (!guest || !host) {
		free(guest);
		free(host);
		return -ENOMEM;
	}
	call->iov[i] = host;
	call->iov_count[i] = count;
	_Static_assert(sizeof(struct iovec) == 16, "Linux LP64 iovec");
	if (!emu_arm64_vm_read(vm, address, guest, count * sizeof(*guest), false)) {
		free(guest);
		return -EFAULT;
	}
	size_t total = 0;
	long error = 0;
	for (size_t j = 0; j < count && !error; j++) {
		size_t length = guest[j].iov_len;
		if (length > SSIZE_MAX - total) {
			error = -EINVAL;
			break;
		}
		total += length;
		if (total > SC_MAX_BUFFER) {
			// The kernel stops at its own limit too; a short transfer is a valid result.
			length -= total - SC_MAX_BUFFER;
			total = SC_MAX_BUFFER;
		}
		host[j].iov_len = length;
		if (!length)
			continue;
		host[j].iov_base = malloc(length);
		if (!host[j].iov_base)
			error = -ENOMEM;
		else if (kernel_reads ? !emu_arm64_vm_read(vm, (uintptr_t)guest[j].iov_base, host[j].iov_base, length, false) :
			!emu_arm64_vm_access(vm, (uintptr_t)guest[j].iov_base, length, PROT_WRITE))
			error = -EFAULT;
		// the host buffer stands for this guest buffer
		guest[j].iov_len = length;
	}
	// keep the guest addresses for the copy out
	call->buffers[i] = guest;
	return error;
}

static bool write_iov(struct emu_arm64_vm* vm, const struct sc_call* call, int i, size_t done)
{
	const struct iovec* guest = call->buffers[i];
	for (size_t j = 0; j < call->iov_count[i] && done; j++) {
		const size_t length = call->iov[i][j].iov_len < done ? call->iov[i][j].iov_len : done;
		if (length && !emu_arm64_vm_write(vm, (uintptr_t)guest[j].iov_base, call->iov[i][j].iov_base, length))
			return false;
		done -= length;
	}
	return true;
}

bool emu_arm64_syscall_forward(struct emu_arm64_vm* vm, const uint64_t* x, uint64_t (*open_flags)(uint64_t),
	long* result)
{
	if (x[8] >= sizeof(entries) / sizeof(entries[0]) || !entries[x[8]].name)
		return false;
	const struct sc_entry* entry = &entries[x[8]];
	if (entry->host < 0) {
		*result = -entry->error;
		return true;
	}

	struct sc_call call = { 0 };
	uint64_t args[6] = { 0 };
	long error = 0;
	for (int i = 0; i < entry->count && !error; i++) {
		const struct sc_arg* arg = &entry->args[i];
		args[i] = x[i];
		if (arg->kind == SC_INT || arg->kind == SC_DIRECT)
			continue;
		if (arg->kind == SC_OFLAGS) {
			args[i] = open_flags(x[i]);
			continue;
		}
		size_t size = 0;
		if (arg->kind == SC_PATH || arg->kind == SC_STR) {
			if (!x[i])
				continue;
			const size_t capacity = arg->kind == SC_PATH ? PATH_MAX : arg->size.add;
			char* text = malloc(capacity);
			if (!text) {
				error = -ENOMEM;
				break;
			}
			call.buffers[i] = text;
			error = emu_arm64_vm_read_string(vm, x[i], text, capacity);
			args[i] = (uintptr_t)text;
			continue;
		}
		if (!arg_size(&arg->size, x, &size)) {
			error = arg->kind == SC_RANGE ? -ENOMEM : -EINVAL;
			break;
		}
		switch (arg->kind) {
		case SC_RANGE:
			if (size && !emu_arm64_vm_is_guest(vm, x[i], size))
				error = -ENOMEM;
			break;
		case SC_IOV_IN:
		case SC_IOV_OUT:
			error = prepare_iov(vm, &call, i, x[i], x[arg->size.arg], arg->kind == SC_IOV_IN);
			args[i] = (uintptr_t)call.iov[i];
			break;
		default:
			// a null pointer stays null for the kernel to judge
			if (!x[i] || !size)
				break;
			call.buffers[i] = calloc(1, size);
			call.sizes[i] = size;
			if (!call.buffers[i])
				error = -ENOMEM;
			else if (arg->kind != SC_OUT && !emu_arm64_vm_read(vm, x[i], call.buffers[i], size, false))
				error = -EFAULT;
			else if (arg->kind != SC_IN && !emu_arm64_vm_access(vm, x[i], size, PROT_WRITE))
				error = -EFAULT;
			args[i] = (uintptr_t)call.buffers[i];
			break;
		}
	}

	if (!error) {
		error = emu_arm64_blocking_call(entry->host, args[0], args[1], args[2], args[3], args[4], args[5]);
		struct emu_arm64_vm_output outputs[6];
		size_t count = 0;
		for (int i = 0; i < entry->count; i++) {
			const uint8_t kind = entry->args[i].kind;
			const bool copy = kind == SC_OUT ? error >= 0 :
				kind == SC_INOUT && (error >= 0 || error == -EINTR || error == -E2BIG);
			if (copy && call.sizes[i])
				outputs[count++] = (struct emu_arm64_vm_output){ x[i], call.buffers[i], call.sizes[i] };
			if (kind == SC_IOV_OUT && error > 0 && !write_iov(vm, &call, i, (size_t)error))
				error = -EFAULT;
		}
		if (count && !emu_arm64_vm_write_outputs(vm, outputs, count))
			error = -EFAULT;
	}
	release(&call);
	*result = error;
	return true;
}
