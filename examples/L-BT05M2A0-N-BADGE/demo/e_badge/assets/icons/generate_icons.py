#!/usr/bin/env python3
"""Convert the checked-in v3 SVGs to lossless row-RLE RGB565+A8 assets for LVGL 8.
Requires system librsvg, Cairo and GObject; no Python packages or downloads.
Run on a little-endian host with Python 3. Generated C is used by normal builds.
"""
import argparse
import ctypes as c
import ctypes.util
from pathlib import Path
import sys
import struct

ROOT = Path(__file__).resolve().parent


class Rectangle(c.Structure):
    _fields_ = [(key, c.c_double) for key in ('x', 'y', 'width', 'height')]


class GError(c.Structure):
    _fields_ = [('domain', c.c_uint), ('code', c.c_int), ('message', c.c_char_p)]


def load(name, signatures):
    lib = c.CDLL(ctypes.util.find_library(name))
    for symbol, (restype, arguments) in signatures.items():
        method = getattr(lib, symbol)
        method.restype, method.argtypes = restype, arguments
    return lib


def render(path, size, preview):
    error = c.POINTER(GError)()
    handle = rsvg.rsvg_handle_new_from_file(str(path).encode(), c.byref(error))
    if not handle:
        message = error.contents.message.decode() if error else 'SVG load failed'
        if error:
            glib.g_error_free(error)
        raise RuntimeError(f'{path}: {message}')
    surface = cairo.cairo_image_surface_create(0, size, size)  # native ARGB32
    ctx = cairo.cairo_create(surface)
    try:
        viewport = Rectangle(0, 0, size, size)
        if not rsvg.rsvg_handle_render_document(handle, ctx, c.byref(viewport), c.byref(error)):
            message = error.contents.message.decode() if error else 'SVG render failed'
            if error:
                glib.g_error_free(error)
            raise RuntimeError(f'{path}: {message}')
        cairo.cairo_surface_flush(surface)
        if preview:
            preview.parent.mkdir(parents=True, exist_ok=True)
            if cairo.cairo_surface_write_to_png(surface, str(preview).encode()):
                raise RuntimeError('PNG export failed')
        stride = cairo.cairo_image_surface_get_stride(surface)
        raw = c.string_at(cairo.cairo_image_surface_get_data(surface), stride * size)
        packed = bytearray()
        for y in range(size):
            for x in range(size):
                b, g, r, a = raw[y*stride+x*4:y*stride+x*4+4]
                # Cairo stores premultiplied alpha, LVGL uses straight alpha.
                if a:
                    r, g, b = (min(255, (v*255+a//2)//a) for v in (r, g, b))
                rgb = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
                packed.extend((rgb & 255, rgb >> 8, a))
        return packed
    finally:
        cairo.cairo_destroy(ctx)
        cairo.cairo_surface_destroy(surface)
        gobject.g_object_unref(handle)


def encode_rle(pixels, width, height):
    """EBR1: header, absolute LE32 row offsets, (count, RGB565LE, alpha) runs."""
    rows = []
    stride = width * 3
    for y in range(height):
        row = pixels[y*stride:(y+1)*stride]
        packed = bytearray()
        x = 0
        while x < width:
            pixel = row[x*3:x*3+3]
            end = x+1
            while end < width and end-x < 255 and row[end*3:end*3+3] == pixel:
                end += 1
            packed.extend(bytes([end-x])+pixel)
            x = end
        # Verify the encoder against the exact original row, including alpha.
        restored = b''.join(packed[n+1:n+4]*packed[n] for n in range(0,len(packed),4))
        if restored != row:
            raise RuntimeError('RLE pixel roundtrip failed')
        rows.append(packed)
    offsets = [12+(height+1)*4]
    for row in rows:
        offsets.append(offsets[-1]+len(row))
    return (struct.pack('<4sHHI',b'EBR1',width,height,offsets[-1]) +
            struct.pack('<'+'I'*len(offsets),*offsets) + b''.join(rows))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--preview-dir', type=Path, help='optional PNG output outside source tree')
    args = parser.parse_args()
    if sys.byteorder != 'little':
        parser.error('converter expects Cairo little-endian BGRA memory')
    names = []
    raw_total = packed_total = 0
    for theme in ('day', 'night'):
        lines = ['/* Generated from user-provided v3 SVGs. See SOURCE.md. */',
                 '#include "e_badge_icons.h"', '',
                 '#if LV_COLOR_DEPTH != 16 || LV_COLOR_16_SWAP != 0',
                 '#error "v3 icon assets require native RGB565 with LV_COLOR_16_SWAP=0"',
                 '#endif', '']
        paths = sorted((ROOT/'svg'/theme/'apps').glob('*.svg'))
        paths += sorted((ROOT/'svg'/theme/'ui').glob('nav-*.svg'))
        paths += sorted(p for p in (ROOT/'svg'/theme/'ui').glob('*.svg') if not p.stem.startswith('nav-'))
        for path in paths:
            name = 'e_badge_icon_' + theme + '_' + path.stem.replace('-', '_')
            size = 144 if path.parent.name == 'apps' else 48
            if path.stem == 'friend-success':
                size = 64
            elif path.stem == 'music-disc' or path.stem.startswith('friend-'):
                size = 112
            preview = args.preview_dir/theme/(path.stem+'.png') if args.preview_dir else None
            original = render(path, size, preview)
            pixels = encode_rle(original, size, size)
            raw_total += len(original)
            packed_total += len(pixels)
            lines.append(f'static const uint8_t {name}_pixels[] = {{')
            for start in range(0, len(pixels), 24):
                lines.append('    '+','.join(f'0x{v:02x}' for v in pixels[start:start+24])+',')
            lines += ['};', f'static const lv_img_dsc_t {name} = {{',
                      f'    .header = {{.cf=LV_IMG_CF_RAW_ALPHA, .w={size}, .h={size}}},',
                      f'    .data_size=sizeof({name}_pixels), .data={name}_pixels,', '};', '']
            if theme == 'day':
                names.append(path.stem)
        theme_names = [p.stem for p in paths]
        if theme_names != names:
            raise RuntimeError('Day/night icon sets must have matching names and order')
        lines += ['const lv_img_dsc_t *const e_badge_icons_' + theme + '[E_BADGE_ICON_COUNT] = {']
        lines += ['    &e_badge_icon_' + theme + '_' + name.replace('-', '_') + ',' for name in names]
        lines += ['};', '']
        (ROOT/f'e_badge_icons_{theme}.c').write_text('\n'.join(lines))
        print(f'{theme}: {len(paths)} icons')
    ids = [name[3:] if name[:2].isdigit() else name for name in names]
    (ROOT/'e_badge_icons.h').write_text('#ifndef E_BADGE_ICONS_H\n#define E_BADGE_ICONS_H\n'
        '#include "lvgl.h"\n'
        'enum e_badge_icon_id\n{\n' +
        ''.join(f'    E_BADGE_ICON_{name.upper().replace("-", "_")},\n' for name in ids) +
        '    E_BADGE_ICON_COUNT\n};\n'
        'extern const lv_img_dsc_t *const e_badge_icons_day[E_BADGE_ICON_COUNT];\n'
        'extern const lv_img_dsc_t *const e_badge_icons_night[E_BADGE_ICON_COUNT];\n#endif\n')
    print(f'RGB565+A8 raw={raw_total}, row-RLE={packed_total}, saved={raw_total-packed_total} bytes')




if __name__ == '__main__':
    p = c.c_void_p
    e = c.POINTER(c.POINTER(GError))
    rsvg = load('rsvg-2', {'rsvg_handle_new_from_file': (p, [c.c_char_p, e]),
                          'rsvg_handle_render_document': (c.c_int, [p, p, c.POINTER(Rectangle), e])})
    cairo = load('cairo', {
        'cairo_image_surface_create': (p, [c.c_int, c.c_int, c.c_int]),
        'cairo_create': (p, [p]), 'cairo_destroy': (None, [p]),
        'cairo_surface_destroy': (None, [p]), 'cairo_surface_flush': (None, [p]),
        'cairo_image_surface_get_stride': (c.c_int, [p]),
        'cairo_image_surface_get_data': (p, [p]),
        'cairo_surface_write_to_png': (c.c_int, [p, c.c_char_p])})
    gobject = load('gobject-2.0', {'g_object_unref': (None, [p])})
    glib = load('glib-2.0', {'g_error_free': (None, [c.POINTER(GError)])})
    main()
