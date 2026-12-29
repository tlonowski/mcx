#!/usr/bin/env python3
"""Generate crisp 4-color AmigaOS 2.x/3.x .info icons for mcx and README.txt."""
import struct
import sys


def encode_planar(pixels: list[list[int]], w: int, h: int, depth: int = 2) -> bytes:
    """Encode 2D palette indices (0..3) into Amiga planar ImageData."""
    words_per_row = (w + 15) // 16
    planes = []
    for plane in range(depth):
        out = bytearray()
        bit_mask = 1 << plane
        for y in range(h):
            for word_idx in range(words_per_row):
                word = 0
                for bit in range(16):
                    x = word_idx * 16 + bit
                    if x < w and (pixels[y][x] & bit_mask):
                        word |= 1 << (15 - bit)
                out.extend(struct.pack(">H", word))
        planes.append(bytes(out))
    return b"".join(planes)


def draw_mcx_icon(pressed: bool, wb_badge: bool = False) -> list[list[int]]:
    # Palette: 0=bg(gray), 1=black, 2=white, 3=blue/accent
    w, h = 48, 42
    px = [[0 for _ in range(w)] for _ in range(h)]

    tl = 1 if pressed else 2
    br = 2 if pressed else 1

    # Outer rounded-ish 3D Workbench frame
    for x in range(1, w - 1):
        px[0][x] = tl
        px[h - 1][x] = br
    for y in range(1, h - 1):
        px[y][0] = tl
        px[y][w - 1] = br
    px[0][0] = 0
    px[0][w - 1] = 0
    px[h - 1][0] = 0
    px[h - 1][w - 1] = 0

    # Inner dark border
    for x in range(2, w - 2):
        px[2][x] = 1
        px[h - 3][x] = 1
    for y in range(2, h - 2):
        px[y][2] = 1
        px[y][w - 3] = 1

    # Top title bar (blue)
    for y in range(3, 10):
        for x in range(3, w - 3):
            px[y][x] = 3

    # Workbench window close gadget & "WB" badge
    if wb_badge:
        for y in range(4, 9):
            for x in range(4, 9):
                px[y][x] = 2
        px[6][6] = 1
        # "WB" on right side of title bar
        wb_glyphs = {
            'W': ["10001", "10001", "10101", "11011", "10001"],
            'B': ["1110", "1001", "1110", "1001", "1110"],
        }
        wx = 33
        for ch in "WB":
            g = wb_glyphs[ch]
            for gy, row in enumerate(g):
                for gx, c in enumerate(row):
                    if c == '1':
                        px[4 + gy][wx + gx] = 2
            wx += len(g[0]) + 1

    # "mcx" mini pixel lettering centered in title bar (y=4..8)
    glyphs = {
        'm': ["10101", "11111", "10101", "10101", "10101"],
        'c': ["0111", "1000", "1000", "1000", "0111"],
        'x': ["1001", "0110", "0110", "0110", "1001"],
    }
    ox = 11 if wb_badge else 16
    for ch in "mcx":
        g = glyphs[ch]
        for gy, row in enumerate(g):
            for gx, c in enumerate(row):
                if c == '1':
                    px[4 + gy][ox + gx] = 2
        ox += len(g[0]) + 2

    # Dual Norton/Midnight Commander panels (y=11..34)
    for panel_x in (4, 25):
        pw = 19
        # Blue panel interior
        for y in range(11, 34):
            for x in range(panel_x, panel_x + pw):
                px[y][x] = 3
        # White top/left border, black bottom/right
        for x in range(panel_x, panel_x + pw):
            px[11][x] = 2
            px[33][x] = 1
        for y in range(11, 34):
            px[y][panel_x] = 2
            px[y][panel_x + pw - 1] = 1

        # Crisp white/gray file rows
        row_lens = [10, 13, 8, 12, 11, 7]
        for idx, rlen in enumerate(row_lens):
            ry = 14 + idx * 3
            if panel_x == 4 and idx == 1:
                # Active cursor bar in left panel (white bar + black text)
                for y in range(ry - 1, ry + 2):
                    for x in range(panel_x + 2, panel_x + pw - 2):
                        px[y][x] = 2
                for x in range(panel_x + 3, panel_x + 3 + rlen):
                    px[ry][x] = 1
            else:
                for x in range(panel_x + 3, panel_x + 3 + rlen):
                    px[ry][x] = 2

    # Bottom F-key bar (y=36..38)
    for idx in range(5):
        bx = 4 + idx * 8
        for y in range(36, 39):
            for x in range(bx, bx + 7):
                px[y][x] = 3 if (idx % 2 == 0) else 1
        for x in range(bx + 1, bx + 6):
            px[37][x] = 2

    return px


