from PIL import Image, ImageFilter

cards = [
    ("card_cotm", "assets_raw/hd_cotm.jpg", True),   # True = recorta o lado esquerdo/centro para não duplicar o logo que vem no canto direito
    ("card_hod",  "assets_raw/hd_hod.jpg",  False),
    ("card_aos",  "assets_raw/hd_aos.jpg",  False),
]

logos = [
    ("logo_cotm", "assets_raw/logo_cotm.jpeg", "white"),
    ("logo_hod",  "assets_raw/logo_hod.jpeg",  "white"),
    ("logo_aos",  "assets_raw/logo_aos.jpeg",  "black"),
]

with open("src/assets/backgrounds.h", "w") as out:
    out.write("#ifndef BACKGROUNDS_H\n#define BACKGROUNDS_H\n\n#include <stdint.h>\n\n")
    for name, path, crop_nathan in cards:
        img = Image.open(path).convert("RGB")
        if crop_nathan:
            # Foca no Nathan Graves e no castelo ao fundo (evita o logo pequeno do canto direito do wallpaper)
            w, h = img.size
            img = img.crop((0, 0, int(w * 0.65), h))
        img = img.resize((256, 256), Image.Resampling.LANCZOS)
        out.write(f"static const uint16_t __attribute__((aligned(64))) {name}_tex[256 * 256] = {{\n")
        for y in range(256):
            row = []
            for x in range(256):
                r, g, b = img.getpixel((x, y))
                val = 0x8000 | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)
                row.append(f"0x{val:04X}")
            out.write("    " + ",".join(row) + ",\n")
        out.write("};\n\n")
    out.write("#endif\n")

with open("src/assets/logos.h", "w") as out:
    out.write("#ifndef LOGOS_H\n#define LOGOS_H\n\n#include <stdint.h>\n\n")
    for name, path, mode in logos:
        raw = Image.open(path).convert("RGBA")
        w, h = raw.size
        px = raw.load()

        for y in range(h):
            for x in range(w):
                r, g, b, _ = px[x, y]
                if mode == "white":
                    # Remove branco e cinza claro JPEG (qualquer canal muito alto e baixa saturação)
                    lum = (r + g + b) / 3.0
                    sat = max(r, g, b) - min(r, g, b)
                    if lum > 190 and sat < 45:
                        alpha = 0
                    elif lum > 165 and sat < 45:
                        alpha = int(((190 - lum) / 25.0) * 255)
                    else:
                        alpha = 255
                else:
                    # Remove fundo preto do Aria of Sorrow com transição suave
                    lum = (r + g + b) / 3.0
                    if lum < 30:
                        alpha = 0
                    elif lum < 55:
                        alpha = int(((lum - 30) / 25.0) * 255)
                    else:
                        alpha = 255
                px[x, y] = (r, g, b, alpha)

        # Recorta a área útil do logo
        alpha_mask = raw.split()[3].point(lambda p: 255 if p > 30 else 0)
        bbox = alpha_mask.getbbox()
        if bbox:
            raw = raw.crop(bbox)

        # Redimensiona proporcionalmente (máximo 214x78) para ficar legível sem cobrir o personagem
        raw.thumbnail((214, 78), Image.Resampling.LANCZOS)
        canvas = Image.new("RGBA", (256, 128), (0, 0, 0, 0))
        ox = (256 - raw.width) // 2
        oy = (128 - raw.height) // 2
        canvas.paste(raw, (ox, oy))

        out.write(f"static const uint32_t __attribute__((aligned(64))) {name}_tex[256 * 128] = {{\n")
        for y in range(128):
            row = []
            for x in range(256):
                r, g, b, a = canvas.getpixel((x, y))
                val = (a << 24) | (b << 16) | (g << 8) | r
                row.append(f"0x{val:08X}")
            out.write("    " + ",".join(row) + ",\n")
        out.write("};\n\n")
    out.write("#endif\n")

print("Assets HD e Logos sem fundo gerados com sucesso!")
