"""Make visual audit contact sheets from run-vga-matrix.sh pin captures."""

import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


WIDTH, HEIGHT = 640, 480
LINE, TOTAL = 800, 800 * 525
OBJECTS = ("Face-on torus", "Projected cube", "Edge-on torus")
VIEWS = ("Lit", "Normal", "Depth", "Silhouette")
COLOR = bytes(
    sum((((pins >> bit) & 1) * 2 + ((pins >> (bit + 4)) & 1)) << (4 - 2 * bit)
        for bit in range(3))
    for pins in range(256)
)
PALETTE = [((code >> shift) & 3) * 85 for code in range(64) for shift in (4, 2, 0)]


def read_frame(path):
    raw = path.read_bytes()
    if len(raw) != TOTAL:
        raise ValueError(f"Expected {TOTAL} samples in {path}, received {len(raw)}")
    visible = b"".join(raw[y * LINE:y * LINE + WIDTH] for y in range(HEIGHT))
    return visible.translate(COLOR)


def draw_sheet(title, frames, path, width=192):
    height, gap = width * HEIGHT // WIDTH, 14
    stride_x, stride_y = width + gap, height + 39
    rows = (len(frames) + 3) // 4
    canvas = Image.new("RGB", (gap + 4 * stride_x, 56 + rows * stride_y), "#101722")
    draw = ImageDraw.Draw(canvas)
    draw.text((gap, 12), title, font=ImageFont.load_default(size=22), fill="#f1f5fb")
    label_font = ImageFont.load_default(size=13)
    for i, (label, pixels) in enumerate(frames):
        x, y = gap + (i % 4) * stride_x, 51 + (i // 4) * stride_y
        image = Image.frombytes("P", (WIDTH, HEIGHT), pixels)
        image.putpalette(PALETTE)
        canvas.paste(image.convert("RGB").resize((width, height), Image.Resampling.NEAREST), (x, y))
        draw.text((x, y + height + 4), label, font=label_font, fill="#d8e2f2")
    canvas.save(path, optimize=True)


def command_frame(captures, word, angle):
    return read_frame(captures / f"command-{word:02x}-{angle}.bin")


def orbit_frame(captures, word, angle):
    return read_frame(captures / f"orbit-{word:02x}-{angle}.bin")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    frames_seen = []

    for family in range(2):
        shape = ("Disk", "Capsule")[family]
        frames = []
        for code in range(16):
            word = 6 | family | (code << 3)
            frames.append((f"0x{word:02X}   Radius code {code}", command_frame(args.captures, word, 0)))
        draw_sheet(f"{shape} radius sweep", frames, args.output / f"profile-{shape.lower()}.png")
        frames_seen.extend(frames)

    for family, object_name in enumerate(OBJECTS):
        manual, animated = [], []
        for view, view_name in enumerate(VIEWS):
            for direction in range(4):
                angle = direction * 2
                word = (family << 1) | (view << 3) | (direction << 5)
                manual.append((f"{view_name}  D{angle}  0x{word:02X}",
                               command_frame(args.captures, word, angle)))
            word = 0x61 | (family << 1) | (view << 3)
            for angle in range(8):
                animated.append((f"{view_name}  D{angle}", orbit_frame(args.captures, word, angle)))
        draw_sheet(f"{object_name} · Manual lighting", manual, args.output / f"manual-{family}.png")
        draw_sheet(f"{object_name} · Full light orbit", animated, args.output / f"orbit-{family}.png")
        if family == 0:
            draw_sheet("Face-on torus · Eight light directions", animated[:8],
                       args.output / "light-orbit.png")
        frames_seen.extend(manual + animated)

    unique = Counter(sha256(pixels).hexdigest() for _, pixels in frames_seen)
    print(f"Generated 8 audit sheets with {len(frames_seen)} cases and {len(unique)} distinct visible frames.")


if __name__ == "__main__":
    main()
