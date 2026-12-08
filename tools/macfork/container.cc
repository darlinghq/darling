// SPDX-License-Identifier: GPL-3.0-only
// MacBinary: the MacBinary II and III specifications (public, by Dennis Jones and Leonard Rosenthol).
// AppleSingle and AppleDouble: RFC 1740. The CRC-16 is the one Rez uses (ResourceFiles/CRC16.h).
#include "container.h"

#include <cstdio>
#include <cstring>

#include "CRC16.h"

namespace {

uint16_t be16(const std::string& s, size_t off)
{
    return uint16_t(uint8_t(s[off]) << 8 | uint8_t(s[off + 1]));
}

uint32_t be32(const std::string& s, size_t off)
{
    return uint32_t(be16(s, off)) << 16 | be16(s, off + 2);
}

void need(const std::string& s, uint64_t end, const char* what)
{
    if (end > s.size())
        throw Reject(std::string("truncated: ") + what + " ends at byte " + std::to_string(end) +
                     " but the input has " + std::to_string(s.size()));
}

uint64_t pad128(uint64_t n)
{
    return (n + 127) & ~uint64_t(127);
}

uint16_t macBinaryCrc(const std::string& s)
{
    return CalculateCRC(0, s.data(), 124);
}

bool macBinaryTailZero(const std::string& s)
{
    for (size_t i = 99; i < 128; i++)
        if (s[i] != 0)
            return false;
    return true;
}

} // namespace

bool looksLikeMacBinary(const std::string& s, std::string& why)
{
    if (s.size() < 128)
        return why = "shorter than the 128 byte MacBinary header", false;
    if (s[0] != 0 || s[74] != 0 || s[82] != 0)
        return why = "bytes 0, 74 and 82 are not all zero", false;
    if (uint8_t(s[1]) < 1 || uint8_t(s[1]) > 63)
        return why = "the file name length is not 1 to 63", false;

    bool mbin = std::memcmp(&s[102], "mBIN", 4) == 0;
    bool declaresII = uint8_t(s[122]) == 129 || uint8_t(s[122]) == 130;
    if (be16(s, 124) == macBinaryCrc(s))
    {
        // byte 123 is the oldest reader that understands the file: II and III both need 129
        if (uint8_t(s[123]) > 130)
            throw Reject("MacBinary: the file needs a MacBinary reader of version " + std::to_string(uint8_t(s[123])));
        return true;
    }
    if (mbin || declaresII)
    {
        char msg[96];
        std::snprintf(msg, sizeof msg, "MacBinary header CRC error: stored 0x%04x, computed 0x%04x",
                      be16(s, 124), macBinaryCrc(s));
        throw Reject(msg);
    }
    // MacBinary I has no CRC and zero fill in bytes 99 to 127. Nothing else vouches for the header, so a file is
    // taken for MacBinary I only if what the specification fixes holds as well: fork lengths of at most 0x7FFFFF,
    // a file name without NUL or colon and zero fill after it, and a size of the header and the forks, each
    // padded to 128 bytes (the last one need not be, and without a resource fork the data fork need not be).
    if (!macBinaryTailZero(s))
        return why = "the header CRC does not match and bytes 99 to 127 are not zero", false;
    uint64_t dataLen = be32(s, 83);
    uint64_t rsrcLen = be32(s, 87);
    if (dataLen > 0x7FFFFF || rsrcLen > 0x7FFFFF)
        return why = "a fork is longer than 0x7FFFFF bytes", false;
    size_t nameLen = uint8_t(s[1]);
    for (size_t i = 2; i < 65; i++)
        if (i < 2 + nameLen ? (s[i] == 0 || s[i] == ':') : s[i] != 0)
            return why = "the file name has a NUL or a colon, or is not zero filled", false;
    uint64_t least = 128 + (rsrcLen ? pad128(dataLen) + rsrcLen : dataLen);
    if (s.size() < least)
        return why = "the file is shorter than the header and the forks", false;
    if (s.size() > 128 + pad128(dataLen) + pad128(rsrcLen))
        return why = "the file is longer than the header and the forks padded to 128 bytes (a transfer that pads more, XMODEM-1K "
                     "for one, has to be trimmed first)", false;
    return true;
}

