#!/usr/bin/env python3
"""Claude Ctrl's fonts, as LVGL 9 C files (4 bpp, no compression, no kerning).

WOODWERD Digital: Inter at weight 500 and nothing heavier, JetBrains Mono for keys and numbers,
at the Cheap Yellow Display sizes 10, 16 and 26 px. Flow Ctrl's own fonts (font_inter_*sb.c) are
semibold and stay as they are.

Needs Pillow. Usage, from the repo root:
  python3 tools/make_fonts.py <Inter variable .ttf> <JetBrains Mono .ttf/.woff2>
"""
import sys, os
from PIL import Image, ImageDraw, ImageFont

CHARS = [chr(c) for c in range(0x20, 0x7F)] + ["·"]      # ASCII and the middle dot
OUT = os.path.join(os.path.dirname(__file__), "..", "src", "assets")


def load(path, size, weight=None):
    f = ImageFont.truetype(path, size)
    if weight is not None:
        try:
            axes = f.get_variation_axes()
            vals = []
            for a in axes:
                name = a["name"].decode() if isinstance(a["name"], bytes) else a["name"]
                if "eight" in name: vals.append(weight)
                elif "ptical" in name: vals.append(min(max(size, a["minimum"]), a["maximum"]))
                else: vals.append(a["default"])
            f.set_variation_by_axes(vals)
        except Exception:
            pass                                               # a static file: use it as it is
    return f


def glyph(font, ch, size):
    pad = size * 2
    im = Image.new("L", (pad * 3, pad * 3), 0)
    ImageDraw.Draw(im).text((pad, pad * 2), ch, font=font, fill=255, anchor="ls")
    adv = int(round(font.getlength(ch) * 16))
    box = im.getbbox()
    if not box:
        return dict(adv=adv, w=0, h=0, ox=0, oy=0, data=b"")
    x0, y0, x1, y1 = box
    px = [min(15, (v + 8) // 17) for v in im.crop(box).tobytes()]
    if len(px) % 2: px.append(0)
    data = bytes((px[i] << 4) | px[i + 1] for i in range(0, len(px), 2))
    return dict(adv=adv, w=x1 - x0, h=y1 - y0, ox=x0 - pad, oy=pad * 2 - y1, data=data)


def write(name, path, size, weight, src_note):
    font = load(path, size, weight)
    gl = [glyph(font, c, size) for c in CHARS]
    base = max(0, max(-g["oy"] for g in gl if g["h"]))
    top = max(g["oy"] + g["h"] for g in gl if g["h"])
    L = []
    L.append("/* %s, %d px, 4 bpp. Made by tools/make_fonts.py from %s. Do not edit by hand. */" % (name, size, src_note))
    L.append('#include "lvgl.h"\n')
    L.append("static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {")
    idx = 0
    for c, g in zip(CHARS, gl):
        g["idx"] = idx
        idx += len(g["data"])
        if g["data"]:
            L.append("    /* U+%04X */ %s," % (ord(c), ", ".join("0x%02x" % b for b in g["data"])))
    L.append("};\n")
    L.append("static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {")
    L.append("    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},")
    for g in gl:
        L.append("    {.bitmap_index = %d, .adv_w = %d, .box_w = %d, .box_h = %d, .ofs_x = %d, .ofs_y = %d},"
                 % (g["idx"], g["adv"], g["w"], g["h"], g["ox"], g["oy"]))
    L.append("};\n")
    L.append("static const lv_font_fmt_txt_cmap_t cmaps[] = {")
    L.append("    {.range_start = 32, .range_length = 95, .glyph_id_start = 1, .unicode_list = NULL,")
    L.append("     .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY},")
    L.append("    {.range_start = 183, .range_length = 1, .glyph_id_start = 96, .unicode_list = NULL,")
    L.append("     .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY},")
    L.append("};\n")
    L.append("static const lv_font_fmt_txt_dsc_t font_dsc = {")
    L.append("    .glyph_bitmap = glyph_bitmap, .glyph_dsc = glyph_dsc, .cmaps = cmaps, .kern_dsc = NULL,")
    L.append("    .kern_scale = 0, .cmap_num = 2, .bpp = 4, .kern_classes = 0, .bitmap_format = 0,")
    L.append("};\n")
    L.append("const lv_font_t %s = {" % name)
    L.append("    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,")
    L.append("    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,")
    L.append("    .line_height = %d, .base_line = %d," % (top + base, base))
    L.append("    .subpx = LV_FONT_SUBPX_NONE, .underline_position = -1, .underline_thickness = 1,")
    L.append("    .dsc = &font_dsc, .fallback = NULL, .user_data = NULL,")
    L.append("};")
    with open(os.path.join(OUT, name + ".c"), "w") as f:
        f.write("\n".join(L) + "\n")
    print("wrote %s.c  line %d  base %d  %d bytes" % (name, top + base, base, idx))


if __name__ == "__main__":
    inter, mono = sys.argv[1], sys.argv[2]
    for s in (10, 16, 26):
        write("font_inter_%dm" % s, inter, s, 500, "Inter (weight 500), SIL OFL")
    for s in (10, 16):
        write("font_jbm_%d" % s, mono, s, None, "JetBrains Mono Medium, SIL OFL")
