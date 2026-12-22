# Generates the Aeth icon set: python3 tools/make_icon.py <out-dir>
# Aeth mark: a circle with its left half filled, on a light misty rounded square.
import sys
from PIL import Image, ImageDraw


def mark(size):
    S = size * 4
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    m = Image.new("L", (S, S), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, S - 1, S - 1], radius=int(S * 0.225), fill=255)
    grad = Image.new("RGBA", (S, S))
    gd = ImageDraw.Draw(grad)
    for y in range(S):
        t = y / S
        gd.line([(0, y), (S, y)], fill=(int(240 - 38 * t), int(241 - 37 * t), int(241 - 38 * t), 255))
    img.paste(grad, (0, 0), m)

    ink = (20, 21, 20, 255)
    # small sizes get a bolder, larger mark so it stays readable in the taskbar
    R = S * (0.36 if size <= 32 else 0.30)
    w = R * (0.17 if size <= 32 else 0.13)
    c = S / 2
    d = ImageDraw.Draw(img)
    d.ellipse([c - R, c - R, c + R, c + R], outline=ink, width=int(w))
    r = R - w * 0.4
    d.pieslice([c - r, c - r, c + r, c + r], 90, 270, fill=ink)
    return img.resize((size, size), Image.LANCZOS)


if __name__ == "__main__":
    out = sys.argv[1]
    mark(1024).save(f"{out}/aeth_icon.png")
    mark(256).save(f"{out}/aeth-icon-256.png")
    mark(64).save(f"{out}/favicon.png")
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    imgs = [mark(s) for s in sizes]
    imgs[-1].save(f"{out}/aeth.ico", sizes=[(s, s) for s in sizes], append_images=imgs[:-1])
