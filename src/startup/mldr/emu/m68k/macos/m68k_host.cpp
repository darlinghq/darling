// SPDX-License-Identifier: GPL-3.0-only
// Runs a raw 68000 image on Moira in a bounded guest RAM. ABI: TRAP #0, d0 = 1 write(a0, d1) or 2 exit(a0).
// Statuses 70 (guest fault) and 71 (harness error) are reserved.
#include <sys/sysctl.h>
#include <sys/types.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "Moira.h"
#include "host/ha_cpu.h"

namespace {

constexpr uint32_t kRamSize = 0x100000;  // addresses are masked to 24 bits by the 68000 model
constexpr uint32_t kLoad = 0x1000;
constexpr uint64_t kBudget = 10000000;  // instructions
constexpr int kExitFault = 70;
constexpr int kExitHost = 71;

class Guest final : public moira::Moira {
public:
    Guest() : ram_(kRamSize, 0) { setModel(moira::CPUModel::M68000); }

    bool load(const std::vector<uint8_t>& image) {
        if (image.empty() || image.size() > kRamSize - kLoad - 0x1000) return false;
        std::memcpy(&ram_[kLoad], image.data(), image.size());
        put32(0, kRamSize);  // reset vectors: initial SSP, initial PC
        put32(4, kLoad);
        reset();
        return true;
    }

    int run() {
        for (uint64_t n = 0; n < kBudget; n++) {
            execute();
            if (exited_) return exit_code_;
            if (fault_.size()) break;
        }
        fail("instruction budget exhausted");
        std::fprintf(stderr, "m68k: FAULT: %s (pc=%06x)\n", fault_.c_str(), fault_pc_);
        return kExitFault;
    }

    void print_regs() const {
        std::fprintf(stderr, "regs:");
        for (int i = 0; i < 8; i++) std::fprintf(stderr, " d%d=%08x", i, reg.d[i]);
        for (int i = 0; i < 8; i++) std::fprintf(stderr, " a%d=%08x", i, reg.a[i]);
        std::fprintf(stderr, "\n");
    }

    void disassemble_n(int count) const {
        uint32_t addr = kLoad;
        for (int i = 0; i < count; i++) {
            int len = 0;
            std::string s = disassemble("%i", addr, &len);
            std::printf("%06x: %s\n", addr, s.c_str());
            addr += len;
        }
    }

    // A bad access records a fault and reads as 0; run() stops after the instruction.
    bool in_ram(uint32_t addr, uint32_t n) const { return n <= kRamSize && addr <= kRamSize - n; }

    uint8_t read8(uint32_t a) const override { return static_cast<uint8_t>(get(a, 1)); }
    uint16_t read16(uint32_t a) const override { return static_cast<uint16_t>(get(a, 2)); }
    uint32_t read32(uint32_t a) const override { return get(a, 4); }
    void write8(uint32_t a, uint8_t v) const override { set(a, 1, v); }
    void write16(uint32_t a, uint16_t v) const override { set(a, 2, v); }
    void write32(uint32_t a, uint32_t v) const override { set(a, 4, v); }

    bool handleTrap(moira::u8 nr, moira::u32&) override {
        if (nr != 0) return false;
        switch (reg.d[0]) {
            case 1: {
                const uint32_t ptr = reg.a[0], len = reg.d[1];
                const uint32_t at = ptr & getAddrMask();
                if (!in_ram(at, len)) { fail("write: buffer outside guest RAM"); break; }
                if (len) std::fwrite(ram_.data() + at, 1, len, stdout);
                std::fflush(stdout);
                break;
            }
            case 2:
                exited_ = true;
                exit_code_ = static_cast<int>(reg.a[0] & 0xFF);
                break;
            default:
                fail("unknown harness call " + std::to_string(reg.d[0]));
        }
        return true;
    }

    void willExecute(moira::M68kException, moira::u16 vector) override {
        fail("unhandled exception, vector " + std::to_string(vector) + (vector == 3 ? " (address error)" : ""));
    }

private:
    void fail(const std::string& why) const {
        if (fault_.empty()) {
            fault_ = why;
            fault_pc_ = getPC0() & 0xFFFFFF;
        }
    }
    void put32(uint32_t a, uint32_t v) {
        for (int i = 0; i < 4; i++) ram_[a + i] = static_cast<uint8_t>(v >> (24 - 8 * i));
    }
    uint32_t get(uint32_t a, uint32_t n) const {
        if (!in_ram(a, n)) {
            fail("read of " + std::to_string(n) + " byte(s) outside guest RAM at " + hex(a));
            return 0;
        }
        uint32_t v = 0;
        for (uint32_t i = 0; i < n; i++) v = (v << 8) | ram_[a + i];
        return v;
    }
    void set(uint32_t a, uint32_t n, uint32_t v) const {
        if (!in_ram(a, n)) {
            fail("write of " + std::to_string(n) + " byte(s) outside guest RAM at " + hex(a));
            return;
        }
        for (uint32_t i = 0; i < n; i++) ram_[a + i] = static_cast<uint8_t>(v >> (8 * (n - 1 - i)));
    }
    static std::string hex(uint32_t a) {
        char b[16];
        std::snprintf(b, sizeof b, "0x%06x", a);
        return b;
    }

    mutable std::vector<uint8_t> ram_;
    mutable std::string fault_;
    mutable uint32_t fault_pc_ = 0;
    bool exited_ = false;
    int exit_code_ = 0;
};

// Moira is plain C++ and runs on every host; the report says which one (translated=1 means Rosetta).
bool report_host() {
    int translated = -1;
    size_t len = sizeof translated;
    if (sysctlbyname("sysctl.proc_translated", &translated, &len, nullptr, 0) != 0) {
        std::fprintf(stderr, "m68k: sysctl.proc_translated unavailable\n");
        return false;
    }
    std::fprintf(stderr, "m68k: host %s, sysctl.proc_translated=%d\n", HA_CPU_NAME, translated);
    // a binary built for the host arch must run natively; only an explicit Rosetta smoke (M68K_ROSETTA=1) may be translated
    const char* host = std::getenv("HOST_ARCH");
    if (host && !std::strcmp(host, HA_CPU_NAME) && translated != 0 && !std::getenv("M68K_ROSETTA")) {
        std::fprintf(stderr, "m68k: %s binary is translated; expected native\n", HA_CPU_NAME);
        return false;
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    bool regs = false;
    int dis = 0;
    const char* path = nullptr;
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "--regs")) regs = true;
        else if (!std::strcmp(argv[i], "--dis") && i + 1 < argc) dis = std::atoi(argv[++i]);
        else path = argv[i];
    }
    if (!path) {
        std::fprintf(stderr, "usage: m68k_host [--regs] [--dis COUNT] guest.bin\n");
        return kExitHost;
    }
    if (!report_host()) return kExitHost;
    std::vector<uint8_t> image;
    if (FILE* f = std::fopen(path, "rb")) {
        uint8_t buf[4096];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) image.insert(image.end(), buf, buf + n);
        std::fclose(f);
    } else {
        std::perror(path);
        return kExitHost;
    }
    Guest g;
    if (!g.load(image)) {
        std::fprintf(stderr, "m68k: bad image %s\n", path);
        return kExitHost;
    }
    if (dis) {
        g.disassemble_n(dis);
        return 0;
    }
    const int rc = g.run();
    if (regs) g.print_regs();
    return rc;
}
