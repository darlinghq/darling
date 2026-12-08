// SPDX-License-Identifier: GPL-3.0-only
// The forks and Finder information of a classic Mac OS file, read from the containers that carry them
// outside HFS: MacBinary I, II and III, AppleSingle, AppleDouble and BinHex 4.0.
#ifndef MACFORK_CONTAINER_H
#define MACFORK_CONTAINER_H

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>

struct Forks
{
    std::string data;
    std::string rsrc;
    // FInfo and FXInfo as the com.apple.FinderInfo attribute holds them; only meaningful if hasFinder
    std::array<uint8_t, 32> finder{};
    bool hasFinder = false;
};

// The input is not what its format says, or it is damaged (truncated, bad CRC, bad length).
struct Reject : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

// Each looksLike function says whether the bytes claim to be that container; it throws Reject for a
// container that claims to be MacBinary II/III or BinHex and fails its checks, and returns false with
// a reason in `why` when the bytes are simply something else.
bool looksLikeMacBinary(const std::string& bytes, std::string& why);
Forks parseMacBinary(const std::string& bytes);

bool isAppleSingle(const std::string& bytes);
bool isAppleDouble(const std::string& bytes);
// An AppleDouble header carries no data fork: the caller fills Forks::data from the companion file.
Forks parseAppleSingle(const std::string& bytes);
Forks parseAppleDouble(const std::string& bytes);

bool looksLikeBinHex(const std::string& bytes);
Forks parseBinHex(const std::string& bytes);

#endif
