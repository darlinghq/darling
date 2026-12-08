#include "ResourceFile.h"
#include "BinaryIO.h"
#include "CRC16.h"

#include <boost/filesystem.hpp>
#include "boost/filesystem/fstream.hpp"
#include <sstream>
#include <iostream>

#ifdef __APPLE__
#include <sys/xattr.h>
#endif
#ifndef DARLING
extern "C" {
#include "hfs.h"
}
#endif

namespace fs = boost::filesystem;

static void writeMacBinary(std::ostream& out, std::string filename,
                           ResType type, ResType creator,
                           const Resources& rsrc, const std::string& data)
{

    std::ostringstream resstream;
    rsrc.writeFork(resstream);

    const std::string& rsrcBytes = resstream.str();


    std::ostringstream header;
    byte(header, 0);
    byte(header, filename.size());
    header << filename;
    while((int)header.tellp() < 65)
        byte(header,0);
    ostype(header, type);
    ostype(header, creator);
    byte(header, 0); // flags
    byte(header, 0);
    word(header, 0);  // position.v
    word(header, 0); // position.h
    word(header, 0); // folder id
    byte(header, 0); // protected flag
    byte(header, 0);
    longword(header, (int)data.size());
    longword(header, (int)rsrcBytes.size());
    longword(header, 0); // creation date
    longword(header, 0); // modification date
    while((int)header.tellp() < 124)
        byte(header,0);
    std::string headerData = header.str();
    out << headerData;
    word(out, CalculateCRC(0, &headerData[0], headerData.size()));
    word(out, 0);
    out << data;
    while((int)out.tellp() % 128)
        byte(out,0);
    rsrc.writeFork(out);
    while((int)out.tellp() % 128)
        byte(out,0);
}

bool ResourceFile::read(std::string path, Format f)
{
    if(!assign(path, f))
        return false;
    return read();
}

bool ResourceFile::write(std::string path, Format f)
{
    if(!assign(path, f))
        return false;
    return write();
}

static bool CheckAppleDouble(fs::path path, std::string prefix)
{
    fs::path adPath = path.parent_path() / (prefix  + path.filename().string());
    fs::ifstream in(adPath);
    if(in)
    {
        int magic1 = longword(in);

        if(in && magic1 == 0x00051607)
        {
            int magic2 = longword(in);
            if(in && magic2 == 0x00020000)
                return true;
        }
    }
    return false;
}

bool ResourceFile::assign(std::string pathstring, ResourceFile::Format f)
{
    this->pathstring = pathstring;
    fs::path path(pathstring);

    this->filename = path.stem().string();
    fs::path rsrcPath = path.parent_path() / ".rsrc" / path.filename();
    fs::path finfPath = path.parent_path() / ".finf" / path.filename();

    format = f;
    if(format == Format::autodetect)
    {
        if(path.extension() == ".bin")
            format = Format::macbin;
        else if(path.extension() == ".as")
            format = Format::applesingle;
        else if(path.extension() == ".dsk")
            format = Format::diskimage;
        else if(path.filename().string().substr(0,2) == "._")
        {
            path = path.parent_path() / path.filename().string().substr(2);
            format = Format::underscore_appledouble;
            this->pathstring = path.string();
        }
        else if(path.filename().string()[0] == '%')
        {
            path = path.parent_path() / path.filename().string().substr(1);
            format = Format::percent_appledouble;
            this->pathstring = path.string();
        }
        //else if(fs::exists(rsrcPath))
        //    format = Format::basilisk;
    }
    if(format == Format::autodetect)
    {
        if(CheckAppleDouble(path, "._"))
            format = Format::underscore_appledouble;
        if(CheckAppleDouble(path, "%"))
            format = Format::percent_appledouble;
    }
    if(format == Format::autodetect)
    {
        fs::ifstream in(path);
        if(in)
        {
            int magic1 = longword(in);
            if(in && magic1 == 0x00051600)
            {
                int magic2 = longword(in);
                if(in && magic2 == 0x00020000)
                    format = Format::applesingle;
            }
        }
    }
    if(format == Format::autodetect)
    {
#ifdef __APPLE__
        format = Format::real;
#else
        format = Format::basilisk;
#endif
    }
//    std::cout << "assigned: " << pathstring << " format " << (int)format << "\n";
    return true;
}

