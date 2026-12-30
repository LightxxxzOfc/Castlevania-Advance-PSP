from PIL import Image

cards = [
    ("card_cotm", "assets_raw/bg_cotm.jpeg"),
    ("card_hod",  "assets_raw/bg_hod.jpeg"),
    ("card_aos",  "assets_raw/bg_aos.jpeg"),
]

logos = [
    ("logo_cotm", "assets_raw/logo_cotm.jpeg", "white"),
    ("logo_hod",  "assets_raw/logo_hod.jpeg",  "white"),
    ("logo_aos",  "assets_raw/logo_aos.jpeg",  "black"),
]

with open("src/assets/backgrounds.h", "w") as out:
    out.write("#ifndef BACKGROUNDS_H\n#define BACKGROUNDS_H\n\n#include <stdint.h>\n\n")
    for name, path in cards:
        img = Image.open(path).convert("RGB").resize((256, 256), Image.Resampling.LANCZOS)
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
        # Redimensiona proporcionalmente para caber dentro de 208x76 centralizado em textura 256x128
        src = Image.open(path).convert("RGBA")
        src.thumbnail((204, 74), Image.Resampling.LANCZOS)
        canvas = Image.new("RGBA", (256, 128), (0, 0, 0, 0))
        ox = (256 - src.width) // 2
        oy = (128 - src.height) // 2
        canvas.paste(src, (ox, oy))

        out.write(f"static const uint16_t __attribute__((aligned(64))) {name}_tex[256 * 128] = {{\n")
        for y in range(128):
            row = []
            for x in range(256):
                r, g, b, a = canvas.getpixel((x, y))
                if a < 128:
                    alpha = 0
                elif mode == "white":
                    # Remove branco e cinza muito claro de compressão JPEG, mantendo o azul/roxo do Harmony
                    is_near_white = (r > 215 and g > 215 and b > 215) and (abs(r-g) < 18 and abs(g-b) < 18)
                    alpha = 0 if is_near_white else 1
                else:
                    # Remove fundo preto do Aria of Sorrow mantendo o brilho vermelho/amarelo
                    alpha = 0 if (r < 32 and g < 32 and b < 32) else 1
                val = (alpha << 15) | ((b >> 3) << 10) | ((g >> 3) << 5) | (r >> 3)
                row.append(f"0x{val:04X}")
            out.write("    " + ",".join(row) + ",\n")
        out.write("};\n\n")
    out.write("#endif\n")

print("Assets corrigidos e alinhados com sucesso!")
