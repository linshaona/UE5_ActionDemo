"""Render a contact sheet of the whole generated library, one row per group."""
import os
import wave

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.normpath(os.path.join(HERE, "..", "..", "GeneratedSFX"))
PNG = os.path.join(OUT_DIR, "_contact_sheet.png")


def load(path):
    with wave.open(path, "rb") as w:
        sr = w.getframerate()
        raw = w.readframes(w.getnframes())
    return np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0, sr


def main():
    rows = []
    for root, _dirs, names in os.walk(OUT_DIR):
        for fn in sorted(names):
            if fn.endswith(".wav"):
                rel = os.path.relpath(os.path.join(root, fn), OUT_DIR).replace("\\", "/")
                rows.append(rel[:-4])
    rows.sort()

    cols, cell_w, cell_h = 3, 420, 132
    n_rows = (len(rows) + cols - 1) // cols
    img = Image.new("RGB", (cols * cell_w, n_rows * cell_h), (18, 18, 20))
    dr = ImageDraw.Draw(img)

    for i, rel in enumerate(rows):
        x, sr = load(os.path.join(OUT_DIR, rel + ".wav"))
        cx = (i % cols) * cell_w
        cy = (i // cols) * cell_h
        dr.text((cx + 6, cy + 3), rel, fill=(215, 215, 220))

        w, h = cell_w - 16, 58
        ox, oy = cx + 8, cy + 18
        dr.rectangle([ox, oy, ox + w, oy + h], outline=(45, 45, 50))
        peak = float(np.max(np.abs(x))) or 1.0
        step = max(1, len(x) // w)
        pts = []
        for px in range(w):
            seg = x[px * step:(px + 1) * step]
            v = float(np.max(np.abs(seg))) / peak if len(seg) else 0.0
            pts.append(oy + h // 2 - int(v * (h // 2 - 1)))
        dr.line([(ox + px, py) for px, py in enumerate(pts)], fill=(120, 200, 255))

        spec = np.abs(np.fft.rfft(x * np.hanning(len(x))))
        freqs = np.fft.rfftfreq(len(x), 1.0 / sr)
        edges = np.geomspace(40, 18000, 56)
        vals = []
        for a, b in zip(edges[:-1], edges[1:]):
            m = (freqs >= a) & (freqs < b)
            vals.append(float(np.mean(spec[m])) if m.any() else 0.0)
        vals = np.array(vals)
        vals = vals / (vals.max() or 1.0)
        sy, sh = oy + h + 4, 32
        dr.rectangle([ox, sy, ox + w, sy + sh], outline=(45, 45, 50))
        bw = w / len(vals)
        for j, v in enumerate(vals):
            bh = int(v * (sh - 2))
            dr.rectangle([ox + int(j * bw), sy + sh - 1 - bh,
                          ox + int((j + 1) * bw) - 1, sy + sh - 1],
                         fill=(255, 190, 90))
        dr.text((ox, sy + sh + 1), "40Hz", fill=(110, 110, 120))
        dr.text((ox + w - 38, sy + sh + 1), "18k", fill=(110, 110, 120))

    img.save(PNG)
    print(f"wrote {PNG}  ({len(rows)} files, {n_rows} rows)")


if __name__ == "__main__":
    main()
