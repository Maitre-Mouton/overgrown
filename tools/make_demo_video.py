#!/usr/bin/env python3
"""A demo video of Overgrown from a loop of yours, without opening a DAW.

    python3 tools/make_demo_video.py my_loop.wav demo.mp4 --first "just a guitar."

The loop plays alone, somebody turns up the flower, then the cloud, then everything calms down. What you see is the
plugin's own window and what you hear is what it plays: a little different each time, like in a DAW. Loops of 15 to
20 seconds work best. --window also saves the window alone, for the site.

Needs ffmpeg, "pip install pillow numpy", and overgrow_render_clip (cmake --build build --target overgrow_render_clip).
"""
import argparse
import math
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
FPS = 30
FILM = (1840, 1460)                       # what overgrow_render_clip films
SIZE = (1080, 1350)                       # 4:5, big on a phone and fine everywhere else
WINDOW = (40, 262, 1040, 1055)            # where the plugin sits in it
PAPER, INK, INK_SOFT = (255, 247, 230), (74, 58, 51), (138, 117, 105)
LEAF, PINK, BUTTER = (134, 196, 122), (247, 179, 198), (255, 223, 133)
FONTS = {False: ["/System/Library/Fonts/Supplemental/ChalkboardSE.ttc", ROOT / "site/fonts/comic-neue-regular.woff2"],
         True: ["/System/Library/Fonts/Supplemental/ChalkboardSE.ttc", ROOT / "site/fonts/comic-neue-bold.woff2"]}


def font(size, bold=False):
    for path in FONTS[bold]:
        if Path(path).exists():
            return ImageFont.truetype(str(path), size, index=2 if bold and str(path).endswith(".ttc") else 0)
    sys.exit("no handwriting font found")


