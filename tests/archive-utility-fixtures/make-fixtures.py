#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Writes the archives of tests/archive-utility.sh and tests/src/archive_utility_expander.m with Python's own zipfile,
# tarfile, gzip and bz2 modules (the formats are specified by the PKWARE APPNOTE, POSIX ustar, RFC 1952 and the
# bzip2 format): their contents are fixed, so that the tests know the layout expanding them has to give.
#
#   solo.zip         one file, hello.txt
#   multi.zip        two files, one.txt and two.txt (no folder around them)
#   folder.zip       one folder, Docs, with a file and a subfolder
#   mixed.zip        a folder, Docs, and a file next to it
#   tree.tar.gz      one folder, Tree, with two files
#   tree.tar.bz2     the same, bzip2 compressed
#   notes.txt.gz     one gzip-compressed file, notes.txt
#   macosx.zip       a file, Mac.txt, and its AppleDouble companion in __MACOSX, holding a resource fork
#   empty.zip        an archive with no entries
#   garbage.zip      not an archive
#
# Usage: make-fixtures.py <output-directory>
import bz2
import gzip
import io
import os
import struct
import sys
import tarfile
import zipfile

def zip_with(path, entries):
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        for name, data in entries:
            info = zipfile.ZipInfo(name, date_time=(2020, 1, 2, 3, 4, 6))
            info.external_attr = (0o755 if name.endswith('/') else 0o644) << 16
            if name.endswith('/'):
                info.external_attr |= 0x10
            z.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED)

def tar_with(path, mode, entries):
    with tarfile.open(path, mode) as t:
        for name, data in entries:
            info = tarfile.TarInfo(name)
            info.mtime = 1577934246
            if data is None:
                info.type = tarfile.DIRTYPE
                info.mode = 0o755
                t.addfile(info)
            else:
                info.size = len(data)
                info.mode = 0o644
                t.addfile(info, io.BytesIO(data))

def appledouble(resource_fork, finder_info):
    # AppleDouble, as the zip tools of macOS store them in __MACOSX: header, then entries 9 (Finder info) and 2
    # (resource fork), the layout of RFC 1740 appendix A
    entries = [(9, finder_info), (2, resource_fork)]
    header = struct.pack('>II16sH', 0x00051607, 0x00020000, b'Mac OS X        ', len(entries))
    offset = len(header) + 12 * len(entries)
    table, body = b'', b''
    for entry_id, data in entries:
        table += struct.pack('>III', entry_id, offset + len(body), len(data))
        body += data
    return header + table + body

def main(out):
    os.makedirs(out, exist_ok=True)
    zip_with(os.path.join(out, 'solo.zip'), [('hello.txt', b'Hello\n')])
    zip_with(os.path.join(out, 'multi.zip'), [('one.txt', b'one\n'), ('two.txt', b'two\n')])
    zip_with(os.path.join(out, 'folder.zip'), [('Docs/', b''), ('Docs/readme.txt', b'readme\n'), ('Docs/sub/', b''), ('Docs/sub/deep.txt', b'deep\n')])
    zip_with(os.path.join(out, 'mixed.zip'), [('Docs/', b''), ('Docs/a.txt', b'a\n'), ('loose.txt', b'loose\n')])
    tree = [('Tree/', None), ('Tree/x.txt', b'x\n'), ('Tree/y.txt', b'y\n')]
    tar_with(os.path.join(out, 'tree.tar.gz'), 'w:gz', tree)
    tar_with(os.path.join(out, 'tree.tar.bz2'), 'w:bz2', tree)
    with open(os.path.join(out, 'notes.txt.gz'), 'wb') as f:
        with gzip.GzipFile(filename='notes.txt', mode='wb', fileobj=f, mtime=1577934246) as g:
            g.write(b'notes\n')
    finder_info = b'TEXTttxt' + b'\0' * 24
    zip_with(os.path.join(out, 'macosx.zip'), [('Mac.txt', b'mac\n'), ('__MACOSX/', b''),
                                              ('__MACOSX/._Mac.txt', appledouble(b'R' * 300, finder_info))])
    zip_with(os.path.join(out, 'empty.zip'), [])
    with open(os.path.join(out, 'garbage.zip'), 'wb') as f:
        f.write(b'This is not an archive.\n' * 20)

if __name__ == '__main__':
    main(sys.argv[1])