def draw_doc_icon(pressed: bool) -> list[list[int]]:
    w, h = 36, 36
    px = [[0 for _ in range(w)] for _ in range(h)]
    # White paper with black outline and folded corner
    for y in range(2, h - 2):
        max_x = (w - 4) if y >= 10 else (w - 12 + (y - 2))
        for x in range(4, max_x):
            px[y][x] = 3 if pressed else 2
        px[y][4] = 1
        px[y][max_x] = 1
    for x in range(4, w - 12):
        px[2][x] = 1
    for x in range(4, w - 3):
        px[h - 2][x] = 1
    # Folded corner
    for y in range(2, 10):
        px[y][w - 12] = 1
    for x in range(w - 12, w - 4):
        px[10][x] = 1
    # Text lines
    for ry in (14, 18, 22, 26):
        for x in range(8, w - 9):
            px[ry][x] = 1
    return px


def write_icon(path: str, icon_type: int, normal_px: list[list[int]], sel_px: list[list[int]],
               default_tool: str = "", tool_types: list[str] | None = None):
    w = len(normal_px[0])
    h = len(normal_px)
    depth = 2
    tool_types = tool_types or []

    # GFLG_GADGIMAGE (0x0004) | GFLG_GADGHIMAGE (0x0002) = 0x0006
    gadget = struct.pack(
        ">IhhhhHHHIIIIIHI",
        0, 0, 0, w, h,
        0x0006, 0x0003, 1,
        1, 1, 0, 0, 0, 0, 0
    )
    has_tool = 1 if default_tool else 0
    has_tt = 1 if tool_types else 0
    disk_obj = struct.pack(">HH", 0xE310, 1) + gadget + struct.pack(
        ">BBIIiiIII",
        icon_type, 0, has_tool, has_tt,
        -0x80000000, -0x80000000,
        0, 0, 32768
    )

    img_hdr = struct.pack(">hhhhhIBBI", 0, 0, w, h, depth, 1, 3, 0, 0)
    img1_data = encode_planar(normal_px, w, h, depth)
    img2_data = encode_planar(sel_px, w, h, depth)

    data = bytearray(disk_obj)
    data.extend(img_hdr)
    data.extend(img1_data)
    data.extend(img_hdr)
    data.extend(img2_data)

    if default_tool:
        btool = default_tool.encode("ascii") + b"\x00"
        data.extend(struct.pack(">I", len(btool)))
        data.extend(btool)

    if tool_types:
        data.extend(struct.pack(">I", (len(tool_types) + 1) * 4))
        for tt in tool_types:
            btt = tt.encode("ascii") + b"\x00"
            data.extend(struct.pack(">I", len(btt)))
            data.extend(btt)

    with open(path, "wb") as f:
        f.write(data)


if __name__ == "__main__":
    write_icon(sys.argv[1], 3, draw_mcx_icon(False), draw_mcx_icon(True))
    write_icon(sys.argv[2], 4, draw_doc_icon(False), draw_doc_icon(True), "SYS:Utilities/MultiView")
    if len(sys.argv) > 3:
        write_icon(sys.argv[3], 4, draw_mcx_icon(False, wb_badge=True), draw_mcx_icon(True, wb_badge=True),
                   "mcx", ["WORKBENCH"])
