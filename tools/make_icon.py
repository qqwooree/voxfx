# Generates the Aeth icon set: python3 tools/make_icon.py <out-dir>
# Aeth mark: ring + four-point star + horizon bar on a dark rounded square.
import math, sys
from PIL import Image, ImageDraw, ImageFilter

def star_poly(cx, cy, rx, ry, inner, n=24):
    pts = []
    tips = [(cx, cy - ry), (cx + rx, cy), (cx, cy + ry), (cx - rx, cy)]
    for i in range(4):
        a, b = tips[i], tips[(i + 1) % 4]
        # quadratic curve between tips, pulled toward the centre
        ctrl = (cx + (a[0] + b[0] - 2 * cx) * inner, cy + (a[1] + b[1] - 2 * cy) * inner)
        for k in range(n):
            t = k / n
            x = (1 - t) ** 2 * a[0] + 2 * (1 - t) * t * ctrl[0] + t * t * b[0]
            y = (1 - t) ** 2 * a[1] + 2 * (1 - t) * t * ctrl[1] + t * t * b[1]
            pts.append((x, y))
    return pts

def mark(size, bg=True, glow=True):
    S = size * 4
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    if bg:
        m = Image.new("L", (S, S), 0)
        ImageDraw.Draw(m).rounded_rectangle([0, 0, S - 1, S - 1], radius=int(S * 0.225), fill=255)
        grad = Image.new("RGBA", (S, S))
        gd = ImageDraw.Draw(grad)
        for y in range(S):
            t = y / S
            c = (int(22 - 10 * t), int(23 - 10 * t), int(28 - 11 * t), 255)
            gd.line([(0, y), (S, y)], fill=c)
        img.paste(grad, (0, 0), m)
        # soft light behind the ring
        g = Image.new("RGBA", (S, S), (0, 0, 0, 0))
        ImageDraw.Draw(g).ellipse([S * 0.2, S * 0.2, S * 0.8, S * 0.8], fill=(255, 255, 255, 34))
        g = g.filter(ImageFilter.GaussianBlur(S * 0.09))
        img.alpha_composite(Image.composite(g, Image.new("RGBA", (S, S), (0, 0, 0, 0)), m))
    cx = cy = S / 2
    R = S * (0.30 if bg else 0.42)
    w = R * 0.085
    layer = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    d.ellipse([cx - R, cy - R, cx + R, cy + R], outline=(242, 242, 240, 255), width=int(w))
    d.polygon(star_poly(cx, cy - R * 0.10, R * 0.25, R * 0.40, 0.16), fill=(255, 255, 255, 255))
    by = cy + R * 0.36
    bw = R * 0.70
    for i in range(int(bw * 2)):
        x = cx - bw + i
        a = 1 - abs(x - cx) / bw
        d.line([(x, by - w * 0.32), (x, by + w * 0.32)], fill=(255, 255, 255, int(255 * min(1, a * 1.6))))
    if glow:
        gl = layer.filter(ImageFilter.GaussianBlur(S * 0.012))
        img.alpha_composite(gl)
    img.alpha_composite(layer)
    return img.resize((size, size), Image.LANCZOS)

if __name__ == "__main__":
    out = sys.argv[1]
    big = mark(1024)
    big.save(f"{out}/aeth_icon.png")
    mark(256).save(f"{out}/aeth-icon-256.png")
    mark(64).save(f"{out}/favicon.png")
    mark(512, bg=False).save(f"{out}/aeth_mark.png")
    big.save(f"{out}/aeth.ico", sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    print("ok")
