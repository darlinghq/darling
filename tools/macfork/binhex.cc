// SPDX-License-Identifier: GPL-3.0-only
// BinHex 4.0: RFC 1741 and the BinHex 4.0 definition. The CRC-16 is the one of MacBinary
// (ResourceFiles/CRC16.h), computed over the bytes alone: the definition's bit by bit algorithm
// shifts two zero bytes in to flush its register, which the table driven function does not need.
#include <climits>
#include <cstdio>
#include <cstring>
#include <vector>

#include "CRC16.h"
#include "container.h"

namespace {

const char kBanner[] = "must be converted with BinHex";
const char kAlphabet[] = "!\"#$%&'()*+,-012345689@ABCDEFGHIJKLMNPQRSTUVXYZ[`abcdefhijklmpqr";

void check(const std::vector<uint8_t>& b, size_t off, size_t len, const char* what)
{
    if (off + len + 2 > b.size())
        throw Reject(std::string("BinHex: truncated: ") + what + " and its CRC are not all there");
    if (len > INT_MAX)
        throw Reject(std::string("BinHex: the ") + what + " is larger than 2 GiB");
    uint16_t stored = uint16_t(b[off + len] << 8 | b[off + len + 1]);
    uint16_t computed = CalculateCRC(0, reinterpret_cast<const char*>(&b[off]), int(len));
    if (stored != computed)
    {
        char msg[96];
        std::snprintf(msg, sizeof msg, "BinHex: CRC error in the %s: stored 0x%04x, computed 0x%04x", what, stored, computed);
        throw Reject(msg);
    }
}

uint32_t be32(const std::vector<uint8_t>& b, size_t off)
{
    return uint32_t(b[off]) << 24 | uint32_t(b[off + 1]) << 16 | uint32_t(b[off + 2]) << 8 | b[off + 3];
}

// the 6-bit values of the characters between the first pair of colons after the banner
std::vector<uint8_t> sextets(const std::string& s)
{
    int value[256];
    for (int& v : value)
        v = -1;
    for (int i = 0; i < 64; i++)
        value[uint8_t(kAlphabet[i])] = i;

    size_t at = s.find(kBanner);
    size_t colon = at == std::string::npos ? at : s.find(':', at);
    if (colon == std::string::npos)
        throw Reject("BinHex: no line starting the data with a colon");
    std::vector<uint8_t> out;
    for (size_t i = colon + 1; i < s.size(); i++)
    {
        uint8_t c = uint8_t(s[i]);
        if (c == ':')
            return out;
        if (c == '\r' || c == '\n' || c == ' ' || c == '\t')
            continue;
        if (value[c] < 0)
        {
            char msg[64];
            std::snprintf(msg, sizeof msg, "BinHex: invalid character 0x%02x at byte %zu", c, i);
            throw Reject(msg);
        }
        out.push_back(uint8_t(value[c]));
    }
    throw Reject("BinHex: truncated: the data does not end with a colon");
}

} // namespace

bool looksLikeBinHex(const std::string& s)
{
    return s.find(kBanner) != std::string::npos;
}

Forks parseBinHex(const std::string& s)
{
    // four characters make three bytes; bits left over at the end are padding
    std::vector<uint8_t> packed;
    uint32_t acc = 0;
    int bits = 0;
    for (uint8_t v : sextets(s))
    {
        acc = acc << 6 | v;
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            packed.push_back(uint8_t(acc >> bits));
        }
    }

    // run length coding: X 0x90 N is N copies of X, and 0x90 0x00 is a literal 0x90
    std::vector<uint8_t> b;
    for (size_t i = 0; i < packed.size(); i++)
    {
        if (packed[i] != 0x90)
        {
            b.push_back(packed[i]);
            continue;
        }
        if (++i >= packed.size())
            throw Reject("BinHex: truncated: the data ends in a run length marker");
        if (packed[i] == 0)
            b.push_back(0x90);
        else if (b.empty())
            throw Reject("BinHex: a run length marker with nothing to repeat");
        else
        {
            uint8_t last = b.back();
            b.insert(b.end(), packed[i] - 1, last);
        }
    }

    if (b.empty() || b[0] < 1 || b[0] > 63)
        throw Reject("BinHex: the file name length is not 1 to 63");
    size_t header = 1 + size_t(b[0]) + 1 + 4 + 4 + 2 + 4 + 4;
    check(b, 0, header, "header");
    size_t p = 1 + size_t(b[0]) + 1;
    if (b[p - 1] != 0)
        throw Reject("BinHex: unsupported version " + std::to_string(b[p - 1]));
    uint64_t dataLen = be32(b, p + 10);
    uint64_t rsrcLen = be32(b, p + 14);
    size_t dataAt = header + 2;
    if (dataAt + dataLen + 2 > b.size())
        throw Reject("BinHex: truncated: the data fork and its CRC are not all there");
    check(b, dataAt, dataLen, "data fork");
    size_t rsrcAt = dataAt + dataLen + 2;
    if (rsrcAt + rsrcLen + 2 > b.size())
        throw Reject("BinHex: truncated: the resource fork and its CRC are not all there");
    check(b, rsrcAt, rsrcLen, "resource fork");

    Forks f;
    f.data.assign(reinterpret_cast<const char*>(&b[dataAt]), dataLen);
    f.rsrc.assign(reinterpret_cast<const char*>(&b[rsrcAt]), rsrcLen);
    f.hasFinder = true;
    std::memcpy(f.finder.data(), &b[p], 10); // type, creator, flags
    // the definition keeps the top five flag bits only: the rest is state of the file on the machine that wrote it
    f.finder[8] &= 0xF8;
    f.finder[9] = 0;
    return f;
}
