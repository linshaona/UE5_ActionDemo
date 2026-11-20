"""Verify the generated combat SFX library (pass/fail gate + envelope report).

Checks per file:
  - no clipping, no DC offset, sane peak headroom
  - one-shots decay to silence; loop wraps without a transient
  - spectrum does not collapse into a single band
  - attack shape matches the declared category (impact / sweep / sustain /
    loop / fast)

Categories come from _manifest.csv, so adding sounds only requires updating
the manifest (gen_sfx.py writes it).

Usage:  python verify_sfx.py        (exit code non-zero when any check fails)
"""
import csv
import os
import sys
import wave

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.normpath(os.path.join(HERE, "..", "..", "GeneratedSFX"))
MANIFEST = os.path.join(OUT_DIR, "_manifest.csv")


def load(path):
    with wave.open(path, "rb") as w:
        sr = w.getframerate()
        raw = w.readframes(w.getnframes())
    return np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0, sr


def power_spectrum(x, sr):
    """One-sided power spectrum normalized so sum(P) == mean(x^2)."""
    n = len(x)
    p = (np.abs(np.fft.rfft(x)) ** 2) / (n * n)
    p[1:-1] *= 2.0
    return np.fft.rfftfreq(n, 1.0 / sr), p


def block_env(x, sr, block_ms=5.0):
    n = max(1, int(sr * block_ms / 1000.0))
    blocks = len(x) // n
    if blocks == 0:
        return np.array([np.sqrt(np.mean(x ** 2))])
    return np.array([np.sqrt(np.mean(x[i * n:(i + 1) * n] ** 2)) for i in range(blocks)])


def read_manifest():
    cats = {}
    if not os.path.exists(MANIFEST):
        return cats
    with open(MANIFEST, encoding="utf-8") as f:
        for row in csv.DictReader(f):
            cats[row["file"][:-4].replace("\\", "/")] = row["category"]
    return cats


def main():
    cats = read_manifest()
    files = []
    for root, _dirs, names in os.walk(OUT_DIR):
        for fn in sorted(names):
            if fn.endswith(".wav"):
                rel = os.path.relpath(os.path.join(root, fn), OUT_DIR)
                files.append(rel.replace("\\", "/")[:-4])
    files.sort()

    if not files:
        print(f"no wav files under {OUT_DIR}")
        return 1

    problems = []
    print(f"{'file':<52}{'cat':>9}{'dur':>6}{'peak':>7}{'strms':>7}{'crest':>7}"
          f"{'cent':>7}{'low%':>6}{'mid%':>6}{'hi%':>6}{'t80':>6}")
    print("-" * 124)

    for rel in files:
        cat = cats.get(rel, "?")
        x, sr = load(os.path.join(OUT_DIR, rel + ".wav"))
        dur = len(x) / sr
        peak = float(np.max(np.abs(x)))
        env = block_env(x, sr)
        strms = float(np.max(env))
        peak_db = 20 * np.log10(max(peak, 1e-9))
        strms_db = 20 * np.log10(max(strms, 1e-9))
        crest = peak_db - strms_db

        freqs, p = power_spectrum(x, sr)
        tot = float(np.sum(p)) + 1e-15
        cent = float(np.sum(p * freqs) / tot)
        low = float(np.sum(p[freqs < 300]) / tot * 100)
        mid = float(np.sum(p[(freqs >= 300) & (freqs < 3000)]) / tot * 100)
        high = float(np.sum(p[freqs >= 3000]) / tot * 100)

        t80 = float(np.argmax(env >= strms * 0.8)) * (len(x) / len(env)) / sr * 1000.0
        print(f"{rel:<52}{cat:>9}{dur:6.2f}{peak_db:7.1f}{strms_db:7.1f}{crest:7.1f}"
              f"{cent:7.0f}{low:6.1f}{mid:6.1f}{high:6.1f}{t80:6.0f}")

        # --- universal checks ---------------------------------------------
        if int(np.sum(np.abs(x) > 0.999)):
            problems.append(f"{rel}: CLIPPING")
        if abs(float(np.mean(x))) > 0.01:
            problems.append(f"{rel}: DC offset")
        if peak_db > -0.5:
            problems.append(f"{rel}: peak {peak_db:.1f} dBFS too hot")
        if max(low, mid, high) > 97.0:
            problems.append(f"{rel}: spectrum collapsed into one band "
                            f"(low/mid/high = {low:.0f}/{mid:.0f}/{high:.0f})")
        if cat == "?":
            problems.append(f"{rel}: missing from _manifest.csv")

        # --- per-category shape checks -------------------------------------
        if cat == "loop":
            seam = abs(float(x[-1]) - float(x[0]))
            p99 = float(np.percentile(np.abs(np.diff(x)), 99))
            if seam > max(3.0 * p99, 0.005):
                problems.append(f"{rel}: loop wrap discontinuity {seam:.4f} vs p99 {p99:.4f}")
        else:
            if abs(float(x[-1])) > 0.02:
                problems.append(f"{rel}: tail {x[-1]:.3f} not faded to silence")
            norm = env / strms if strms > 0 else env
            tail_db = 20 * np.log10(max(float(np.mean(norm[-max(1, len(norm) // 6):])), 1e-6))
            if tail_db > -10.0:
                problems.append(f"{rel}: does not decay (tail {tail_db:.1f} dB) - sounds like a hum")

        if cat == "impact" and t80 > 35.0:
            problems.append(f"{rel}: impact attack {t80:.0f} ms too slow")
        if cat == "sweep" and t80 < 30.0:
            problems.append(f"{rel}: expected a swept attack, got {t80:.0f} ms")
        if cat == "fast" and t80 > 110.0:
            problems.append(f"{rel}: should start promptly, {t80:.0f} ms")
        if cat in ("impact", "sweep") and crest < 4.0:
            problems.append(f"{rel}: crest {crest:.1f} dB, brickwalled")

    print()
    if problems:
        print(f"FAIL - {len(problems)} problem(s) across {len(files)} files:")
        for p in problems:
            print("  -", p)
        return 1

    print(f"PASS - {len(files)} files, all checks ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
