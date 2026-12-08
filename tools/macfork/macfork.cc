// SPDX-License-Identifier: GPL-3.0-only
// macfork INPUT OUTPUT: unpack a classic Mac OS file from a container into the form Darling's Resource
// Manager and File Manager read: OUTPUT is the data fork, and the resource fork and the Finder
// information are extended attributes of it.
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>

#include <fcntl.h>
#include <sys/xattr.h>
#include <unistd.h>

#include "container.h"

#ifndef __linux__
#error macfork writes Linux user extended attributes
#endif

// Darling's xattr syscalls store the Darwin attribute "com.apple.ResourceFork" as the Linux attribute
// "user.com.apple.ResourceFork" (xnu submodule, darling/src/libsystem_kernel/emulation/include/
// xnu_syscall/bsd/impl/xattr/xattr_utils.h:33,48), and the Carbon code reads exactly these Darwin names
// (src/frameworks/CoreServices/src/CarbonCore/ResourcesImpl.cpp:101,106 and FileManagerHFS.cpp:50-51).
static const char kResourceFork[] = "user.com.apple.ResourceFork";
static const char kFinderInfo[] = "user.com.apple.FinderInfo";

static std::string readFile(const std::string& path)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f)
        throw std::runtime_error(path + ": " + std::strerror(errno));
    std::string bytes;
    char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0)
        bytes.append(buf, n);
    bool failed = std::ferror(f);
    std::fclose(f);
    if (failed)
        throw std::runtime_error(path + ": read error");
    return bytes;
}

static bool exists(const std::string& path)
{
    return access(path.c_str(), F_OK) == 0;
}

static void split(const std::string& path, std::string& dir, std::string& base)
{
    size_t slash = path.rfind('/');
    dir = slash == std::string::npos ? "" : path.substr(0, slash + 1);
    base = slash == std::string::npos ? path : path.substr(slash + 1);
}

// An AppleDouble header is named ._name or %name and sits next to the data fork file `name`
static std::string appleDoubleDataPath(const std::string& header)
{
    std::string dir, base;
    split(header, dir, base);
    if (base.size() > 2 && base.compare(0, 2, "._") == 0)
        return dir + base.substr(2);
    if (base.size() > 1 && base[0] == '%')
        return dir + base.substr(1);
    throw Reject("an AppleDouble header has to be named ._name or %name so that the data fork file name is known");
}

static Forks load(const std::string& input)
{
    std::string bytes = readFile(input);
    std::string macBinaryWhy;

    if (isAppleDouble(bytes))
    {
        Forks f = parseAppleDouble(bytes);
        std::string dataPath = appleDoubleDataPath(input);
        if (!exists(dataPath))
            throw Reject("the data fork file " + dataPath + " of this AppleDouble header does not exist");
        f.data = readFile(dataPath);
        return f;
    }
    // An AppleDouble header ._name or %name beside INPUT makes INPUT its data fork, whatever its bytes look like (a document
    // can start like a MacBinary I header), unless INPUT is a container that validates on its own: macOS leaves ._name files
    // with Finder info and no resource fork beside downloads, and taking such a container for a data fork would drop its
    // resource fork without a word. Then the two disagree and the user decides.
    std::string dir, base, header;
    split(input, dir, base);
    std::string headerBytes;
    for (const char* prefix : {"._", "%"})
    {
        std::string candidate = dir + prefix + base;
        if (!exists(candidate))
            continue;
        std::string candidateBytes = readFile(candidate);
        if (!isAppleDouble(candidateBytes))
            continue;
        header = candidate;
        headerBytes = candidateBytes;
        break;
    }

    const char* kind = nullptr;
    Forks forks;
    if (isAppleSingle(bytes))
    {
        kind = "AppleSingle";
        forks = parseAppleSingle(bytes);
    }
    else if (looksLikeMacBinary(bytes, macBinaryWhy))
    {
        kind = "MacBinary";
        forks = parseMacBinary(bytes);
    }
    else if (looksLikeBinHex(bytes))
    {
        // a text that merely mentions BinHex is a data fork when it has a header; without one it is an error
        try
        {
            forks = parseBinHex(bytes);
            kind = "BinHex";
        }
        catch (const Reject&)
        {
            if (header.empty())
                throw;
        }
    }

    if (header.empty())
    {
        if (!kind)
            throw Reject("not a MacBinary, AppleSingle, AppleDouble or BinHex file (as MacBinary: " + macBinaryWhy + ")");
        return forks;
    }
    if (kind)
        throw Reject("this is a " + std::string(kind) + " file and " + header + " is an AppleDouble header beside it, so it is not clear "
                     "which one describes the file; move " + header + " away to unpack the " + kind + " file, or name " + header +
                     " as INPUT to take this file as its data fork");
    forks = parseAppleDouble(headerBytes);
    forks.data = bytes;
    std::printf("macfork: %s: data fork of the AppleDouble header %s\n", input.c_str(), header.c_str());
    return forks;
}

enum class RsrcMode { Auto, Xattr, Sidecar };

// A value the filesystem finds too big can go to a sidecar; no support for attributes at all cannot, since the Finder
// info is an attribute in every mode.
static std::string xattrError(const char* name, size_t size, const std::string& output, bool tooBig)
{
    std::string why = tooBig ? " (Linux allows up to 64 KiB, ext4 without ea_inode about 4 KiB, btrfs one node; --rsrc=sidecar writes "
                               "OUTPUT.rsrc instead)"
                             : " (the filesystem has to support user extended attributes, which macfork needs for the Finder info "
                               "in every mode)";
    return "cannot set " + std::string(name) + " (" + std::to_string(size) + " bytes) on " + output + ": " + std::strerror(errno) + why;
}

