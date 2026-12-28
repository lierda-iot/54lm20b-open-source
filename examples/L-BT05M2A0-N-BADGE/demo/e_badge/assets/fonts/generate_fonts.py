#!/usr/bin/env python3
"""Generate the committed LVGL 8 CJK subsets with system FreeType (no pip/npm).

Uses only public FT_FaceRec/FT_GlyphSlotRec fields documented by FreeType:
https://freetype.org/freetype2/docs/reference/ft2-face_creation.html#ft_facerec
https://freetype.org/freetype2/docs/reference/ft2-glyph_retrieval.html#ft_glyphslotrec
Source OTF hashes and license are recorded in SOURCE.md and OFL.txt.
"""
import argparse
import ctypes as c
import ctypes.util
import hashlib
import re
from pathlib import Path


class Generic(c.Structure):
    _fields_ = [("data", c.c_void_p), ("finalizer", c.c_void_p)]


class Vector(c.Structure):
    _fields_ = [("x", c.c_long), ("y", c.c_long)]


class BBox(c.Structure):
    _fields_ = [(name, c.c_long) for name in ("x_min", "y_min", "x_max", "y_max")]


class Bitmap(c.Structure):
    _fields_ = [("rows", c.c_uint), ("width", c.c_uint), ("pitch", c.c_int),
                ("buffer", c.POINTER(c.c_ubyte)), ("num_grays", c.c_ushort),
                ("pixel_mode", c.c_ubyte), ("palette_mode", c.c_ubyte), ("palette", c.c_void_p)]


class Metrics(c.Structure):
    _fields_ = [(name, c.c_long) for name in ("width", "height", "hori_bearing_x", "hori_bearing_y",
                                            "hori_advance", "vert_bearing_x", "vert_bearing_y", "vert_advance")]


class GlyphSlot(c.Structure):
    _fields_ = [("library", c.c_void_p), ("face", c.c_void_p), ("next", c.c_void_p),
                ("glyph_index", c.c_uint), ("generic", Generic), ("metrics", Metrics),
                ("linear_hori_advance", c.c_long), ("linear_vert_advance", c.c_long),
                ("advance", Vector), ("format", c.c_uint32), ("bitmap", Bitmap),
                ("bitmap_left", c.c_int), ("bitmap_top", c.c_int)]


class Face(c.Structure):
    _fields_ = [("num_faces", c.c_long), ("face_index", c.c_long), ("face_flags", c.c_long),
                ("style_flags", c.c_long), ("num_glyphs", c.c_long), ("family_name", c.c_char_p),
                ("style_name", c.c_char_p), ("num_fixed_sizes", c.c_int), ("available_sizes", c.c_void_p),
                ("num_charmaps", c.c_int), ("charmaps", c.c_void_p), ("generic", Generic),
                ("bbox", BBox), ("units_per_em", c.c_ushort), ("ascender", c.c_short),
                ("descender", c.c_short), ("height", c.c_short), ("max_advance_width", c.c_short),
                ("max_advance_height", c.c_short), ("underline_position", c.c_short),
                ("underline_thickness", c.c_short), ("glyph", c.POINTER(GlyphSlot))]


def check(result):
    if result:
        raise RuntimeError(f"FreeType error {result}")


