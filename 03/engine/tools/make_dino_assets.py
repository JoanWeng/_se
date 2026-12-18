#!/usr/bin/env python3
"""Generate the pixel-art textures and sounds used by the Dino Runner demo."""
import math
import os
import struct
import wave
import zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets")
TEX = os.path.join(ROOT, "textures")
SOUND = os.path.join(ROOT, "sounds")
os.makedirs(TEX, exist_ok=True)
os.makedirs(SOUND, exist_ok=True)


def write_png(name, width, height, pixel):
    rows = bytearray()
    for y in range(height):
        rows.append(0)
        for x in range(width):
            r, g, b, a = pixel(x, y)
            rows.extend((r, g, b, a))

    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data +
                struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff))

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(rows), 9))
    png += chunk(b"IEND", b"")
    with open(os.path.join(TEX, name), "wb") as f:
        f.write(png)
    print("wrote", os.path.join(TEX, name), width, "x", height)


def scaled_art(rows, palette, scale=4):
    h = len(rows)
    w = len(rows[0])
    for i, row in enumerate(rows):
        if len(row) != w:
            raise ValueError(f"row {i} has width {len(row)} expected {w}: {row!r}")
    out = []
    for row in rows:
        line = []
        for ch in row:
            line.extend([palette.get(ch, (0, 0, 0, 0))] * scale)
        for _ in range(scale):
            out.append(line[:])
    return w * scale, h * scale, out


def make_sheet(name, frames, palette, scale=4):
    built = [scaled_art(f, palette, scale) for f in frames]
    fw, fh = built[0][0], built[0][1]
    width = fw * len(built)
    height = fh

    def pixel(x, y):
        index = x // fw
        return built[index][2][y][x % fw]

    write_png(name, width, height, pixel)


DINO_PAL = {
    "D": (24, 38, 34, 255),
    "G": (86, 196, 106, 255),
    "L": (168, 232, 124, 255),
    "W": (250, 250, 250, 255),
    "K": (14, 18, 22, 255),
    "R": (236, 84, 84, 255),
    "Y": (245, 190, 84, 255),
}

IDLE = [
    "................",
    "................",
    "........DDDDDD..",
    ".......DGGGGGGD.",
    ".......DGWKGGGD.",
    ".......DGGGGGGD.",
    ".......DGGGGDD..",
    "...DDDDDGGGGD...",
    "..DGGGGGGGGGD...",
    ".DGGGGGGGGGGD...",
    ".DGGGGGGGGGD....",
    "..DGGGGGGGGD....",
    "...DGD..DGD.....",
    "...DGD..DGD.....",
    "...DDD..DDD.....",
    "................",
]

RUN1 = [
    "................",
    "................",
    "........DDDDDD..",
    ".......DGGGGGGD.",
    ".......DGWKGGGD.",
    ".......DGGGGGGD.",
    ".......DGGGGDD..",
    "...DDDDDGGGGD...",
    "..DGGGGGGGGGD...",
    ".DGGGGGGGGGGD...",
    ".DGGGGGGGGGD....",
    "..DGGGGGGGGD....",
    "...DGD...DGD....",
    "..DGD.....DGD...",
    "..DDD.....DDD...",
    "................",
]

RUN2 = [
    "................",
    "................",
    "........DDDDDD..",
    ".......DGGGGGGD.",
    ".......DGWKGGGD.",
    ".......DGGGGGGD.",
    ".......DGGGGDD..",
    "...DDDDDGGGGD...",
    "..DGGGGGGGGGD...",
    ".DGGGGGGGGGGD...",
    ".DGGGGGGGGGD....",
    "..DGGGGGGGGD....",
    "....DGD.DGD.....",
    "....DGD.DGD.....",
    "....DDD.DDD.....",
    "................",
]

DUCK = [
    "................",
    "................",
    "................",
    "................",
    "................",
    ".....DDDDDDD....",
    "...DDGGGGGGGDD..",
    "..DGGGGGGGGGGGD.",
    "..DGGWKGGGGGGGD.",
    "..DGGGGGGGGGGGD.",
    "...DGGGGGGGGD...",
    "....DGD..DGD....",
    "....DGD..DGD....",
    "....DDD..DDD....",
    "................",
    "................",
]