bool ResourceFile::read(std::istream& in, Format f)
{
    switch(f)
    {
        case Format::applesingle:
            {
                if(longword(in) != 0x00051600)
                    return false;
                if(longword(in) != 0x00020000)
                    return false;
                in.seekg(24);
                int n = word(in);
                for(int i = 0; i < n; i++)
                {
                    in.seekg(26 + i * 12);
                    int what = longword(in);
                    int off = longword(in);
                    int len = longword(in);
                    in.seekg(off);
                    switch(what)
                    {
                        case 1:
                            {
                                std::vector<char> buf(len);
                                in.read(buf.data(), len);
                                data = std::string(buf.begin(), buf.end());
                            }
                            break;
                        case 2:
                            resources = Resources(in);
                            break;
                        case 9:
                            type = ostype(in);
                            creator = ostype(in);
                            break;
                    }
                }
            }
            break;
        case Format::macbin:
            {
                if(byte(in) != 0)
                    return false;
                if(byte(in) > 63)
                    return false;
                in.seekg(65);
                type = ostype(in);
                creator = ostype(in);
                in.seekg(83);
                int datasize = longword(in);
                //int rsrcsize = longword(in);

                in.seekg(0);
                char header[124];
                in.read(header, 124);
                unsigned short crc = CalculateCRC(0,header,124);
                if(word(in) != crc)
                    return false;
                in.seekg(128);
                std::vector<char> buf(datasize);
                in.read(buf.data(), datasize);
                data = std::string(buf.begin(), buf.end());
                datasize = ((int)datasize + 0x7F) & ~0x7F;
                in.seekg(128 + datasize);
                resources = Resources(in);
            }
            break;
        default:
            return false;
    }
    return true;
}

bool ResourceFile::read()
{
    fs::path path(pathstring);

    type = creator = 0x3F3F3F3F;

    if(isSingleFork(format))
    {
        fs::ifstream in(path);
        return read(in, format);
    }

    switch(format)
    {
        case Format::basilisk:
            {
                fs::ifstream dataIn(path);
                if(!dataIn)
                    return false;
                data = std::string(std::istreambuf_iterator<char>(dataIn),
                                   std::istreambuf_iterator<char>());

                fs::ifstream rsrcIn(path.parent_path() / ".rsrc" / path.filename());
                if(rsrcIn)
                    resources = Resources(rsrcIn);
                fs::ifstream finfIn(path.parent_path() / ".finf" / path.filename());
                if(finfIn)
                {
                    type = ostype(finfIn);
                    creator = ostype(finfIn);
                }
            }
            break;
#ifdef __APPLE__
        case Format::real:
            {
                fs::ifstream dataIn(path);
                if(!dataIn)
                    return false;
                data = std::string(std::istreambuf_iterator<char>(dataIn),
                                   std::istreambuf_iterator<char>());
                fs::ifstream rsrcIn(path / "..namedfork" / "rsrc");
                if(rsrcIn)
                    resources = Resources(rsrcIn);

                char finf[32];
                int n = getxattr(path.c_str(), XATTR_FINDERINFO_NAME,
                        finf, 32, 0, 0);
                if(n > 0)
                {
                    std::istringstream finfIn(std::string(finf, finf+n));
                    type = ostype(finfIn);
                    creator = ostype(finfIn);
                }
            }
            break;
#endif

        case Format::underscore_appledouble:
        case Format::percent_appledouble:
            {
                fs::ifstream dataIn(path);
                data = std::string(std::istreambuf_iterator<char>(dataIn),
                                   std::istreambuf_iterator<char>());

                std::string prefix = format == Format::underscore_appledouble ?
                                        "._" : "%";

                fs::path adPath = path.parent_path() / (prefix  + path.filename().string());
                fs::ifstream in(adPath);
                if(longword(in) != 0x00051607)
                    return false;
                if(longword(in) != 0x00020000)
                    return false;
                in.seekg(24);
                int n = word(in);
                for(int i = 0; i < n; i++)
                {
                    in.seekg(26 + i * 12);
                    int what = longword(in);
                    int off = longword(in);
                    //int len = longword(in);
                    in.seekg(off);
                    switch(what)
                    {
                        case 2:
                            resources = Resources(in);
                            break;
                        case 9:
                            type = ostype(in);
                            creator = ostype(in);
                            break;
                    }
                }
            }
            break;
        default:
            return false;
    }
    return true;
}

bool ResourceFile::write(std::ostream& out, Format f)
{
    switch(f)
    {
        case Format::macbin:
            {
                writeMacBinary(out, filename, type, creator, resources, data);
            }
            break;
        case Format::applesingle:
            {
                longword(out, 0x00051600);
                longword(out, 0x00020000);
                for(int i = 0; i < 16; i++)
                    byte(out, 0);
                word(out, 3);
                std::streampos entries = out.tellp();
                for(int i = 0; i < 3*3; i++)
                    longword(out, 0);
                std::streampos dataStart = out.tellp();
                out << data;
                std::streampos rsrcStart = out.tellp();
                resources.writeFork(out);
                std::streampos finfStart = out.tellp();
                ostype(out, type);
                ostype(out, creator);
                for(int i = 8; i < 32; i++)
                    byte(out, 0);
                out.seekp(entries);
                longword(out, 1);
                longword(out, dataStart);
                longword(out, rsrcStart - dataStart);
                longword(out, 2);
                longword(out, rsrcStart);
                longword(out, finfStart - rsrcStart);
                longword(out, 9);
                longword(out, finfStart);
                longword(out, 32);
            }
            break;
        default:
            return false;
    }
    return true;
}