def wobbly(image, seed, amount=5.0, patch=48):
    """The hand-drawn wobble: pushes every pixel a little, neighbours together."""
    rng, (w, h) = np.random.default_rng(seed), image.size
    push = [np.asarray(Image.fromarray(rng.uniform(-amount / 2, amount / 2, (h // patch + 3, w // patch + 3)).astype(np.float32))
                       .resize((w, h), Image.BICUBIC)) for _ in range(2)]
    y, x = np.mgrid[0:h, 0:w]
    return Image.fromarray(np.asarray(image)[np.clip(np.rint(y + push[0]).astype(int), 0, h - 1),
                                             np.clip(np.rint(x + push[1]).astype(int), 0, w - 1)])


def layer(draw_on, seed, size=SIZE):
    """Something drawn at twice the size, wobbled, then brought back down: smooth but not straight."""
    big = Image.new("RGBA", (size[0] * 2, size[1] * 2))
    draw_on(ImageDraw.Draw(big))
    r, g, b, a = wobbly(big, seed, 8.0, 90).split()
    premultiplied = [Image.fromarray((np.asarray(c, np.uint16) * np.asarray(a) // 255).astype(np.uint8)) for c in (r, g, b)]
    return Image.merge("RGBA", (*premultiplied, a)).resize(size, Image.LANCZOS)


def over(picture, top):
    """Lays a (premultiplied) layer on the picture."""
    a = 255 - np.asarray(top.getchannel("A"), np.uint16)[..., None]
    return np.minimum(255, np.asarray(top, np.uint16)[..., :3] + picture * a // 255).astype(np.uint8)


def frame(seed, tagline):
    """Everything around the window: its edge, two bits of tape and the name."""
    x0, y0, x1, y1 = (2 * v for v in WINDOW)

    def draw(d):
        d.rectangle((0, 0, SIZE[0] * 2, SIZE[1] * 2), PAPER)
        d.rounded_rectangle((x0, y0, x1, y1), 34, (0, 0, 0, 0), INK, 8)
        middle, top = SIZE[0], y1 + 96
        name, gap = font(124, True), 40
        width = 100 + gap + d.textlength("Overgrown", name)
        left = middle - width / 2
        d.text((left + 100 + gap, top + 62), "Overgrown", INK, name, anchor="lm")
        stem = [(left + 50, top + 112), (left + 50, top + 52)]
        d.line(stem, INK, 6)
        for side, size in ((-1, 1.0), (1, 1.15)):               # two leaves
            foot, tip = (left + 50, top + (68 if side < 0 else 54)), (left + 50 + side * 44 * size, top + 60 - 42 * size)
            leaf = [tuple(foot[k] + (tip[k] - foot[k]) * t + bend * math.sin(math.pi * t) * n
                          for k, n in ((0, (tip[1] - foot[1]) / 60), (1, -(tip[0] - foot[0]) / 60)))
                    for bend in (17, -17) for t in np.linspace(0, 1, 14)[::1 if bend > 0 else -1]]
            d.polygon(leaf, LEAF, INK, 5)
        for i, line in enumerate(tagline):
            d.text((middle, top + 182 + i * 98), line, INK_SOFT, font(70), anchor="mm")

    picture = layer(draw, seed)
    for colour, centre, angle in ((PINK, (66, 256), 24), (BUTTER, (1015, 262), -22)):
        tape = Image.new("RGBA", (128, 36), (*(c * 191 // 255 for c in colour), 191)).rotate(angle, Image.BICUBIC, expand=True)
        at = (centre[0] - tape.width // 2, centre[1] - tape.height // 2)
        below = np.asarray(picture.crop((*at, at[0] + tape.width, at[1] + tape.height)), np.uint16)
        a = 255 - np.asarray(tape.getchannel("A"), np.uint16)[..., None]
        picture.paste(Image.fromarray((np.asarray(tape, np.uint16) + below * a // 255).astype(np.uint8)), at)
    return picture


def words(text, seed):
    size = 192
    while font(size, True).getlength(text) > 2 * SIZE[0] - 100:
        size -= 4
    return layer(lambda d: d.text((SIZE[0], WINDOW[1] - 14), text, INK, font(size, True), anchor="mm"), seed, (SIZE[0], WINDOW[1] - 14))


def encoder(path, size, quality):
    return subprocess.Popen(["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % size, "-r", str(FPS),
                             "-i", "-", "-c:v", "libx264", "-preset", "slow", "-crf", str(quality), "-pix_fmt", "yuv420p", path], stdin=subprocess.PIPE)


def with_sound(silent, sound, path, seconds, bitrate):
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", silent, "-i", sound, "-map", "0:v", "-map", "1:a", "-c:v", "copy",
                    "-af", f"volume=2dB,alimiter=limit=0.89:level=false,afade=t=out:st={seconds - 1}:d=1", "-c:a", "aac", "-b:a", bitrate,
                    "-movflags", "+faststart", path], check=True)


def main():
    ask = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument("loop"), ask.add_argument("video")
    ask.add_argument("--window", help="also save the window alone here")
    ask.add_argument("--first", default="just your track.", help="what it says while the loop plays alone")
    ask.add_argument("--tagline", nargs="*", default=["grows rain, birds and rivers around what you play", "free beta for Mac"])
    ask.add_argument("--tool", default=str(ROOT / "build/overgrow_render_clip_artefacts/Release/overgrow_render_clip"))
    ask.add_argument("--knobs", nargs="*", default=[], help='more knobs, e.g. nature=0.7 "wildlife=6:0.5,8:0.9"')
    options = ask.parse_args()

    with wave.open(options.loop) as loop:
        music = loop.getnframes() / loop.getframerate()
    tail = 3.6
    seconds = music + tail
    grow, storm, calm = 2.6, music * 0.64, music * 0.94           # when each thing starts to move
    story = [(0, options.first), (grow, "turn up the flower"), (grow + 3.8, "overgrown."), (storm, "fuck it up."),
             (calm + 0.2, "ok, calm down"), (calm + 2, "your sound, overgrown.")]
    knobs = [f"overgrow={grow}:0,{grow + 3.8}:0.8", f"chaos={storm}:0,{storm + 2}:0.9,{calm}:0.9,{calm + 1.1}:0", "textureLevel=3", *options.knobs]

    frames = [frame(4 + 7 * i, options.tagline) for i in range(3)]                                  # three takes of each drawing,
    captions = [(start, [words(text, 11 + 5 * i) for i in range(3)]) for start, text in story]      # so the lines boil
    with tempfile.TemporaryDirectory() as temp:
        sound = f"{temp}/sound.wav"
        film = subprocess.Popen([options.tool, options.loop, sound, f"film={FPS}", f"tail={tail}", *knobs], stdout=subprocess.PIPE)
        picture_out = encoder(f"{temp}/picture.mp4", SIZE, 18)
        window_out = encoder(f"{temp}/window.mp4", (1380, 1094), 26) if options.window else None
        x0, y0, x1, y1 = WINDOW
        count = 0
        while len(raw := film.stdout.read(FILM[0] * FILM[1] * 4)) == FILM[0] * FILM[1] * 4:
            shot = Image.frombuffer("RGBA", FILM, raw, "raw", "BGRA", 0, 1).convert("RGB")
            if window_out:
                window_out.stdin.write(shot.resize((1380, 1094), Image.LANCZOS).tobytes())
            now, take = count / FPS, count // 5 % 3
            picture = np.zeros((SIZE[1], SIZE[0], 3), np.uint8)
            picture[y0:y1, x0:x1] = np.asarray(shot.resize((x1 - x0, y1 - y0), Image.LANCZOS))
            picture = over(picture, frames[take])
            start, drawings = [c for c in captions if c[0] <= now][-1]
            caption, age = drawings[take], int((now - start) * FPS)
            if start > 0 and age < 4:                             # pops in
                grown, box = (0.86, 0.95, 1.03, 1.015)[age], caption.size
                small = caption.resize((round(box[0] * grown), round(box[1] * grown)), Image.BICUBIC)
                caption = Image.new("RGBA", box)
                caption.paste(small, ((box[0] - small.width) // 2, (box[1] - small.height) // 2))
            picture[: caption.height] = over(picture[: caption.height], caption)
            picture_out.stdin.write(picture.tobytes())
            count += 1
        for out in filter(None, (picture_out, window_out)):
            out.stdin.close()
            out.wait()
        if film.wait() != 0 or count == 0:
            sys.exit("no film")
        with_sound(f"{temp}/picture.mp4", sound, options.video, count / FPS, "192k")
        if window_out:
            with_sound(f"{temp}/window.mp4", sound, options.window, count / FPS, "128k")
    print(f"{options.video}: {count / FPS:.1f} s")


if __name__ == "__main__":
    main()