JUMP = [
    "................",
    "................",
    "........DDDDDD..",
    ".......DGGGGGGD.",
    ".......DGWKGGGD.",
    ".......DGGGGGGD.",
    ".......DGGGGDD..",
    "...DDDDDGGGGD...",
    "..DGGGGGGGGGD...",
    ".DGGGGGGGGGGD...",
    ".DGGGGGGGGGD....",
    "..DGGGGGGGGD....",
    "....DGD..DGD....",
    "....DDD..DDD....",
    "................",
    "................",
]

HIT = [
    "................",
    "................",
    "........DDDDDD..",
    ".......DGGGGGGD.",
    ".......DGRKGGGD.",
    ".......DGGGGGGD.",
    ".......DGGGGDD..",
    "...DDDDDGGGGD...",
    "..DGGGGGGGGGD...",
    ".DGGGGGGGGGGD...",
    ".DGGGGGGGGGD....",
    "..DGGGGGGGGD....",
    "..DGD....DGD....",
    "..DDD....DDD....",
    "................",
    "................",
]

make_sheet("dino_sheet.png", [IDLE, RUN1, RUN2, DUCK, JUMP, HIT], DINO_PAL)

CACTUS_PAL = {
    "D": (22, 48, 35, 255),
    "G": (64, 154, 81, 255),
    "L": (132, 212, 104, 255),
}

CACTUS_SMALL = [
    "....DDDD....",
    "...DGLGGD...",
    "...DGLGGD...",
    "...DGGGGD...",
    "DDDDGGGGD...",
    "DGGDGGGGDDD.",
    "DGGDGGGGDGD.",
    "DGLDGGGGDGD.",
    ".DDDGGGGDGD.",
    "...DGGGGDDD.",
    "...DGLGGD...",
    "...DGLGGD...",
    "...DGGGGD...",
    "...DGGGGD...",
    "...DDDDDD...",
    "...DDDDDD...",
]

CACTUS_LARGE = [
    "......DDDD......",
    ".....DGLGGD.....",
    ".....DGLGGD.....",
    ".....DGLGGD.....",
    ".....DGGGGD.....",
    "DDDD.DGGGGD.....",
    "DGGD.DGGGGD.....",
    "DGGD.DGGGGD.DDDD",
    "DGLD.DGGGGD.DGGD",
    "DGLD.DGGGGD.DGGD",
    ".DDD.DGGGGD.DGGD",
    ".....DGGGGDDDGD.",
    ".....DGGGGGGGGD.",
    ".....DGGGGD.DDD.",
    ".....DGLGGD.....",
    ".....DGLGGD.....",
    ".....DGLGGD.....",
    ".....DGLGGD.....",
    ".....DGLGGD.....",
    ".....DGLGGD.....",
    ".....DGLGGD.....",
    ".....DGGGGD.....",
    ".....DDDDDD.....",
    ".....DDDDDD.....",
]

make_sheet("cactus_small.png", [CACTUS_SMALL], CACTUS_PAL)
make_sheet("cactus_large.png", [CACTUS_LARGE], CACTUS_PAL)

BIRD_PAL = {
    "D": (42, 28, 70, 255),
    "B": (107, 79, 160, 255),
    "L": (182, 160, 224, 255),
    "W": (250, 250, 250, 255),
    "K": (14, 18, 22, 255),
    "Y": (240, 176, 64, 255),
}

BIRD_UP = [
    "....DDD.........",
    "...DBBBD........",
    "..DBBLBBD.......",
    ".DDDBBBBBD......",
    "DYYDBKBBBBBDD...",
    ".DDDBWBBBBBDD...",
    "...DBBBBBBBBD...",
    "....DDBBBBBD....",
    "......DDDDD.....",
    "................",
    "................",
    "................",
]

