#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Writes CoreUITest.xcassets, the input of the CoreUI asset catalog test fixtures (compile with actool, see
# README). Every image is a solid square whose color tells which variant was chosen.
import json, os, struct, sys, zlib

def png(path, side, rgba):
    raw = b''.join(b'\0' + bytes(rgba) * side for _ in range(side))
    def chunk(kind, data):
        c = kind + data
        return struct.pack('>I', len(data)) + c + struct.pack('>I', zlib.crc32(c) & 0xffffffff)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', side, side, 8, 6, 0, 0, 0)) +
                chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))

def pdf(path, side, rgb):
    content = ('%.3f %.3f %.3f rg 0 0 %d %d re f' % (rgb[0], rgb[1], rgb[2], side, side)).encode()
    objects = [b'<< /Type /Catalog /Pages 2 0 R >>', b'<< /Type /Pages /Kids [3 0 R] /Count 1 >>',
               ('<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %d %d] /Contents 4 0 R >>' % (side, side)).encode(),
               b'<< /Length %d >>\nstream\n' % len(content) + content + b'\nendstream']
    out = bytearray(b'%PDF-1.4\n')
    offsets = []
    for i, body in enumerate(objects):
        offsets.append(len(out))
        out += b'%d 0 obj\n' % (i + 1) + body + b'\nendobj\n'
    xref = len(out)
    out += b'xref\n0 %d\n0000000000 65535 f \n' % (len(objects) + 1)
    for o in offsets:
        out += b'%010d 00000 n \n' % o
    out += b'trailer\n<< /Size %d /Root 1 0 R >>\nstartxref\n%d\n%%%%EOF\n' % (len(objects) + 1, xref)
    with open(path, 'wb') as f:
        f.write(out)

INFO = {'author': 'xcode', 'version': 1}
DARK = [{'appearance': 'luminosity', 'value': 'dark'}]

def write_json(path, obj):
    with open(os.path.join(path, 'Contents.json'), 'w') as f:
        json.dump(obj, f, indent=2)

def color_set(root, name, any_rgba, dark_rgba=None, space='srgb'):
    d = os.path.join(root, name + '.colorset'); os.makedirs(d)
    def entry(rgba, appearances=None):
        if space.startswith('gray'):
            components = {'white': '%.3f' % rgba[0], 'alpha': '%.3f' % rgba[3]}
        else:
            components = {'red': '%.3f' % rgba[0], 'green': '%.3f' % rgba[1], 'blue': '%.3f' % rgba[2],
                          'alpha': '%.3f' % rgba[3]}
        e = {'idiom': 'universal', 'color': {'color-space': space, 'components': components}}
        if appearances:
            e['appearances'] = appearances
        return e
    colors = [entry(any_rgba)]
    if dark_rgba:
        colors.append(entry(dark_rgba, DARK))
    write_json(d, {'info': INFO, 'colors': colors})

def image_set(root, name, variants, properties=None):
    # variants: list of (scale or None, dark, rgba or ('pdf', rgb), side in points)
    d = os.path.join(root, name + '.imageset'); os.makedirs(d)
    images = []
    for scale, dark, fill, side in variants:
        if isinstance(fill, tuple) and fill[0] == 'pdf':
            fname = '%s%s.pdf' % (name, '-dark' if dark else '')
            pdf(os.path.join(d, fname), side, fill[1])
            e = {'idiom': 'universal', 'filename': fname}
        else:
            fname = '%s%s@%dx.png' % (name, '-dark' if dark else '', scale)
            png(os.path.join(d, fname), side * scale, fill)
            e = {'idiom': 'universal', 'filename': fname, 'scale': '%dx' % scale}
        if dark:
            e['appearances'] = DARK
        images.append(e)
    obj = {'info': INFO, 'images': images}
    if properties:
        obj['properties'] = properties
    write_json(d, obj)

RED, GREEN, BLUE = (255, 0, 0, 255), (0, 255, 0, 255), (0, 0, 255, 255)
YELLOW, MAGENTA, CYAN = (255, 255, 0, 255), (255, 0, 255, 255), (0, 255, 255, 255)

def main(out):
    root = os.path.join(out, 'CoreUITest.xcassets'); os.makedirs(root)
    write_json(root, {'info': INFO})
    color_set(root, 'PairColor', (1, 0, 0, 1), (0, 0, 1, 1))
    color_set(root, 'PlainColor', (0, 0.5, 0, 0.75))
    color_set(root, 'GrayColor', (0.25, 0.25, 0.25, 1), space='gray-gamma-22')
    # 1x red, 2x green, 3x blue: the color says which scale was chosen
    image_set(root, 'Scales', [(1, False, RED, 4), (2, False, GREEN, 4), (3, False, BLUE, 4)])
    image_set(root, 'Mood', [(1, False, YELLOW, 4), (2, False, YELLOW, 4), (1, True, MAGENTA, 4), (2, True, MAGENTA, 4)])
    image_set(root, 'Vector', [(None, False, ('pdf', (0, 1, 1)), 10)],
              {'preserves-vector-representation': True})
    image_set(root, 'Mask', [(1, False, (0, 0, 0, 255), 6), (2, False, (0, 0, 0, 255), 6)],
              {'template-rendering-intent': 'template'})
    d = os.path.join(root, 'Blob.dataset'); os.makedirs(d)
    with open(os.path.join(d, 'blob.json'), 'w') as f:
        f.write('{"darling": "coreui"}\n')
    write_json(d, {'info': INFO, 'data': [{'idiom': 'universal', 'filename': 'blob.json',
                                          'universal-type-identifier': 'public.json'}]})
    # a data set that actool compresses; long and varied enough for several LZFSE blocks
    d = os.path.join(root, 'Packed.dataset'); os.makedirs(d)
    with open(os.path.join(d, 'packed.txt'), 'w') as f:
        f.write(''.join('line %d of %d\n' % (i, i * i % 9973) for i in range(6000)))
    write_json(d, {'info': INFO, 'properties': {'compression-type': 'lossless'},
                   'data': [{'idiom': 'universal', 'filename': 'packed.txt',
                             'universal-type-identifier': 'public.plain-text'}]})

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else '.')