bool ResourceFile::write()
{
    fs::path path(pathstring);

    if(isSingleFork(format))
    {
        fs::ofstream out(path);
        return write(out, format);
    }

    switch(format)
    {
        case Format::basilisk:
            {
                fs::create_directory(path.parent_path() / ".rsrc");
                fs::create_directory(path.parent_path() / ".finf");

                fs::ofstream dataOut(path);
                fs::ofstream rsrcOut(path.parent_path() / ".rsrc" / path.filename());
                fs::ofstream finfOut(path.parent_path() / ".finf" / path.filename());

                dataOut << data;
                resources.writeFork(rsrcOut);

                ostype(finfOut, type);
                ostype(finfOut, creator);
                for(int i = 8; i < 32; i++)
                    byte(finfOut, 0);
            }
            break;
#ifdef __APPLE__
        case Format::real:
            {
                fs::ofstream dataOut(path);
                fs::ofstream rsrcOut(path / "..namedfork" / "rsrc");
                std::ostringstream finfOut;

                dataOut << data;
                resources.writeFork(rsrcOut);

                ostype(finfOut, type);
                ostype(finfOut, creator);
                for(int i = 8; i < 32; i++)
                    byte(finfOut, 0);
                setxattr(path.c_str(), XATTR_FINDERINFO_NAME,
                        finfOut.str().data(), 32, 0, 0);
            }
            break;
#endif

        case Format::underscore_appledouble:
        case Format::percent_appledouble:
            {
                fs::ofstream dataOut(path);

                dataOut << data;

                std::string prefix = format == Format::underscore_appledouble ?
                                        "._" : "%";

                fs::path adPath = path.parent_path() / (prefix  + path.filename().string());

                fs::ofstream out(adPath);

                longword(out, 0x00051607);
                longword(out, 0x00020000);

                for(int i = 0; i < 16; i++)
                    byte(out, 0);
                word(out, 2);
                std::streampos entries = out.tellp();
                for(int i = 0; i < 2*3; i++)
                    longword(out, 0);
                std::streampos rsrcStart = out.tellp();
                resources.writeFork(out);
                std::streampos finfStart = out.tellp();
                ostype(out, type);
                ostype(out, creator);
                for(int i = 8; i < 32; i++)
                    byte(out, 0);
                out.seekp(entries);
                longword(out, 2);
                longword(out, rsrcStart);
                longword(out, finfStart - rsrcStart);
                longword(out, 9);
                longword(out, finfStart);
                longword(out, 32);
            }
            break;
#ifndef DARLING
        case Format::diskimage:
            {
                std::ostringstream rsrcOut;
                resources.writeFork(rsrcOut);
                std::string rsrc = rsrcOut.str();
                int size = rsrc.size();

                size += 20 * 1024;
                size += 800*1024 - size % (800*1024);

                fs::ofstream(path, std::ios::binary | std::ios::trunc).seekp(size-1).put(0);

                hfs_format(pathstring.c_str(), 0, 0, path.stem().string().substr(0,27).c_str(), 0, NULL);
                hfsvol *vol = hfs_mount(pathstring.c_str(), 0, HFS_MODE_RDWR);
                if(!vol)
                    return false;
                //hfs_setvol(vol, )
                hfsfile *file = hfs_create(vol, (path.stem().string().substr(0,31)).c_str(),
                                           ((std::string)type).c_str(), ((std::string)creator).c_str());
                hfs_setfork(file, 0);
                hfs_write(file, data.data(), data.size());
                hfs_setfork(file, 1);
                hfs_write(file, rsrc.data(), rsrc.size());

                hfs_close(file);
                hfs_umount(vol);

            }
            break;
#endif
        default:
            return false;
    }
    return true;
}

bool ResourceFile::hasPlainDataFork(ResourceFile::Format f)
{
    switch(f)
    {
#ifdef __APPLE__
        case Format::real:
#endif
        case Format::basilisk:
        case Format::underscore_appledouble:
        case Format::percent_appledouble:
            return true;
        default:
            return false;
    }
}

bool ResourceFile::hasPlainDataFork()
{
    return hasPlainDataFork(format);
}

bool ResourceFile::isSingleFork(Format f)
{
    switch(f)
    {
        case Format::macbin:
        case Format::applesingle:
            return true;
        default:
            return false;
    }
}
