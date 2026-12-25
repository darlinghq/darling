/*
This file is part of Darling.

Copyright (C) 2026 Darling contributors

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "emu_m68k_trace.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdio.h>

namespace
{
constexpr uint64_t kFourGiB = 1ull << 32;
constexpr size_t kMaxTrapName = 127;
constexpr time_t M68K_TRACE_SNAPSHOT_SECONDS = 2;

uint32_t Load32(const uint8_t* p)
{
	uint32_t v;
	std::memcpy(&v, p, 4);
	return __builtin_bswap32(v);
}

uint16_t Load16(const uint8_t* p)
{
	uint16_t v;
	std::memcpy(&v, p, 2);
	return __builtin_bswap16(v);
}

bool IsImplementedStatus(uint8_t status)
{
	return status == M68K_TRACE_STATUS_CLASSIC || status == M68K_TRACE_STATUS_DARLING;
}

const char* StatusName(uint8_t status)
{
	switch (status)
	{
		case M68K_TRACE_STATUS_TODO: return "todo";
		case M68K_TRACE_STATUS_ABSENT: return "absent";
		case M68K_TRACE_STATUS_CLASSIC: return "classic";
		case M68K_TRACE_STATUS_DARLING: return "darling";
		default: return "unknown";
	}
}

uint32_t HashKey(uint32_t addr, uint8_t size)
{
	uint32_t x = (addr << 4) | (size & 0xFu);
	x ^= x >> 16;
	x *= 0x7FEB352Du;
	x ^= x >> 15;
	return x;
}

struct TrapReportRow
{
	uint16_t opcode;
	uint8_t status;
	const char* name;
	uint64_t count;
};
}

uint32_t m68k_parse_trace_env()
{
	const char* env = std::getenv("DARLING_M68K_TRACE");
	if (!env || !env[0])
		return 0;

	uint32_t flags = 0;
	const char* p = env;
	while (*p)
	{
		while (*p == ',' || *p == ' ' || *p == '\t')
			p++;
		const char* start = p;
		while (*p && *p != ',' && *p != ' ' && *p != '\t')
			p++;
		const size_t len = static_cast<size_t>(p - start);
		if (len == 5 && std::memcmp(start, "traps", 5) == 0)
			flags |= M68K_TRACE_TRAPS;
	}
	return flags;
}

m68k_trace_state::m68k_trace_state()
{
	clock_gettime(CLOCK_MONOTONIC, &last_dump);
	names.reserve(32768);
	names.push_back('\0');
	lowmem_buckets.assign(1024, -1);
	// Standalone engine manages Ticks and Time; mark them known until a Classic lowmem map replaces this.
	MarkLowmemRange(M68K_LM_TICKS, 4);
	MarkLowmemRange(M68K_LM_TIME, 4);
}

void m68k_trace_state::MarkLowmemRange(uint32_t start, uint32_t size)
{
	for (uint32_t i = 0; i < size && start + i < M68K_LOWMEM_SIZE; i++)
	{
		const uint32_t a = start + i;
		lowmem_known[a >> 3] |= static_cast<uint8_t>(1u << (a & 7));
	}
}

void m68k_trace_state::SetLowmemMap(uint32_t bitmap_addr, uint32_t bitmap_bytes)
{
	if (bitmap_addr < M68K_LOWMEM_SIZE || bitmap_bytes != sizeof(lowmem_known)
		|| static_cast<uint64_t>(bitmap_addr) + bitmap_bytes > kFourGiB)
	{
		std::fprintf(stderr, "libdarling-m68k: invalid trace lowmem bitmap 0x%x (%u bytes)\n", bitmap_addr, bitmap_bytes);
		return;
	}
	const auto* src = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(bitmap_addr));
	std::memcpy(lowmem_known, src, sizeof(lowmem_known));
}

uint32_t m68k_trace_state::InternGuestName(uint32_t name_addr)
{
	if (name_addr < M68K_LOWMEM_SIZE)
		return 0;
	const auto* s = reinterpret_cast<const char*>(static_cast<uintptr_t>(name_addr));
	size_t len = 0;
	while (len < kMaxTrapName && static_cast<uint64_t>(name_addr) + len < kFourGiB && s[len] != '\0')
		len++;
	if (len == 0)
		return 0;
	const uint32_t off = static_cast<uint32_t>(names.size());
	names.insert(names.end(), s, s + len);
	names.push_back('\0');
	return off;
}

void m68k_trace_state::SetTraps(uint32_t entries_addr, uint32_t count)
{
	if (count > kMaxTraps)
	{
		std::fprintf(stderr, "libdarling-m68k: too many trace trap entries (%u > %u)\n", count, kMaxTraps);
		return;
	}
	const uint64_t byte_len = static_cast<uint64_t>(count) * M68K_TRACE_TRAP_SIZE;
	if (count > 0 && (entries_addr < M68K_LOWMEM_SIZE || static_cast<uint64_t>(entries_addr) + byte_len > kFourGiB))
	{
		std::fprintf(stderr, "libdarling-m68k: invalid trace trap table 0x%x (%u entries)\n", entries_addr, count);
		return;
	}

	std::memset(slot_status, 0, sizeof(slot_status));
	std::memset(slot_name_off, 0, sizeof(slot_name_off));
	std::memset(exact_status, 0, sizeof(exact_status));
	std::memset(exact_name_off, 0, sizeof(exact_name_off));
	names.assign(1, '\0');
	if (count == 0)
		return;

	const auto* base = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(entries_addr));
	for (uint32_t i = 0; i < count; i++)
	{
		const uint8_t* p = base + static_cast<size_t>(i) * M68K_TRACE_TRAP_SIZE;
		const uint16_t word = Load16(p);
		const uint8_t status = p[2];
		const uint8_t flags = p[3];
		const uint32_t name_addr = Load32(p + 4);
		if ((word & 0xF000u) != 0xA000u || status > M68K_TRACE_STATUS_DARLING || flags > M68K_TRACE_TRAP_EXACT)
			continue;
		const uint32_t off = InternGuestName(name_addr);
		if (flags == M68K_TRACE_TRAP_EXACT)
		{
			exact_status[word & 0x0FFFu] = status;
			exact_name_off[word & 0x0FFFu] = off;
		}
		else
		{
			const uint32_t slot = (word & 0x0800u) ? (kOsSlots + (word & 0x03FFu)) : (word & 0x00FFu);
			slot_status[slot] = status;
			slot_name_off[slot] = off;
		}
	}
}

void m68k_trace_state::Classify(uint16_t opcode, uint8_t* out_status, const char** out_name) const
{
	const uint32_t exact = opcode & 0x0FFFu;
	if (exact_status[exact] != M68K_TRACE_STATUS_UNKNOWN || exact_name_off[exact] != 0)
	{
		*out_status = exact_status[exact];
		*out_name = exact_name_off[exact] ? &names[exact_name_off[exact]] : "-";
		return;
	}
	const uint32_t slot = (opcode & 0x0800u) ? (kOsSlots + (opcode & 0x03FFu)) : (opcode & 0x00FFu);
	if (slot_status[slot] != M68K_TRACE_STATUS_UNKNOWN || slot_name_off[slot] != 0)
	{
		*out_status = slot_status[slot];
		*out_name = slot_name_off[slot] ? &names[slot_name_off[slot]] : "-";
		return;
	}
	*out_status = M68K_TRACE_STATUS_UNKNOWN;
	*out_name = "-";
}

void m68k_trace_state::RehashLowmem(size_t new_cap)
{
	std::vector<int32_t> buckets(new_cap, -1);
	const size_t mask = new_cap - 1;
	for (size_t i = 0; i < lowmem_hits.size(); i++)
	{
		size_t pos = HashKey(lowmem_hits[i].addr, lowmem_hits[i].size) & mask;
		while (buckets[pos] >= 0)
			pos = (pos + 1) & mask;
		buckets[pos] = static_cast<int32_t>(i);
	}
	lowmem_buckets.swap(buckets);
}

void m68k_trace_state::RecordLowmemRead(uint32_t addr, uint8_t size, uint32_t pc)
{
	if ((lowmem_hits.size() + 1) * 2 > lowmem_buckets.size())
		RehashLowmem(lowmem_buckets.size() * 2);

	const size_t mask = lowmem_buckets.size() - 1;
	size_t pos = HashKey(addr, size) & mask;
	while (lowmem_buckets[pos] >= 0)
	{
		m68k_lowmem_hit& hit = lowmem_hits[static_cast<size_t>(lowmem_buckets[pos])];
		if (hit.addr == addr && hit.size == size)
		{
			hit.count++;
			return;
		}
		pos = (pos + 1) & mask;
	}
	lowmem_buckets[pos] = static_cast<int32_t>(lowmem_hits.size());
	lowmem_hits.push_back(m68k_lowmem_hit{ addr, pc, 1, size });
}

void m68k_trace_state::Dump()
{
	std::FILE* out = stderr;
	bool close_out = false;
	const char* out_path = std::getenv("DARLING_M68K_TRACE_OUT");
	if (out_path && out_path[0])
	{
		out = std::fopen(out_path, "ae");
		if (out)
			close_out = true;
		else
		{
			std::fprintf(stderr, "libdarling-m68k: cannot open trace output %s: %s\n", out_path, std::strerror(errno));
			out = stderr;
		}
	}

	std::vector<TrapReportRow> rows;
	uint64_t total_traps = 0;
	for (uint32_t i = 0; i < kNumOpcodes; i++)
	{
		if (trap_counts[i] == 0)
			continue;
		const uint16_t opcode = static_cast<uint16_t>(0xA000u | i);
		uint8_t status = M68K_TRACE_STATUS_UNKNOWN;
		const char* name = "-";
		Classify(opcode, &status, &name);
		rows.push_back(TrapReportRow{ opcode, status, name, trap_counts[i] });
		total_traps += trap_counts[i];
	}

	std::sort(rows.begin(), rows.end(), [](const TrapReportRow& a, const TrapReportRow& b) {
		const bool impl_a = IsImplementedStatus(a.status);
		const bool impl_b = IsImplementedStatus(b.status);
		if (impl_a != impl_b)
			return !impl_a;
		if (a.count != b.count)
			return a.count > b.count;
		return a.opcode < b.opcode;
	});

	flockfile(out);
	std::fprintf(out, "m68k-trace: traps (total=%llu, unique=%zu)\n",
		static_cast<unsigned long long>(total_traps), rows.size());
	for (const TrapReportRow& r : rows)
	{
		std::fprintf(out, "  0x%04X  %-8s  count=%llu  %s\n",
			r.opcode, StatusName(r.status), static_cast<unsigned long long>(r.count), r.name);
	}

	std::vector<m68k_lowmem_hit> lm = lowmem_hits;
	std::sort(lm.begin(), lm.end(), [](const m68k_lowmem_hit& a, const m68k_lowmem_hit& b) {
		if (a.count != b.count)
			return a.count > b.count;
		if (a.addr != b.addr)
			return a.addr < b.addr;
		return a.size < b.size;
	});

	std::fprintf(out, "m68k-trace: unlisted-lowmem (unique=%zu)\n", lm.size());
	for (const m68k_lowmem_hit& h : lm)
	{
		std::fprintf(out, "  0x%04X  size=%u  count=%llu  first_pc=0x%08X\n",
			h.addr, static_cast<unsigned>(h.size), static_cast<unsigned long long>(h.count), h.first_pc);
	}

	std::fflush(out);
	funlockfile(out);
	if (close_out)
		std::fclose(out);
	dumped = true;
	traps_dumped = traps_recorded;
	clock_gettime(CLOCK_MONOTONIC, &last_dump);
}

void m68k_trace_state::DumpIfDue()
{
	if (traps_recorded == traps_dumped)
		return;
	timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	if (now.tv_sec - last_dump.tv_sec >= M68K_TRACE_SNAPSHOT_SECONDS)
		Dump();
}
