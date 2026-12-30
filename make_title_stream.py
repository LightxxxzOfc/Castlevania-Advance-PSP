import os, re, subprocess
from PIL import Image, ImageEnhance, ImageDraw

VIDEO = "/sdcard/Download/video_16x9_sem_barras.mp4"

def ffmpeg(*args):
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *args], check=True)

for f in os.listdir("."):
    if re.fullmatch(r"vf_(\d+|on)\.png", f):
        os.remove(f)

# Extrai 48 frames fluidos (1.2s a 5.2s) + frame final (6.2s) com lanczos + nitidez
ffmpeg("-ss", "1.2", "-t", "4.0", "-i", VIDEO, "-vf", "fps=12,scale=480:272:flags=lanczos", "vf_%03d.png")
ffmpeg("-ss", "6.2", "-i", VIDEO, "-frames:v", "1", "-vf", "scale=480:272:flags=lanczos", "vf_on.png")

files = sorted(f for f in os.listdir(".") if re.fullmatch(r"vf_\d+\.png", f))

def enhance_frame(img, brighten_press=False):
    # Melhora nitidez e contraste para ficar limpo e HD na tela do PSP
    img = ImageEnhance.Sharpness(img).enhance(1.35)
    img = ImageEnhance.Contrast(img).enhance(1.08)

    # Apaga completamente a linha "(c)2021 KONAMI DIGITAL ENTERTAINMENT" (x=245..395, y=248..266), mantendo so "1.0.0"
    d = ImageDraw.Draw(img)
    d.rectangle((245, 248, 395, 266), fill=(4, 4, 6))

    # Deixa o "PRESS ANY BUTTON" (x=265..408, y=176..192) muito mais forte e brilhante!
    if brighten_press:
        box = (265, 176, 408, 192)
        region = img.crop(box)
        region = ImageEnhance.Brightness(region).enhance(2.3)
        region = ImageEnhance.Contrast(region).enhance(1.6)
        img.paste(region, box)
    return img

intro = [enhance_frame(Image.open(f).convert("RGB"), False) for f in files]
on_clean = enhance_frame(Image.open("vf_on.png").convert("RGB"), True)

# Frame "off" = identico ao "on_clean", mas com a caixa exata de "PRESS ANY BUTTON" limpa do ultimo frame de intro
off_clean = on_clean.copy()
press_box = (265, 176, 408, 192)
off_clean.paste(intro[-1].crop(press_box), press_box[:2])

def to_5551_clean(img):
    canvas = Image.new("RGB", (512, 272), (0, 0, 0))
    canvas.paste(img, (0, 0))
    buf = bytearray(512 * 272 * 2)
    for i, (r, g, b) in enumerate(canvas.getdata()):
        c = 0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)
        buf[i * 2] = c & 0xFF
        buf[i * 2 + 1] = c >> 8
    return buf

frames = intro + [off_clean, on_clean]
os.makedirs("audio_psp", exist_ok=True)
with open("audio_psp/title_anim.bin", "wb") as out:
    for img in frames:
        out.write(to_5551_clean(img))

with open("src/assets/title_screen.h", "w") as f:
    f.write(f"#ifndef TITLE_SCREEN_H\n#define TITLE_SCREEN_H\n#define TITLE_FRAME_COUNT {len(frames)}\n#endif\n")

for p in files + ["vf_on.png"]:
    os.remove(p)
print(f"HD LIMPO SEM COPYRIGHT OK ({len(frames)} frames)")
