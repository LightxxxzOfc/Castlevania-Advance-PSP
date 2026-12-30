import os, re, subprocess
from PIL import Image, ImageChops, ImageDraw

VIDEO = "/sdcard/Download/video_16x9_sem_barras.mp4"
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]

def ffmpeg(*args):
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *args], check=True)

def env_box(name):
    v = os.environ.get(name)
    return tuple(int(n) for n in v.split(",")) if v else None

def runs(values):
    out, start = [], None
    for i, v in enumerate(list(values) + [False]):
        if v and start is None: start = i
        elif not v and start is not None: out.append((start, i)); start = None
    return out

def find_press_box(on, off):
    if env_box("PRESS_BOX"): return env_box("PRESS_BOX")
    x0, y0, x1, y1 = 90, 160, 390, 244
    diff = ImageChops.subtract(on.convert("L"), off.convert("L")).crop((x0, y0, x1, y1))
    px, (w, h) = diff.load(), diff.size
    count = [sum(px[x, y] > 45 for x in range(w)) for y in range(h)]
    bands = runs([c >= 3 for c in count])
    if bands:
        a, b = max(bands, key=lambda r: sum(count[r[0]:r[1]]))
        cols = [x for x in range(w) if any(px[x, y] > 45 for y in range(a, b))]
        if len(cols) > 20: return (x0 + cols[0] - 5, y0 + a - 4, x0 + cols[-1] + 6, y0 + b + 4)
    return (140, 196, 340, 224)

def find_digit_box(on):
    if env_box("CR_BOX"): return env_box("CR_BOX")
    px = on.convert("L").load()
    count = [sum(px[x, y] > 110 for x in range(480)) for y in range(244, 272)]
    bands = runs([c >= 3 for c in count])
    if bands:
        a, b = max(bands, key=lambda r: sum(count[r[0]:r[1]]))
        a, b = a + 244, b + 244
        g = runs([any(px[x, y] > 110 for y in range(a, b)) for x in range(480)])
        if len(g) >= 20 and all(e - s <= 10 for s, e in g[1:5]):
            two, one = g[3], g[4]
            x1 = min(max(one[1], one[0] + (two[1] - two[0])), g[5][0] - 1)
            rows = [y for y in range(a, b) if any(px[x, y] > 110 for x in range(*two))]
            return (one[0], rows[0], x1, rows[-1] + 1)
    return (283, 251, 289, 260)

def patch_2027(img, box, ref_lum):
    x0, y0, x1, y1 = box
    colors = list(img.crop(box).getdata())
    lum = lambda c: c[0] * 3 + c[1] * 6 + c[2]
    fg, bg = max(colors, key=lum), min(colors, key=lum)
    if lum(fg) < ref_lum * 0.35: return img
    w, h, s = x1 - x0, y1 - y0, 8
    mask = Image.new("L", (w * s, h * s), 0)
    d = ImageDraw.Draw(mask)
    t = int(s * 1.4)
    d.rectangle((0, 0, w * s - 1, t), fill=255)
    d.polygon([(w * s - t - s, t), (w * s - 1, t), (int(w * s * 0.5), h * s - 1),
               (int(w * s * 0.5) - t - s // 2, h * s - 1)], fill=255)
    mask = mask.resize((w, h), Image.LANCZOS)
    ImageDraw.Draw(img).rectangle((x0, y0, x1 - 1, y1 - 1), fill=bg)
    img.paste(Image.new("RGB", (w, h), fg), (x0, y0), mask)
    return img

def to_5551(img):
    lut = [[min(31, int(c * 31 / 255 + (b + 0.5) / 16)) for c in range(256)] for b in range(16)]
    canvas = Image.new("RGB", (512, 272), (0, 0, 0))
    canvas.paste(img, (0, 0))
    buf = bytearray(512 * 272 * 2)
    for i, (r, g, b) in enumerate(canvas.getdata()):
        x, y = i % 512, i // 512
        t = lut[BAYER[y & 3][x & 3]]
        c = 0x8000 | (t[b] << 10) | (t[g] << 5) | t[r]
        buf[i * 2] = c & 0xFF
        buf[i * 2 + 1] = c >> 8
    return buf

for f in os.listdir("."):
    if re.fullmatch(r"vf_(\d+|on)\.png", f): os.remove(f)

ffmpeg("-ss", "1.2", "-t", "4.1", "-i", VIDEO, "-vf", "fps=12,scale=480:272:flags=lanczos", "vf_%03d.png")
ffmpeg("-ss", "6.2", "-i", VIDEO, "-frames:v", "1", "-vf", "scale=480:272:flags=lanczos", "vf_on.png")

files = sorted(f for f in os.listdir(".") if re.fullmatch(r"vf_\d+\.png", f))
intro = [Image.open(f).convert("RGB") for f in files]
on = Image.open("vf_on.png").convert("RGB")
press, digit = find_press_box(on, intro[-1]), find_digit_box(on)
ref = max(c[0] * 3 + c[1] * 6 + c[2] for c in on.crop(digit).getdata())
print("PRESS_BOX =", press, " CR_BOX =", digit)

off = on.copy()
off.paste(intro[-1].crop(press), press[:2])
frames = intro + [off, on]

os.makedirs("audio_psp", exist_ok=True)
with open("audio_psp/title_anim.bin", "wb") as out:
    for img in frames: out.write(to_5551(patch_2027(img.copy(), digit, ref)))

with open("src/assets/title_screen.h", "w") as f:
    f.write(f"#ifndef TITLE_SCREEN_H\n#define TITLE_SCREEN_H\n#define TITLE_FRAME_COUNT {len(frames)}\n#endif\n")

for p in files + ["vf_on.png"]: os.remove(p)
print(f"HD STREAM OK ({len(frames)} frames 480x272)")
