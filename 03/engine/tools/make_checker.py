import os
import struct
import zlib

W = H = 128
CELL = 16

LIGHT = (235, 235, 240)
DARK = (55, 65, 90)

# 四角標記顏色,方便確認貼圖方向(上傳時有垂直翻轉)。
MARKERS = {
    (0, 0): (220, 70, 70),      # 左上:紅
    (1, 0): (80, 200, 110),     # 右上:綠
    (0, 1): (80, 130, 230),     # 左下:藍
    (1, 1): (235, 200, 70),     # 右下:黃
}

rows = []
for y in range(H):
    row = bytearray([0])  # filter type 0
    for x in range(W):
        corner_x = 0 if x < CELL else (1 if x >= W - CELL else None)
        corner_y = 0 if y < CELL else (1 if y >= H - CELL else None)
        if corner_x is not None and corner_y is not None:
            r, g, b = MARKERS[(corner_x, corner_y)]
            a = 255
        else:
            r, g, b = LIGHT if ((x // CELL) + (y // CELL)) % 2 == 0 else DARK
            a = 255
        row += bytes((r, g, b, a))
    rows.append(bytes(row))

raw = b"".join(rows)


def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(
        ">I", zlib.crc32(tag + data) & 0xFFFFFFFF
    )


png = b"\x89PNG\r\n\x1a\n"
png += chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0))
png += chunk(b"IDAT", zlib.compress(raw, 9))
png += chunk(b"IEND", b"")

out_path = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                        "..", "assets", "textures", "checker.png")
with open(out_path, "wb") as f:
    f.write(png)

print("wrote", os.path.normpath(out_path), len(png), "bytes")
