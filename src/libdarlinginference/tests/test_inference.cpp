/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <darlinginference/inference.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace {
void require(bool condition, const char *message)
{
    if (!condition)
        throw std::runtime_error(message);
}

std::vector<uint8_t> read(const std::string& path)
{
    std::ifstream input(path, std::ios::binary);
    require(bool(input), "missing model or fixture");
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

uint32_t next(uint32_t& state)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

std::vector<float> makeInput(unsigned w, unsigned h, const std::string& name,
    const std::vector<uint8_t>& portrait)
{
    std::vector<float> rgb(w * h * 3);
    uint32_t seed = 2026;
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            float *p = rgb.data() + (y * w + x) * 3;
            if (name == "ramp") {
                p[0] = float(x) / (w - 1);
                p[1] = float(y) / (h - 1);
                p[2] = float((x + y) % 17) / 16;
            } else if (name == "noise") {
                for (unsigned c = 0; c < 3; ++c)
                    p[c] = float(next(seed) >> 8) / 16777216;
            } else {
                const unsigned line = (y * 256 + 128) / h;
                for (unsigned c = 0; c < 3; ++c)
                    p[c] = float(portrait[(line * 256 + x) * 3 + c]) / 255;
            }
        }
    return rgb;
}

float compare(const std::vector<float>& mask, const std::vector<uint8_t>& reference)
{
    require(reference.size() == mask.size() * 2, "wrong fixture dimensions");
    float peak = 0;
    for (size_t i = 0; i < mask.size(); ++i) {
        float expected = float(reference[2 * i] | (unsigned(reference[2 * i + 1]) << 8)) / 65535;
        require(mask[i] >= 0 && mask[i] <= 1, "invalid probability");
        peak = std::max(peak, std::abs(mask[i] - expected));
    }
    require(peak <= 1e-3f, "probabilities differ from reference");
    return peak;
}

void concurrent(const DIModel *model, const std::vector<float>& input, const std::vector<float>& expected)
{
    std::atomic<bool> good{true};
    std::atomic<unsigned> ready{0};
    auto run = [&] {
        std::vector<float> mask(expected.size());
        ++ready;
        while (ready.load() < 4)
            std::this_thread::yield();
        for (unsigned i = 0; i < 3; ++i)
            if (di_run(model, input.data(), input.size(), mask.data(), mask.size(), 4, nullptr, 0) != DI_OK ||
                    mask != expected)
                good = false;
    };
    std::array<std::thread, 3> other;
    for (auto& thread : other)
        thread = std::thread(run);
    run();
    for (auto& thread : other)
        thread.join();
    require(good, "concurrent inference disagrees");
}

void accuracy(const std::string& resources, const std::string& tests)
{
    const auto portrait = read(tests + "/portrait.rgb");
    require(portrait.size() == 256 * 256 * 3, "wrong portrait size");
    for (const std::string label : {"general", "landscape"}) {
        DIModel *loaded = nullptr;
        char message[160];
        int status = di_load((resources + "/person-" + label + ".pseg").c_str(), &loaded, message, sizeof(message));
        require(status == DI_OK && loaded && !message[0], message);
        std::unique_ptr<DIModel, decltype(&di_free)> model(loaded, di_free);
        unsigned h, w;
        di_dimensions(model.get(), &h, &w);
        require(w == 256 && h == (label == "general" ? 256u : 144u), "wrong input shape");
        for (const std::string name : {"portrait", "ramp", "noise"}) {
            auto input = makeInput(w, h, name, portrait);
            auto reference = read(tests + "/" + label + "-" + name + ".u16");
            std::vector<float> mask(h * w), parallel(h * w);
            status = di_run(model.get(), input.data(), input.size(), mask.data(), mask.size(), 1,
                message, sizeof(message));
            require(status == DI_OK && !message[0], message);
            // Exercise contention on the first attempt to start the pool.
            if (label == "general" && name == "portrait")
                concurrent(model.get(), input, mask);
            float peak = compare(mask, reference);
            for (unsigned workers : {2u, 4u}) {
                status = di_run(model.get(), input.data(), input.size(), parallel.data(), parallel.size(), workers,
                    message, sizeof(message));
                require(status == DI_OK && !message[0], message);
                require(mask == parallel, "worker counts disagree");
                peak = std::max(peak, compare(parallel, reference));
            }
            std::printf("%s %s, 1/2/4 workers: max difference %.9g\n", label.c_str(), name.c_str(), peak);
            require(di_run(model.get(), input.data(), input.size(), mask.data(), mask.size() - 1, 1, message, sizeof(message))
                == DI_INVALID_ARGUMENT && message[0], "accepts wrong output size");
            input[0] = NAN;
            require(di_run(model.get(), input.data(), input.size(), mask.data(), mask.size(), 1, message, sizeof(message))
                == DI_INVALID_ARGUMENT && message[0], "accepts non-finite RGB");
        }
    }
}

void damaged(const std::string& resources, const std::string& path)
{
    unsigned refused = 0, accepted = 0;
    uint32_t seed = 2026;
    for (const std::string label : {"general", "landscape"}) {
        const auto clean = read(resources + "/person-" + label + ".pseg");
        for (unsigned i = 0; i < 600; ++i) {
            auto bytes = clean;
            bool invalid = true;
            if (i < 300) {
                bytes.resize(i * (bytes.size() - 1) / 300);
            } else if (i < 548) {
                const unsigned index = i - 300;
                bytes[index] ^= uint8_t(1u << (next(seed) % 8));
                invalid = index < 24;
            } else if (i < 573) {
                bytes.insert(bytes.end(), i - 547, uint8_t(i));
            } else {
                const size_t index = 68 + 2 * (next(seed) % ((bytes.size() - 68) / 2));
                bytes[index] = uint8_t(next(seed));
                bytes[index + 1] = 0x7e;
                invalid = i == 573;
                if (invalid) {
                    bytes[68] = 0;
                    bytes[69] = 0x7e;
                }
            }

            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            output.write(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            output.close();
            require(bool(output), "cannot save damage fixture");

            DIModel *loaded = nullptr;
            char message[160];
            int status = di_load(path.c_str(), &loaded, message, sizeof(message));
            std::unique_ptr<DIModel, decltype(&di_free)> model(loaded, di_free);
            if (status != DI_OK) {
                require(status == DI_INVALID_MODEL && !loaded && message[0], "bad load error");
                ++refused;
            } else {
                require(!invalid, "accepted an invalid header, length or coefficient");
                unsigned h, w;
                di_dimensions(loaded, &h, &w);
                std::vector<float> input(size_t(h) * w * 3, 0.25f), mask(size_t(h) * w);
                // Structurally valid mutations can overflow. In that case the API must report an error.
                status = di_run(loaded, input.data(), input.size(), mask.data(), mask.size(), 1, message, sizeof(message));
                if (status == DI_OK)
                    require(std::all_of(mask.begin(), mask.end(), [](float v) { return v >= 0 && v <= 1; }),
                        "accepted damage produced invalid output");
                else
                    require(status == DI_EXECUTION_FAILED && message[0], "bad inference error");
                ++accepted;
            }
        }
    }
    std::remove(path.c_str());
    std::printf("%u variants, %u refused, %u accepted\n", accepted + refused, refused, accepted);
}
}

int main(int argc, char **argv)
{
    try {
        require(argc == 4, "usage: test_inference [accuracy|damaged] resources fixtures-or-temp");
        if (std::string(argv[1]) == "accuracy")
            accuracy(argv[2], argv[3]);
        else if (std::string(argv[1]) == "damaged")
            damaged(argv[2], argv[3]);
        else
            require(false, "unknown test");
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "%s\n", failure.what());
        return 1;
    }
}