// the Finder info is always an attribute, so there is no sidecar to offer
static std::string finderInfoError(const std::string& output)
{
    return "cannot set " + std::string(kFinderInfo) + " on " + output + ": " + std::strerror(errno) +
           " (macfork stores the Finder info as a user extended attribute whatever --rsrc says, so the filesystem has to support them)";
}

static void writeAll(int fd, const std::string& bytes, const std::string& path)
{
    size_t done = 0;
    while (done < bytes.size())
    {
        ssize_t n = write(fd, bytes.data() + done, bytes.size() - done);
        if (n < 0)
            throw std::runtime_error("cannot write " + path + ": " + std::strerror(errno));
        done += size_t(n);
    }
}

// The resource fork as OUTPUT.rsrc, its raw bytes: the Resource Manager opens a data fork resource file
// (ResourcesImpl.cpp:70-98), and nothing limits its size.
static void writeSidecar(const std::string& rsrc, const std::string& path)
{
    int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
    if (fd < 0)
        throw std::runtime_error("cannot create " + path + ": " + std::strerror(errno));
    try
    {
        writeAll(fd, rsrc, path);
        int rc = close(fd);
        fd = -1;
        if (rc != 0)
            throw std::runtime_error("cannot close " + path + ": " + std::strerror(errno));
    }
    catch (...)
    {
        if (fd >= 0)
            close(fd);
        unlink(path.c_str()); // the file this run created
        throw;
    }
}

static void store(const Forks& f, const std::string& output, RsrcMode mode)
{
    int fd = open(output.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
    if (fd < 0)
        throw std::runtime_error("cannot create " + output + ": " + std::strerror(errno));
    std::string sidecar = output + ".rsrc";
    bool sidecarWritten = false;
    const char* used = "none (no resource fork)";
    try
    {
        writeAll(fd, f.data, output);
        // an empty resource fork is neither: the Resource Manager treats a zero-length one as an error
        if (!f.rsrc.empty())
        {
            bool xattr = mode != RsrcMode::Sidecar;
            if (xattr && fsetxattr(fd, kResourceFork, f.rsrc.data(), f.rsrc.size(), XATTR_CREATE) != 0)
            {
                // too big for the filesystem's attributes, which --rsrc=auto answers with a sidecar; no support at all stays an error
                bool tooBig = errno == E2BIG || errno == ENOSPC || errno == ERANGE;
                if (mode != RsrcMode::Auto || !tooBig)
                    throw std::runtime_error(xattrError(kResourceFork, f.rsrc.size(), output, tooBig));
                xattr = false;
            }
            if (!xattr)
            {
                writeSidecar(f.rsrc, sidecar);
                sidecarWritten = true;
            }
            used = xattr ? "xattr user.com.apple.ResourceFork" : "sidecar file";
        }
        if (f.hasFinder && fsetxattr(fd, kFinderInfo, f.finder.data(), f.finder.size(), XATTR_CREATE) != 0)
            throw std::runtime_error(finderInfoError(output));
        int rc = close(fd);
        fd = -1;
        if (rc != 0)
            throw std::runtime_error("cannot close " + output + ": " + std::strerror(errno));
    }
    catch (...)
    {
        if (fd >= 0)
            close(fd);
        unlink(output.c_str()); // the files this run created
        if (sidecarWritten)
            unlink(sidecar.c_str());
        throw;
    }
    std::printf("macfork: %s: resource fork stored as %s%s\n", output.c_str(), used, sidecarWritten ? (" " + sidecar).c_str() : "");
}

int main(int argc, char** argv)
{
    RsrcMode mode = RsrcMode::Auto;
    int first = 1;
    if (argc > 1 && std::strncmp(argv[1], "--rsrc=", 7) == 0)
    {
        std::string v = argv[1] + 7;
        if (v == "xattr")
            mode = RsrcMode::Xattr;
        else if (v == "sidecar")
            mode = RsrcMode::Sidecar;
        else if (v != "auto")
        {
            std::fprintf(stderr, "macfork: --rsrc takes xattr, sidecar or auto, not '%s'\n", v.c_str());
            return 2;
        }
        first = 2;
    }
    if (argc - first != 2)
    {
        std::fprintf(stderr,
                     "usage: macfork [--rsrc=xattr|sidecar|auto] INPUT OUTPUT\n"
                     "  INPUT   a MacBinary, AppleSingle, AppleDouble (._name or %%name, or the data fork file next to it)\n"
                     "          or BinHex 4.0 file. With a ._name or %%name AppleDouble header beside INPUT, INPUT is its data\n"
                     "          fork, whatever its bytes look like; unless INPUT is a container itself, which is an error: name\n"
                     "          the header as INPUT, or move it away.\n"
                     "  OUTPUT  the data fork file to create; it must not exist. Its extended attribute\n"
                     "          com.apple.FinderInfo (as Darling sees it) is set, whatever --rsrc says: the filesystem has to\n"
                     "          support user extended attributes.\n"
                     "  --rsrc  where the resource fork goes: the attribute com.apple.ResourceFork (xattr), the raw bytes in\n"
                     "          OUTPUT.rsrc, which the Resource Manager opens as a data fork resource file (sidecar), or the\n"
                     "          attribute unless the filesystem refuses its size (auto, the default). What was used is printed.\n");
        return 2;
    }
    try
    {
        store(load(argv[first]), argv[first + 1], mode);
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "macfork: %s: %s\n", argv[first], e.what());
        return 1;
    }
    return 0;
}