Forks parseMacBinary(const std::string& s)
{
    uint64_t secondary = be16(s, 120);
    uint64_t dataLen = be32(s, 83);
    uint64_t rsrcLen = be32(s, 87);
    uint64_t dataStart = 128 + pad128(secondary);
    uint64_t rsrcStart = dataStart + pad128(dataLen);
    need(s, dataStart + dataLen, "the data fork");
    if (rsrcLen)  // the padding of a data fork that nothing follows need not be there
        need(s, rsrcStart + rsrcLen, "the resource fork");

    Forks f;
    f.data = s.substr(dataStart, dataLen);
    if (rsrcLen)
        f.rsrc = s.substr(rsrcStart, rsrcLen);
    f.hasFinder = true;
    // FInfo: type, creator, flags (high byte at 73, low at 101), location (v, h), folder
    std::memcpy(&f.finder[0], &s[65], 8);
    f.finder[8] = uint8_t(s[73]);
    f.finder[9] = uint8_t(s[101]);
    std::memcpy(&f.finder[10], &s[75], 6);
    // FXInfo: script (106) and extended flags (107), MacBinary III only
    if (std::memcmp(&s[102], "mBIN", 4) == 0)
    {
        f.finder[24] = uint8_t(s[106]);
        f.finder[25] = uint8_t(s[107]);
    }
    return f;
}

bool isAppleSingle(const std::string& s)
{
    return s.size() >= 4 && be32(s, 0) == 0x00051600;
}

bool isAppleDouble(const std::string& s)
{
    return s.size() >= 4 && be32(s, 0) == 0x00051607;
}

namespace {

Forks parseApple(const std::string& s, bool isDouble)
{
    const char* kind = isDouble ? "AppleDouble" : "AppleSingle";
    need(s, 26, "the header");
    uint32_t version = be32(s, 4);
    if (version != 0x00010000 && version != 0x00020000)
        throw Reject(std::string(kind) + ": unsupported version " + std::to_string(version));
    uint64_t entries = be16(s, 24);
    need(s, 26 + entries * 12, "the entry table");

    Forks f;
    bool seen[10] = {};
    for (uint64_t i = 0; i < entries; i++)
    {
        uint32_t id = be32(s, 26 + i * 12);
        uint64_t off = be32(s, 30 + i * 12);
        uint64_t len = be32(s, 34 + i * 12);
        if (id != 1 && id != 2 && id != 9)
            continue;
        if (seen[id])
            throw Reject(std::string(kind) + ": two entries with id " + std::to_string(id));
        seen[id] = true;
        need(s, off + len, id == 1 ? "the data fork" : id == 2 ? "the resource fork" : "the Finder info");
        if (id == 1 && isDouble)
            throw Reject("AppleDouble header with a data fork entry; that is an AppleSingle file");
        if (id == 1)
            f.data = s.substr(off, len);
        else if (id == 2)
            f.rsrc = s.substr(off, len);
        else
        {
            // 32 bytes (FInfo and FXInfo); version 1 writers stored the 16 byte FInfo alone, and Mac OS X
            // appends extended attributes after the first 32 bytes
            if (len != 16 && len < 32)
                throw Reject("the Finder info entry is " + std::to_string(len) + " bytes, not 16 or 32");
            std::memcpy(f.finder.data(), &s[off], len < 32 ? len : 32);
            f.hasFinder = true;
        }
    }
    return f;
}

} // namespace

Forks parseAppleSingle(const std::string& s)
{
    return parseApple(s, false);
}

Forks parseAppleDouble(const std::string& s)
{
    return parseApple(s, true);
}
