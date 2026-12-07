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

static void setAttr(int fd, const char* name, const void* value, size_t size, const std::string& output)
{
    if (fsetxattr(fd, name, value, size, XATTR_CREATE) == 0)
        return;
    throw std::runtime_error("cannot set " + std::string(name) + " (" + std::to_string(size) + " bytes) on " + output + ": " +
                             std::strerror(errno) +
                             " (the filesystem has to support user extended attributes of this size; Linux allows up to 64 KiB, ext4 "
                             "without ea_inode about 4 KiB)");
}

static void store(const Forks& f, const std::string& output)
{
    int fd = open(output.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
    if (fd < 0)
        throw std::runtime_error("cannot create " + output + ": " + std::strerror(errno));
    try
    {
        size_t done = 0;
        while (done < f.data.size())
        {
            ssize_t n = write(fd, f.data.data() + done, f.data.size() - done);
            if (n < 0)
                throw std::runtime_error("cannot write " + output + ": " + std::strerror(errno));
            done += size_t(n);
        }
        // an empty resource fork is no attribute: the Resource Manager treats a zero-length one as an error
        if (!f.rsrc.empty())
            setAttr(fd, kResourceFork, f.rsrc.data(), f.rsrc.size(), output);
        if (f.hasFinder)
            setAttr(fd, kFinderInfo, f.finder.data(), f.finder.size(), output);
    }
    catch (...)
    {
        close(fd);
        unlink(output.c_str()); // the file this run created
        throw;
    }
    if (close(fd) != 0)
        throw std::runtime_error("cannot close " + output + ": " + std::strerror(errno));
}

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        std::fprintf(stderr,
                     "usage: macfork INPUT OUTPUT\n"
                     "  INPUT   a MacBinary, AppleSingle, AppleDouble (._name or %%name, or the data fork file next to it)\n"
                     "          or BinHex 4.0 file. With a ._name or %%name AppleDouble header beside INPUT, INPUT is its data\n"
                     "          fork, whatever its bytes look like; unless INPUT is a container itself, which is an error: name\n"
                     "          the header as INPUT, or move it away.\n"
                     "  OUTPUT  the data fork file to create; it must not exist. Its extended attributes\n"
                     "          com.apple.ResourceFork and com.apple.FinderInfo (as Darling sees them) are set.\n");
        return 2;
    }
    try
    {
        store(load(argv[1]), argv[2]);
    }
    catch (const std::exception& e)
    {
        std::fprintf(stderr, "macfork: %s: %s\n", argv[1], e.what());
        return 1;
    }
    return 0;
}