BIRD_DOWN = [
    "................",
    "................",
    "................",
    ".DDDBBBBBBD.....",
    "DYYDBKBBBBBDD...",
    ".DDDBWBBBBBBBD..",
    "...DBBBBBBBBD...",
    "...DBBBDDBBD....",
    "..DBBBD..DBBD...",
    ".DBBD.....DBD...",
    "................",
    "................",
]

make_sheet("bird_sheet.png", [BIRD_UP, BIRD_DOWN], BIRD_PAL)


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def background_pixel(x, y):
    stops = [
        (0.0, (25, 22, 60)),
        (0.32, (71, 42, 102)),
        (0.58, (176, 84, 112)),
        (0.76, (238, 143, 88)),
        (0.88, (250, 205, 134)),
        (1.0, (255, 231, 167)),
    ]
    t = y / 255.0
    color = stops[-1][1]
    for (t0, c0), (t1, c1) in zip(stops, stops[1:]):
        if t <= t1:
            color = lerp(c0, c1, (t - t0) / max(1e-6, t1 - t0))
            break

    if y < 150:
        h = (x * 73856093) ^ (y * 19349663)
        if h % 149 == 0:
            color = (255, 244, 214)
        elif h % 211 == 0:
            color = (210, 210, 255)

    sx, sy = 386, 172
    dist = math.hypot(x - sx, y - sy)
    if dist < 31:
        color = (255, 240, 184) if dist < 27 else (255, 214, 140)

    ridge1 = 209 + 12 * math.sin(x * 0.035 + 0.8) + 6 * math.sin(x * 0.081)
    if y >= ridge1:
        color = (89, 54, 100)
    ridge2 = 226 + 10 * math.sin(x * 0.055 + 2.1) + 5 * math.cos(x * 0.12)
    if y >= ridge2:
        color = (55, 36, 78)

    return (color[0], color[1], color[2], 255)


write_png("dino_bg.png", 512, 256, background_pixel)


def ground_pixel(x, y):
    if y < 5:
        c = (244, 209, 139)
    elif y < 8:
        c = (214, 164, 96)
    elif y < 10:
        c = (142, 96, 59)
    else:
        c = (115, 78, 51)
    h = (x * 92837111) ^ (y * 689287499)
    if y >= 10:
        if h % 37 == 0:
            c = (150, 106, 68)
        elif h % 53 == 0:
            c = (83, 56, 39)
    if y >= 40:
        c = (74, 50, 35)
    return (c[0], c[1], c[2], 255)


write_png("dino_ground.png", 512, 48, ground_pixel)


def write_wav(name, samples, rate=22050):
    path = os.path.join(SOUND, name)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(b"".join(struct.pack("<h", max(-32767, min(32767, int(s * 32767)))) for s in samples))
    print("wrote", path)


def fade_tail(samples, rate, tail=0.012):
    n = min(len(samples), int(rate * tail))
    for i in range(n):
        samples[len(samples) - n + i] *= i / n
    return samples


RATE = 22050
jump = []
n = int(RATE * 0.18)
for i in range(n):
    t = i / RATE
    f = 400 + 420 * (t / 0.18)
    env = 1.0 - i / n
    jump.append(0.35 * env * math.sin(2 * math.pi * f * t))
write_wav("jump.wav", fade_tail(jump, RATE))

point = []
n = int(RATE * 0.16)
for i in range(n):
    t = i / RATE
    f = 880 if t < 0.07 else 1320
    env = 1.0 - i / n
    point.append(0.28 * env * (math.sin(2 * math.pi * f * t) + 0.25 * math.sin(4 * math.pi * f * t)))
write_wav("point.wav", fade_tail(point, RATE))

hit = []
n = int(RATE * 0.34)
seed = 1234567
for i in range(n):
    t = i / RATE
    seed = (seed * 1103515245 + 12345) & 0x7fffffff
    noise = (seed / 0x7fffffff) * 2 - 1
    f = 220 * (1.0 - 0.7 * (t / 0.34))
    env = 1.0 - i / n
    hit.append(0.3 * env * (0.65 * math.sin(2 * math.pi * f * t) + 0.35 * noise))
write_wav("hit.wav", fade_tail(hit, RATE))
