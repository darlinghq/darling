/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <darlinginference/inference.h>
#include "VNImageSampling.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void require(bool condition, const char *description)
{
    if (!condition)
        throw std::runtime_error(description);
}

void checkerboard()
{
    constexpr unsigned gridWidth = 19, gridHeight = 17;
    constexpr unsigned width = (gridWidth + 1) * 8, height = (gridHeight + 1) * 8;
    constexpr unsigned stride = width * 4 + 16;
    std::vector<uint8_t> pixels(stride * height);
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x) {
            uint8_t *p = pixels.data() + y * stride + x * 4;
            p[0] = p[1] = p[2] = (x + y) % 2 ? 255 : 0;
            p[3] = 255;
        }
    VNImageView source{pixels.data(), nullptr, width, height, stride, 0, VNImageRGBA, 0, 0};
    VNImageGrid grid{gridWidth, gridHeight, {0, 0, gridWidth, gridHeight}};
    std::vector<float> rgb(gridWidth * gridHeight * 3);
    std::vector<float> guide(gridWidth * gridHeight);
    for (double phase : {0.0, 0.5}) {
        // A half-pixel origin makes center-only sampling land on one color.
        VNImageRegion roi{phase / width, phase / height, 8.0 * gridWidth / width, 8.0 * gridHeight / height};
        require(VNSampleImageGrid(&source, {}, roi, grid, rgb.data(), false), "sample checkerboard RGB");
        require(VNSampleImageGrid(&source, {}, roi, grid, guide.data(), true), "sample checkerboard guide");
        for (float value : rgb)
            require(std::abs(value - 0.5f) <= 0.02f, "checkerboard RGB is not uniform");
        for (float value : guide)
            require(std::abs(value - 0.5f) <= 0.02f, "checkerboard guide is not uniform");
    }

    // Only the horizontal axis shrinks. Sampling across rows would blur the step.
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x) {
            uint8_t *p = pixels.data() + y * stride + x * 4;
            p[0] = p[1] = p[2] = (y % 2) * (x % 2) ? 255 : 0;
        }
    VNImageRegion roi{0.5 / width, 0, 8.0 * gridWidth / width, double(gridHeight) / height};
    require(VNSampleImageGrid(&source, {}, roi, grid, guide.data(), true), "sample horizontal stripes");
    for (unsigned y = 0; y < gridHeight; ++y)
        for (unsigned x = 0; x < gridWidth; ++x)
            require(std::abs(guide[y * gridWidth + x] - (y % 2 ? 0.5f : 0.0f)) <= 0.02f,
                "averaging changed the untouched axis");
}

void unchangedAtGridResolution()
{
    const uint8_t rgba[] = {7, 46, 103, 255, 31, 0, 40, 128, 99, 99, 99, 0, 12, 72, 133, 255};
    VNImageView source{rgba, nullptr, 2, 2, 8, 0, VNImageRGBA, 0, 0};
    for (unsigned width : {2u, 4u}) {
        VNImageGrid grid{width, width, {0, 0, double(width), double(width)}};
        std::vector<float> actual(width * width * 3), expected(actual.size());
        require(VNSampleImageGrid(&source, {}, {0, 0, 1, 1}, grid, actual.data(), false), "sample small image");

        // The original center sample clamps each edge, then bilinearly interpolates RGB.
        for (unsigned y = 0; y < width; ++y)
            for (unsigned x = 0; x < width; ++x) {
                float fx = std::fmin(1.0, std::fmax(0.0, (x + 0.5) / width * 2 - 0.5));
                float fy = std::fmin(1.0, std::fmax(0.0, (y + 0.5) / width * 2 - 0.5));
                for (unsigned c = 0; c < 3; ++c) {
                    float a = rgba[c] * (1.0f / rgba[3]), b = rgba[4 + c] * (1.0f / rgba[7]);
                    float d = rgba[12 + c] * (1.0f / rgba[15]);
                    float top = a + (b - a) * fx;
                    float bottom = d * fx;
                    expected[(y * width + x) * 3 + c] = top * (1 - fy) + bottom * fy;
                }
            }
        require(std::memcmp(actual.data(), expected.data(), actual.size() * sizeof(float)) == 0,
            "center samples changed at or below grid resolution");
    }
}

void benchmark(const std::string& resources, unsigned workers)
{
    using Clock = std::chrono::steady_clock;
    constexpr unsigned width = 1920, height = 1080, stride = 1984;
    std::vector<uint8_t> luma(stride * height), chroma(stride * (height / 2));
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x) {
            luma[y * stride + x] = 16 + (x * 3 + y * 5) % 220;
            if (y % 2 == 0 && x % 2 == 0) {
                chroma[(y / 2) * stride + x] = 64 + (x + y) % 128;
                chroma[(y / 2) * stride + x + 1] = 64 + (x + 2 * y) % 128;
            }
        }
    VNImageView source{luma.data(), chroma.data(), width, height, stride, stride, VNImage420Video, 0.2126f, 0.0722f};
    DIModel *loaded = nullptr;
    char message[160];
    int status = di_load((resources + "/person-landscape.pseg").c_str(), &loaded, message, sizeof(message));
    require(status == DI_OK && loaded, message);
    std::unique_ptr<DIModel, decltype(&di_free)> model(loaded, di_free);
    unsigned h, w;
    di_dimensions(model.get(), &h, &w);
    const VNImageGrid grid = VNFitImageGrid(w, h, width, height);
    constexpr unsigned maskWidth = 256, maskHeight = 192;
    constexpr unsigned frames = 25;
    double preprocessing = 0, total = 0;
    unsigned checksum = 0;
    for (unsigned frame = 0; frame <= frames; ++frame) {
        const auto start = Clock::now();
        std::vector<float> input(w * h * 3), map(w * h), mask(maskWidth * maskHeight);
        std::vector<uint8_t> bytes(mask.size());
        const auto beforeSampling = Clock::now();
        require(VNSampleImageGrid(&source, {}, {0, 0, 1, 1}, grid, input.data(), false), "420v sampling");
        const auto sampled = Clock::now();
        status = di_run(model.get(), input.data(), input.size(), map.data(), map.size(), workers,
            message, sizeof(message));
        require(status == DI_OK, message);
        VNReprojectMask(map.data(), grid, mask.data(), maskWidth, maskHeight);
        for (size_t i = 0; i < bytes.size(); ++i)
            bytes[i] = uint8_t(VNFastMaskProbability(VNUnitProbability(mask[i])) * 255 + 0.5f);
        const auto done = Clock::now();
        for (uint8_t item : bytes)
            checksum += item;
        if (frame) {
            preprocessing += std::chrono::duration<double, std::milli>(sampled - beforeSampling).count();
            total += std::chrono::duration<double, std::milli>(done - start).count();
        }
    }
    std::printf("1920x1080 420v, fast, %u workers, %u frames: preprocessing %.3f ms, CPU pipeline %.3f ms (%u)\n",
        workers, frames, preprocessing / frames, total / frames, checksum);
}
}

int main(int argc, char **argv)
{
    try {
        if (argc == 1) {
            checkerboard();
            unchangedAtGridResolution();
            std::puts("8x checkerboard RGB and guide within 0.02 of 0.5, independent axes and unchanged center sampling");
        } else {
            require(argc == 4 && std::string(argv[1]) == "--benchmark", "usage: --benchmark resources workers");
            benchmark(argv[2], unsigned(std::strtoul(argv[3], nullptr, 10)));
        }
    } catch (const std::exception& failure) {
        std::fprintf(stderr, "%s\n", failure.what());
        return 1;
    }
}