def generate(ft, library, font, size, text, name, output):
    face = c.POINTER(Face)()
    check(ft.FT_New_Face(library, str(font).encode(), 0, c.byref(face)))
    try:
        check(ft.FT_Set_Pixel_Sizes(face, 0, size))
        codepoints = sorted(set(map(ord, text)))
        data, descriptions, top, bottom = [], [], 0, 0
        for codepoint in codepoints:
            if not ft.FT_Get_Char_Index(face, codepoint):
                raise ValueError(f"Missing glyph U+{codepoint:04X}")
            check(ft.FT_Load_Char(face, codepoint, 4))  # FT_LOAD_RENDER, normal grayscale.
            glyph = face.contents.glyph.contents
            bitmap = glyph.bitmap
            assert bitmap.pixel_mode == 2 and bitmap.num_grays == 256
            assert 0 <= bitmap.width <= size * 2 and 0 <= bitmap.rows <= size * 2
            assert bitmap.pitch >= bitmap.width
            pixels = [min(15, (bitmap.buffer[y * bitmap.pitch + x] + 8) // 17)
                      for y in range(bitmap.rows) for x in range(bitmap.width)]
            index = len(data)
            if len(pixels) % 2:
                pixels.append(0)
            data.extend((pixels[i] << 4) | pixels[i + 1] for i in range(0, len(pixels), 2))
            descriptions.append((index, (glyph.advance.x + 2) // 4, bitmap.width, bitmap.rows,
                                 glyph.bitmap_left, glyph.bitmap_top - bitmap.rows))
            top = max(top, glyph.bitmap_top)
            bottom = min(bottom, glyph.bitmap_top - bitmap.rows)
        lines = ["/* Noto Sans CJK SC subset. License/source: OFL.txt, SOURCE.md. */",
                 '#include "lvgl.h"', "", "static const uint8_t glyph_bitmap[] = {"]
        for i in range(0, len(data), 16):
            lines.append("    " + ", ".join(f"0x{v:02x}" for v in data[i:i + 16]) + ",")
        lines += ["};", "", "static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {",
                  "    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},"]
        for codepoint, (index, advance, w, h, x, y) in zip(codepoints, descriptions):
            lines.append(f"    {{.bitmap_index = {index}, .adv_w = {advance}, .box_w = {w}, "
                         f".box_h = {h}, .ofs_x = {x}, .ofs_y = {y}}}, /* U+{codepoint:04X} */")
        lines += ["};", "", "static const uint16_t unicode_list[] = {",
                  "    " + ", ".join(str(cp - codepoints[0]) for cp in codepoints), "};",
                  "static const lv_font_fmt_txt_cmap_t cmaps[] = {{",
                  f"    .range_start = {codepoints[0]}, .range_length = {codepoints[-1] - codepoints[0] + 1},",
                  "    .glyph_id_start = 1, .unicode_list = unicode_list, .glyph_id_ofs_list = NULL,",
                  f"    .list_length = {len(codepoints)}, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY,",
                  "}};", "static lv_font_fmt_txt_glyph_cache_t cache;",
                  "static const lv_font_fmt_txt_dsc_t font_dsc = {",
                  "    .glyph_bitmap = glyph_bitmap, .glyph_dsc = glyph_dsc, .cmaps = cmaps,",
                  "    .kern_dsc = NULL, .kern_scale = 0, .cmap_num = 1, .bpp = 4,",
                  "    .kern_classes = 0, .bitmap_format = 0, .cache = &cache,", "};",
                  f"const lv_font_t {name} = {{",
                  "    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,",
                  "    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,",
                  f"    .line_height = {max(size, top - bottom)}, .base_line = {-bottom},",
                  "    .subpx = LV_FONT_SUBPX_NONE, .underline_position = -2, .underline_thickness = 1,",
                  "    .dsc = &font_dsc, .fallback = NULL, .user_data = NULL,", "};", ""]
        output.write_text("\n".join(lines))
        print(f"{output.name}: {len(codepoints)} glyphs, {len(data)} bitmap bytes")
    finally:
        check(ft.FT_Done_Face(face))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font-dir", required=True, type=Path)
    args = parser.parse_args()
    ft = c.CDLL(ctypes.util.find_library("freetype") or "libfreetype.so.6")
    pointer = c.POINTER(Face)
    for name, types in {"FT_Init_FreeType": [c.POINTER(c.c_void_p)],
                        "FT_New_Face": [c.c_void_p, c.c_char_p, c.c_long, c.POINTER(pointer)],
                        "FT_Set_Pixel_Sizes": [pointer, c.c_uint, c.c_uint],
                        "FT_Get_Char_Index": [pointer, c.c_ulong],
                        "FT_Load_Char": [pointer, c.c_ulong, c.c_int32],
                        "FT_Done_Face": [pointer], "FT_Done_FreeType": [c.c_void_p]}.items():
        getattr(ft, name).argtypes = types
        getattr(ft, name).restype = c.c_int
    library = c.c_void_p()
    check(ft.FT_Init_FreeType(c.byref(library)))
    try:
        font = args.font_dir.resolve() / "NotoSansCJKsc-Bold.otf"
        expected_hash = "b5f0d1a190a7f9b43c310a8850630af12553df32c4c050543f9059732d9b4c0a"
        if hashlib.sha256(font.read_bytes()).hexdigest() != expected_hash:
            raise ValueError(f"Source font hash mismatch: {font.name}")
        generate(ft, library, font, 22, "GNSS ·启动中搜星已定位信号丢失设备异常无数据NSEW0123456789°′″-",
                 "e_badge_font_gnss", Path(__file__).parent / "e_badge_font_gnss.c")
        generate(ft, library, font, 20, "XY+-0123456789°点击校准中已请放平保持静止传感器异常重试...",
                 "e_badge_font_gsensor", Path(__file__).parent / "e_badge_font_gsensor.c")
        generate(ft, library, font, 16, "正在唤醒电子吧唧...",
                 "e_badge_font_boot", Path(__file__).parent / "e_badge_font_boot.c")
        generate(ft, library, font, 32, "Lierda Ai",
                 "e_badge_font_logo", Path(__file__).parent / "e_badge_font_logo.c")
        generate(ft, library, font, 24, "相册录音设置探索更多音乐G-sensor GNSS AI Robot显示与亮度屏幕☀字号白天黑夜待开放充电池量压流阶段恒预完成暂停放故障锁定未启用空闲供补充0123456789ABCDEFUVS%-"
                 "碰一碰加好友正在搜索设备发现请再靠近一点连接中交换信息成功蓝牙异常重试"
                 "接收发送点击等待数据准备失败未就绪不可用已订阅",
                 "e_badge_font_menu", Path(__file__).parent / "e_badge_font_menu.c")
        source = Path(__file__).resolve().parents[2] / "src/e_badge_recorder.c"
        strings = re.findall(r'"(?:\\.|[^"\\])*"', source.read_text())
        recorder_text = " 0123456789:·-()？" + "".join(ch for text in strings for ch in text if ord(ch) > 127)
        generate(ft, library, font, 18, recorder_text,
                 "e_badge_font_recorder", Path(__file__).parent / "e_badge_font_recorder.c")
        source = Path(__file__).resolve().parents[2] / "src/e_badge_music.c"
        strings = re.findall(r'"(?:\\.|[^"\\])*"', source.read_text())
        music_text = " 0123456789:·-()%Always OnlineUSB" + "".join(ch for text in strings for ch in text if ord(ch) > 127)
        generate(ft, library, font, 18, music_text,
                 "e_badge_font_music", Path(__file__).parent / "e_badge_font_music.c")
        source = Path(__file__).resolve().parents[2] / "src/e_badge_album.c"
        strings = re.findall(r'"(?:\\.|[^"\\])*"', source.read_text())
        album_text = " 0123456789:/·-()PNG GIF USB" + "".join(ch for text in strings for ch in text if ord(ch) > 127)
        generate(ft, library, font, 18, album_text,
                 "e_badge_font_album", Path(__file__).parent / "e_badge_font_album.c")
    finally:
        check(ft.FT_Done_FreeType(library))


if __name__ == "__main__":
    main()
