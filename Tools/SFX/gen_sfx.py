"""Generate the full combat SFX library for ActionDemo.

Design notes
------------
* Everything is synthesized from noise and oscillators - no external samples,
  so the whole library is licence-clean and reproducible.
* Each character family gets a *voice*: Boris is deep and heavy, Crunch is
  metallic and mechanical, Wraith is electric and bright, the player is
  balanced and readable.
* Levels are set by short-term RMS (a loudness proxy), not by peak, then a
  soft ceiling only shaves the transient tips. A full-range compressor is
  deliberately avoided - it rebuilt the decay tail of every impact and
  flattened the authored envelope.
* Looping buffers crossfade the tail into the head so the wrap point joins two
  samples that were adjacent in the source.

Output: <project>/GeneratedSFX/<group>/<name>.wav  (48 kHz, mono, 16-bit)
        <project>/GeneratedSFX/_manifest.csv  (file -> category, level, target)

Run with the bundled Python (numpy required):
    python gen_sfx.py
"""
import math
import os
import wave

import numpy as np

SR = 48000
PROJECT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                        "..", ".."))
OUT_DIR = os.path.join(PROJECT, "GeneratedSFX")

rng = np.random.default_rng(20261120)


# ============================================================================
# primitives
# ============================================================================
def tvec(dur):
    return np.arange(int(SR * dur)) / SR


def noise(n, seed=None):
    r = np.random.default_rng(seed) if seed is not None else rng
    return r.standard_normal(n)


def rms(x):
    return float(np.sqrt(np.mean(np.square(x)))) if len(x) else 0.0


def short_term_rms(x, win_ms=50.0):
    """Max RMS over a sliding window - the loudness proxy used for leveling."""
    n = max(1, int(SR * win_ms / 1000.0))
    if len(x) <= n:
        return rms(x)
    c = np.cumsum(np.concatenate([[0.0], x ** 2]))
    sums = c[n:] - c[:-n]
    return float(np.sqrt(np.max(sums) / n))


def env_exp(n, attack=0.004, decay=None, power=1.0):
    """Attack ramp then exponential decay."""
    t = np.arange(n) / SR
    a = np.clip(t / max(attack, 1e-5), 0.0, 1.0)
    d = decay if decay is not None else (n / SR) * 0.30
    return a * np.exp(-t / max(d, 1e-5)) ** power


def env_adsr(n, a=0.005, d=0.05, s=0.6, r=0.2):
    t = np.arange(n) / SR
    sus = a + d
    rel = max(n / SR - r, sus)
    e = np.empty(n)
    for i, x in enumerate(t):
        if x < a:
            e[i] = x / a
        elif x < sus:
            e[i] = 1.0 - (1.0 - s) * (x - a) / max(d, 1e-6)
        elif x < rel:
            e[i] = s
        else:
            e[i] = s * max(0.0, 1.0 - (x - rel) / max(r, 1e-6))
    return e


def sweep_sine(freq_fn, dur, phase0=0.0):
    """Sine whose instantaneous frequency follows freq_fn(t)."""
    t = tvec(dur)
    f = np.asarray([freq_fn(x) for x in t])
    return np.sin(2.0 * math.pi * np.cumsum(f) / SR + phase0)


def fit(x, n):
    if len(x) >= n:
        return x[:n]
    return np.pad(x, (0, n - len(x)))


def mix(*parts, n=None):
    """Plain summation of already-gain-staged parts."""
    n = n or max(len(p) for p in parts)
    out = np.zeros(n)
    for p in parts:
        out += fit(p, n)
    return out


def bmix(*parts, n=None):
    """Mix (signal, weight) pairs, each pre-normalized to equal RMS.

    Plain summation lets low bands dominate because a given amplitude carries
    far more power at low frequency; equal-RMS weighting makes the weights map
    to perceived loudness instead.
    """
    n = n or max(len(p[0]) for p in parts)
    out = np.zeros(n)
    for sig, weight in parts:
        if weight <= 0.0:
            continue
        s = fit(sig, n)
        r = rms(s)
        if r < 1e-9:
            continue
        out += s / r * weight
    return out


def fades(x, head_ms=1.0, tail_ms=8.0):
    x = x.copy()
    n = min(len(x), int(SR * head_ms / 1000.0))
    if n > 1:
        x[:n] *= np.linspace(0.0, 1.0, n)
    n = min(len(x), int(SR * tail_ms / 1000.0))
    if n > 1:
        x[-n:] *= np.linspace(1.0, 0.0, n)
    return x


# ============================================================================
# filtering
# ============================================================================
def stft_bandpass(x, center_fn, bw=0.55, nfft=1024, hop=256):
    """Time-varying gaussian band-pass; center_fn takes seconds."""
    win = np.hanning(nfft)
    n = len(x)
    out = np.zeros(n + nfft)
    norm = np.zeros(n + nfft)
    freqs = np.fft.rfftfreq(nfft, 1.0 / SR)
    for start in range(0, n, hop):
        seg = x[start:start + nfft]
        if len(seg) < nfft:
            seg = np.pad(seg, (0, nfft - len(seg)))
        spec = np.fft.rfft(seg * win)
        c = max(center_fn((start + nfft * 0.5) / SR), 30.0)
        gain = np.exp(-0.5 * ((freqs - c) / max(c * bw, 40.0)) ** 2)
        y = np.fft.irfft(spec * gain, nfft) * win
        out[start:start + nfft] += y
        norm[start:start + nfft] += win ** 2
    norm[norm < 1e-6] = 1.0
    return (out / norm)[:n]


def static_filter(x, gain_fn):
    n = len(x)
    spec = np.fft.rfft(x)
    freqs = np.fft.rfftfreq(n, 1.0 / SR)
    return np.fft.irfft(spec * gain_fn(freqs), n)


def lowpass(fc, order=2):
    return lambda f: 1.0 / np.sqrt(1.0 + (f / fc) ** (2 * order))


def highpass(fc, order=2):
    return lambda f: 1.0 / np.sqrt(1.0 + (fc / np.maximum(f, 1e-3)) ** (2 * order))


def bandpass_gain(fc, bw=0.5):
    return lambda f: np.exp(-0.5 * ((f - fc) / (fc * bw)) ** 2)


def chain(*fns):
    def g(f):
        out = np.ones_like(f)
        for fn in fns:
            out = out * fn(f)
        return out
    return g


# ============================================================================
# building blocks
# ============================================================================
def click(n_sec=0.006, amp=0.7, seed=None, bright=1.0):
    n = int(SR * n_sec)
    x = noise(n, seed) * np.exp(-np.arange(n) / (n * 0.22))
    return static_filter(x, highpass(2600 * bright)) * amp


def thump(f_start, f_end, dur, amp=0.9):
    env = env_exp(int(SR * dur), attack=0.002, decay=dur * 0.28)
    return sweep_sine(lambda t: f_start * (f_end / f_start) ** (t / dur), dur) * env * amp


def crackles(dur, density=90, amp=0.28, seed=7, bright=1.0):
    """Random debris ticks scattered over dur."""
    r = np.random.default_rng(seed)
    n = int(SR * dur)
    out = np.zeros(n)
    for _ in range(int(density * dur)):
        pos = int(r.uniform(0, max(1, n - 400)))
        ln = int(r.uniform(60, 420))
        seg = noise(ln, int(r.integers(1, 100000))) * np.exp(-np.arange(ln) / (ln * 0.3))
        seg = static_filter(seg, highpass(1400 * bright))
        out[pos:pos + ln] += seg * r.uniform(0.3, 1.0) * amp
    return out


def metallic(n, base=180.0, partials=6, stretch=1.7, decay=0.10, seed=None, jitter=0.02):
    """Inharmonic partial stack - the basis of every 'metal' timbre."""
    r = np.random.default_rng(seed if seed is not None else 1)
    t = np.arange(n) / SR
    out = np.zeros(n)
    for k in range(1, partials + 1):
        ratio = k * (1.0 + stretch * (k - 1) * 0.35)
        f = base * ratio * (1.0 + r.uniform(-jitter, jitter))
        if f > SR * 0.45:
            break
        env = np.exp(-t / max(decay / (0.6 + 0.25 * k), 1e-4))
        out += np.sin(2 * math.pi * f * t) * env / k ** 0.9
    return out


def buzz(n, f0=110.0, harmonics=10, rolloff=1.15):
    """Sawtooth-ish harmonic stack for electric/mechanical texture."""
    out = np.zeros(n)
    t = np.arange(n) / SR
    for k in range(1, harmonics + 1):
        if f0 * k > SR * 0.45:
            break
        out += np.sin(2 * math.pi * f0 * k * t) / k ** rolloff
    return out


# ============================================================================
# leveling / output
# ============================================================================
def level_to(x, target_strms_db=-13.0, peak_ceiling_db=-1.0):
    """Level by short-term RMS, then soft-ceiling only the transient tips.

    Not a full-range compressor: leveling by short-term RMS keeps the authored
    attack/decay envelope intact, which is what makes a hit read as a hit.
    """
    s = short_term_rms(x)
    if s < 1e-9:
        return x
    x = x * (10.0 ** (target_strms_db / 20.0) / s)
    ceiling = 10.0 ** (peak_ceiling_db / 20.0)
    if float(np.max(np.abs(x))) > ceiling:
        knee = ceiling * 0.7
        a = np.abs(x)
        over = a > knee
        y = x.copy()
        y[over] = np.sign(x[over]) * (knee + (ceiling - knee) *
                                      np.tanh((a[over] - knee) / (ceiling - knee)))
        x = y
    return x


def loopify(x, fade_ms=90.0):
    """Seamless loop via an equal-power crossfade of the tail into the head.

    Blending tail->head makes y[0] continue from where the old tail was, so
    wrapping y[-1] -> y[0] joins source samples that were adjacent. Blending
    head->tail instead would place the discontinuity inside the buffer.
    """
    n = int(SR * fade_ms / 1000.0)
    if n * 2 >= len(x):
        return x
    head = x[:n].copy()
    tail = x[-n:].copy()
    half = np.linspace(0.0, 1.0, n)
    y = x[:-n].copy()
    y[:n] = head * np.sin(half * math.pi * 0.5) + tail * np.cos(half * math.pi * 0.5)
    return y


def write_wav(rel_path, x, target_strms_db=-13.0, peak_ceiling_db=-1.0, loop=False):
    x = np.nan_to_num(x)
    x = level_to(x, target_strms_db, peak_ceiling_db)
    if loop:
        x = loopify(x, fade_ms=90.0)
        x = level_to(x, target_strms_db, peak_ceiling_db)
    else:
        x = fades(x)
        x = level_to(x, target_strms_db, peak_ceiling_db)

    path = os.path.join(OUT_DIR, rel_path + ".wav")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    data = np.clip(x, -1.0, 1.0)
    pcm = (data * 32767.0).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    return len(x) / SR, float(np.max(np.abs(data))), short_term_rms(data)


# ============================================================================
# timbre voices
# ============================================================================
# A voice scales the shared designs so each family reads as a different body.
VOICES = {
    "player": dict(pitch=1.00, bright=1.00, heavy=1.00, metal=0.00, electric=0.00),
    "boris":  dict(pitch=0.62, bright=0.55, heavy=1.45, metal=0.10, electric=0.00),
    "crunch": dict(pitch=0.78, bright=0.92, heavy=1.25, metal=1.00, electric=0.30),
    "wraith": dict(pitch=1.22, bright=1.45, heavy=0.80, metal=0.35, electric=1.00),
    "enemy":  dict(pitch=0.90, bright=0.95, heavy=1.05, metal=0.20, electric=0.00),
    "common": dict(pitch=1.00, bright=1.00, heavy=1.00, metal=0.15, electric=0.40),
}


def vp(name, key):
    return VOICES[name][key]


# ============================================================================
# shared designs (all take a voice name)
# ============================================================================
def swing(dur, f_lo, f_hi, body=0.5, seed=1, voice="player"):
    """Air-cut whoosh: band sweeps up then down, plus a little low body."""
    b = vp(voice, "bright")
    pitch = vp(voice, "pitch")
    f_lo *= pitch
    f_hi *= pitch * b
    n = int(SR * dur)
    src = noise(n, seed)
    peak_t = dur * 0.42

    def center(t):
        if t < peak_t:
            return f_lo * (f_hi / f_lo) ** (t / peak_t)
        k = (t - peak_t) / max(dur - peak_t, 1e-4)
        return f_hi * (f_lo * 1.15 / f_hi) ** k

    band = stft_bandpass(src, center, bw=0.6) * env_exp(n, dur * 0.30, dur * 0.26)
    body_tone = stft_bandpass(noise(n, seed + 99), lambda t: center(t) * 0.34, bw=0.32)
    body_tone *= env_exp(n, dur * 0.34, dur * 0.20)
    air = static_filter(noise(n, seed + 7), highpass(f_hi * 1.4))
    air *= env_exp(n, dur * 0.30, dur * 0.14)
    return bmix((band, 1.0), (body_tone, body * 0.7), (air, 0.30), n=n)


def slash_impact(seed=3, bright=1.0, weight=1.0):
    """Blade-on-flesh/metal: sharp transient + bright burst + low push."""
    dur = 0.30
    n = int(SR * dur)
    c = click(0.007, 0.85 * bright, seed)
    burst = static_filter(noise(n, seed + 1), chain(highpass(900 * bright), lowpass(9000)))
    burst *= env_exp(n, 0.0015, 0.045)
    low = thump(150, 62, 0.16, 0.75 * weight)
    wet = static_filter(noise(n, seed + 2), bandpass_gain(2400 * bright, 0.7))
    wet *= env_exp(n, 0.003, 0.08)
    return bmix((burst, 1.0), (fit(low, n), 0.75 * weight),
                (wet, 0.55), (fit(c, n), 0.45), n=n)


def blunt_impact(seed=11, heavy=1.0, voice="player"):
    """Fist/body hit: sub boom + mid crack + grit (+ metal ring for Crunch)."""
    pitch = vp(voice, "pitch")
    metal = vp(voice, "metal")
    dur = 0.45 * max(0.9, heavy ** 0.5)
    n = int(SR * dur)
    boom = mix(thump(115 * pitch, 42 * pitch, 0.30, heavy),
               thump(72 * pitch, 38 * pitch, 0.40, 0.7 * heavy))
    crack = static_filter(noise(n, seed),
                          chain(lowpass(2600 * vp(voice, "bright")), highpass(220)))
    crack *= env_exp(n, 0.002, 0.075)
    grit = static_filter(noise(n, seed + 9), bandpass_gain(700, 0.9))
    grit *= env_exp(n, 0.004, 0.16)
    clang = metallic(n, 240 * pitch, 5, 1.9, 0.12, seed + 21) if metal > 0 else np.zeros(n)
    return bmix((crack, 1.0), (fit(boom, n), 0.85 * heavy),
                (grit, 0.45), (fit(click(0.006, 0.6, seed + 5), n), 0.40),
                (clang, 0.55 * metal), n=n)


def wall_impact(seed=21, voice="player"):
    """Dull thud for a projectile or body hitting geometry."""
    pitch = vp(voice, "pitch")
    n = int(SR * 0.30)
    body = static_filter(noise(n, seed + 1), chain(lowpass(1700), highpass(150)))
    body *= env_exp(n, 0.002, 0.055)
    dull = thump(95 * pitch, 55 * pitch, 0.13, 0.55)
    return bmix((body, 1.0), (fit(dull, n), 0.70),
                (fit(click(0.005, 0.55, seed), n), 0.40), n=n)


def energy_muzzle(dur=0.32, seed=31, bright=1.0, electric=0.0):
    """Rising chirp + air sweep: a projectile leaving the barrel."""
    n = int(SR * dur)
    chirp = sweep_sine(lambda t: 260 * bright * (7.0 ** (t / dur)), dur) * env_exp(n, 0.004, 0.055)
    chirp2 = sweep_sine(lambda t: 520 * bright * (5.5 ** (t / dur)), dur, 1.1) * env_exp(n, 0.004, 0.040)
    air = stft_bandpass(noise(n, seed), lambda t: 900 * bright * (5.0 ** (t / dur)), bw=0.7)
    air *= env_exp(n, 0.003, 0.05)
    sub = thump(140, 70, 0.10, 0.5)
    ring = buzz(n, 140 * bright, 8) * env_exp(n, 0.004, 0.05) if electric > 0 else np.zeros(n)
    return bmix((chirp, 1.0), (chirp2, 0.55), (air, 0.85),
                (fit(sub, n), 0.55), (ring, 0.30 * electric), n=n)


def energy_hit(dur=0.34, seed=41, bright=1.0, electric=0.0):
    """Descending zap + fizz + sparks: an energy round connecting."""
    n = int(SR * dur)
    zap = sweep_sine(lambda t: 2200 * bright * (0.30 ** (t / dur)), dur) * env_exp(n, 0.001, 0.035)
    fizz = static_filter(noise(n, seed), chain(highpass(2600), lowpass(13000)))
    fizz *= env_exp(n, 0.001, 0.055)
    spark = crackles(dur, 140, 0.35, seed + 3, bright)
    body = thump(180, 75, 0.14, 0.6)
    arc = buzz(n, 220 * bright, 12) * env_exp(n, 0.002, 0.045) if electric > 0 else np.zeros(n)
    return bmix((fizz, 0.85), (zap, 1.0), (spark, 0.55),
                (fit(body, n), 0.75), (arc, 0.35 * electric), n=n)


def explosion(dur=0.95, seed=51, size=1.0):
    """Sub drop + broadband blast + rumble + debris + air snap."""
    n = int(SR * dur)
    sub = mix(thump(78, 33, 0.45 * size, 1.0), thump(58, 28, 0.65 * size, 0.6))
    blast = stft_bandpass(noise(n, seed), lambda t: 2200 * (0.10 ** (t / dur)), bw=0.85)
    blast *= env_exp(n, 0.004, 0.20 * size)
    rumble = static_filter(noise(n, seed + 1), chain(lowpass(420), highpass(40)))
    rumble *= env_exp(n, 0.02, 0.38 * size)
    deb = crackles(dur, 110, 0.30, seed + 2) * env_exp(n, 0.02, 0.30)
    air = static_filter(noise(n, seed + 4), highpass(5000)) * env_exp(n, 0.002, 0.10)
    return bmix((blast, 1.0), (rumble, 0.85), (deb, 0.50),
                (air, 0.35), (fit(sub, n), 0.80), n=n)


def hit_react(dur=0.22, seed=81, heavy=False, voice="player"):
    """Flesh impact for taking a hit (no voice - that layer is the VO pack)."""
    pitch = vp(voice, "pitch")
    n = int(SR * dur)
    slap = static_filter(noise(n, seed),
                         chain(bandpass_gain((1100 if not heavy else 780) * vp(voice, "bright"), 0.75),
                               lowpass(8000)))
    slap *= env_exp(n, 0.0015, dur * 0.20)
    body = thump((190 if not heavy else 130) * pitch, 70, dur * 0.6, 0.8 if heavy else 0.5)
    return bmix((slap, 1.0), (fit(click(0.006, 0.55 if not heavy else 0.7, seed + 1), n), 0.45),
                (fit(body, n), 0.85 if heavy else 0.55), n=n)


def knockdown(dur=0.70, seed=91, voice="player"):
    """Armour slam then settling dust."""
    n = int(SR * dur)
    impact = blunt_impact(seed, 1.05, voice)
    pitch = vp(voice, "pitch")
    armor = mix(*[sweep_sine(lambda t, f=f: f * (0.92 ** (t / dur)), dur, f % 2)
                  for f in (420 * pitch, 630 * pitch, 910 * pitch, 1290 * pitch)])
    armor *= env_exp(n, 0.003, 0.10)
    dust = static_filter(noise(n, seed + 2), chain(lowpass(900), highpass(120)))
    dust *= env_exp(n, 0.01, 0.22)
    return bmix((impact, 1.0), (armor, 0.30), (dust, 0.30), n=n)


def knockup(dur=0.45, seed=101, voice="player"):
    """Rising sweep: being launched off the ground."""
    pitch = vp(voice, "pitch")
    n = int(SR * dur)
    rise = stft_bandpass(noise(n, seed), lambda t: 320 * pitch * (6.5 ** (t / dur)), bw=0.65)
    rise *= env_exp(n, 0.02, 0.16)
    lift = sweep_sine(lambda t: 180 * pitch * (3.2 ** (t / dur)), dur) * env_exp(n, 0.03, 0.18)
    return bmix((rise, 1.0), (lift, 0.35), n=n)


def get_up(dur=0.55, seed=103, voice="player"):
    """Cloth/shift rustle with a small effort push."""
    n = int(SR * dur)
    rustle = static_filter(noise(n, seed),
                           chain(bandpass_gain(1500 * vp(voice, "bright"), 1.1), lowpass(9000)))
    rustle *= env_adsr(n, 0.05, 0.10, 0.45, 0.25)
    push = thump(150 * vp(voice, "pitch"), 90, 0.10, 0.30)
    push = np.concatenate([np.zeros(int(SR * 0.16)), push])[:n]
    return bmix((rustle, 1.0), (push, 0.45), n=n)


def death_sfx(dur=0.95, seed=111, voice="player"):
    """Body drop: air leaving, low groan timbre, weight hitting ground."""
    pitch = vp(voice, "pitch")
    n = int(SR * dur)
    groan = sweep_sine(lambda t: 150 * pitch * (0.55 ** (t / dur)), dur) * env_exp(n, 0.03, 0.30)
    breath = stft_bandpass(noise(n, seed), lambda t: 700 * (0.30 ** (t / dur)), bw=0.8)
    breath *= env_exp(n, 0.05, 0.28)
    drop = thump(120 * pitch, 48 * pitch, 0.50, 0.85)
    drop = np.concatenate([np.zeros(int(SR * 0.30)), drop])[:n]
    rattle = static_filter(noise(n, seed + 3), bandpass_gain(2200, 0.8)) * env_exp(n, 0.15, 0.22)
    return bmix((breath, 1.0), (groan, 0.55), (drop, 0.75), (rattle, 0.18), n=n)


def dodge(dur=0.28, seed=141, voice="player"):
    """Short cloth+air roll without the magic sparkle."""
    pitch = vp(voice, "pitch")
    n = int(SR * dur)
    air = stft_bandpass(noise(n, seed), lambda t: 420 * pitch * (2.6 ** (t / dur)), bw=0.75)
    air *= env_exp(n, 0.015, 0.09)
    cloth = static_filter(noise(n, seed + 1), bandpass_gain(2400, 1.0)) * env_exp(n, 0.01, 0.06)
    land = thump(110 * pitch, 65, 0.09, 0.30)
    return bmix((air, 1.0), (cloth, 0.40), (fit(land, n), 0.35), n=n)


def perfect_dodge(dur=0.80, seed=151):
    """Reverse swell into a time-stop snap, then a decaying tail."""
    n = int(SR * dur)
    peak_at = 0.28
    swl = static_filter(noise(n, seed), chain(highpass(1600), lowpass(11000)))
    ramp = np.clip(np.arange(n) / (SR * peak_at), 0, 1) ** 2.0
    decay = np.exp(-np.maximum(np.arange(n) / SR - peak_at, 0.0) / 0.30)
    swl *= ramp * decay
    tone = sweep_sine(lambda t: 900 * (0.35 ** (t / dur)), dur)
    tone *= np.exp(-np.maximum(np.arange(n) / SR - peak_at, 0.0) / 0.18)
    tone *= np.clip(np.arange(n) / (SR * 0.06), 0, 1)
    at = int(SR * peak_at)
    snap = np.zeros(n)
    c = click(0.010, 0.5, seed + 1)
    snap[at:at + len(c)] = c[:max(0, n - at)]
    loww = np.zeros(n)
    t = thump(200, 75, 0.30, 0.5)
    loww[at:at + len(t)] = t[:max(0, n - at)]
    return bmix((swl, 1.0), (tone, 0.50), (snap, 0.55), (loww, 0.70), n=n)


def drink(dur=0.75, seed=131):
    """Two soft swallows and a shimmer - matches the potion animation beat."""
    n = int(SR * dur)
    out = np.zeros(n)
    for i, at in enumerate((0.05, 0.34)):
        gulp = thump(320 - i * 30, 180, 0.10, 0.55)
        s = int(SR * at)
        out[s:s + len(gulp)] += gulp[:max(0, n - s)]
    tone = mix(*[sweep_sine(lambda t, f=f: f * (1.0 + 0.006 * math.sin(2 * math.pi * 5 * t)),
                            dur, f % 4) for f in (523.25, 659.25, 783.99, 1046.5)])
    tone *= env_exp(n, 0.12, 0.30)
    sparkle = static_filter(noise(n, seed), highpass(4200)) * env_exp(n, 0.10, 0.28)
    return bmix((out, 1.0), (tone, 0.55), (sparkle, 0.18), n=n)


def revive(dur=1.10, seed=121):
    """Rising chord + shimmer: back on your feet."""
    n = int(SR * dur)
    chord = mix(*[sweep_sine(lambda t, f=f: f * (1.0 + 0.55 * (t / dur)), dur, f % 4)
                  for f in (330.0, 495.0, 660.0, 990.0)])
    chord *= env_exp(n, 0.10, 0.42)
    shimmer = static_filter(noise(n, seed), chain(highpass(3000), lowpass(12000)))
    shimmer *= env_exp(n, 0.18, 0.34)
    swell = sweep_sine(lambda t: 220 * (3.0 ** (t / dur)), dur) * env_exp(n, 0.14, 0.30)
    return bmix((chord, 1.0), (shimmer, 0.30), (swell, 0.45), n=n)


def weapon_switch(dur=0.55, seed=141, tint_hz=0.0):
    """Blade spin-up + lock click; tint_hz shifts the confirming tone."""
    n = int(SR * dur)
    swipe = stft_bandpass(noise(n, seed), lambda t: 500 * (8.0 ** (t / dur)), bw=0.7)
    swipe *= env_exp(n, 0.02, 0.14)
    tone = sweep_sine(lambda t: 240 * (9.0 ** (t / dur)), dur) * env_exp(n, 0.01, 0.12)
    lock_f = 1320.0 if tint_hz <= 0 else tint_hz
    lock = sweep_sine(lambda t: lock_f * (0.98 ** (t / dur)), dur) * env_exp(n, 0.004, 0.10)
    lock = np.concatenate([np.zeros(int(SR * 0.22)), lock])[:n]
    return bmix((swipe, 1.0), (tone, 0.35), (lock, 0.28), n=n)


def charge_loop(dur=1.20, seed=61):
    """Sustained charge drone with tremolo hiss - loops seamlessly."""
    n = int(SR * dur)
    t = tvec(dur)
    drone = (sweep_sine(lambda x: 92.0 + 5.0 * math.sin(2 * math.pi * 1.2 * x), dur, 0.2)
             + sweep_sine(lambda x: 184.0 + 9.0 * math.sin(2 * math.pi * 1.2 * x + 0.7), dur, 1.7) * 0.45
             + sweep_sine(lambda x: 276.0 + 12.0 * math.sin(2 * math.pi * 0.6 * x), dur, 2.9) * 0.26
             + sweep_sine(lambda x: 552.0 + 20.0 * math.sin(2 * math.pi * 0.5 * x), dur, 4.1) * 0.14)
    hiss = static_filter(noise(n, seed), chain(highpass(1800), lowpass(7500)))
    hiss *= 0.55 + 0.45 * np.sin(2 * math.pi * 3.0 * t)
    flicker = sweep_sine(lambda x: 640.0 * (1.0 + 0.12 * math.sin(2 * math.pi * 4.0 * x)), dur, 0.9)
    whine = sweep_sine(lambda x: 1240.0 * (1.0 + 0.02 * math.sin(2 * math.pi * 2.0 * x)), dur, 2.2)
    x = bmix((drone, 1.0), (hiss, 0.75), (flicker, 0.35), (whine, 0.22), n=n)
    return x * env_adsr(n, a=0.08, d=0.10, s=0.92, r=0.08)


def charge_max(dur=0.75, seed=71):
    """Bright ping + shimmer swell marking a full charge."""
    n = int(SR * dur)
    ping = sweep_sine(lambda t: 1500 * (1.55 ** min(t / 0.05, 1.0)) * (0.55 ** (t / dur)), dur)
    ping *= env_exp(n, 0.002, 0.09)
    shimmer = mix(*[sweep_sine(lambda t, f=f: f * (1.0 + 0.02 * math.sin(2 * math.pi * 6 * t)),
                               dur, f % 3) for f in (1180.0, 1760.0, 2640.0)])
    shimmer *= env_exp(n, 0.006, 0.16)
    swell = static_filter(noise(n, seed), highpass(2200))
    swell *= np.clip(np.arange(n) / (SR * 0.30), 0, 1) * np.exp(-np.arange(n) / (SR * 0.20))
    return bmix((ping, 1.0), (shimmer, 0.35), (swell, 0.40),
                (fit(thump(180, 90, 0.20, 0.35), n), 0.45), n=n)


def sword_wave(dur=0.60, seed=161):
    """Projected blade arc: rising airy slice with a bright leading edge."""
    n = int(SR * dur)
    slice_ = stft_bandpass(noise(n, seed),
                           lambda t: 700 * (5.5 ** min(t / (dur * 0.55), 1.0)), bw=0.55)
    slice_ *= env_exp(n, 0.02, 0.18)
    edge = static_filter(noise(n, seed + 1), chain(highpass(4200), lowpass(14000)))
    edge *= env_exp(n, 0.01, 0.10)
    tone = sweep_sine(lambda t: 420 * (4.2 ** (t / dur)), dur) * env_exp(n, 0.02, 0.14)
    return bmix((slice_, 1.0), (edge, 0.45), (tone, 0.35), n=n)


def shockwave(dur=0.85, seed=171):
    """Radial ground burst: low push + expanding air."""
    n = int(SR * dur)
    push = mix(thump(90, 40, 0.45, 1.0), thump(64, 30, 0.62, 0.6))
    air = stft_bandpass(noise(n, seed),
                        lambda t: 400 * (4.0 ** min(t / (dur * 0.6), 1.0)), bw=0.8)
    air *= env_exp(n, 0.01, 0.24)
    ring = mix(*[sweep_sine(lambda t, f=f: f * (1.6 ** (t / dur)), dur, f % 2)
                 for f in (180.0, 270.0, 405.0)]) * env_exp(n, 0.02, 0.20)
    return bmix((air, 1.0), (fit(push, n), 0.85), (ring, 0.30), n=n)


def cone_roar(dur=0.85, seed=181):
    """Boris cone shout: low roar with a broadening band."""
    n = int(SR * dur)
    roar = stft_bandpass(noise(n, seed),
                         lambda t: 260 * (3.4 ** min(t / (dur * 0.6), 1.0)), bw=0.6)
    roar *= env_exp(n, 0.05, 0.24)
    sub = sweep_sine(lambda t: 66 * (1.35 ** (t / dur)), dur) * env_exp(n, 0.05, 0.26)
    rasp = static_filter(noise(n, seed + 1), bandpass_gain(900, 0.9)) * env_exp(n, 0.06, 0.20)
    return bmix((roar, 1.0), (sub, 0.65), (rasp, 0.45), n=n)


def strike_launch(dur=0.55, seed=191):
    """Hovering projectile committing to its dive."""
    n = int(SR * dur)
    launch = stft_bandpass(noise(n, seed), lambda t: 400 * (6.0 ** (t / dur)), bw=0.65)
    launch *= env_exp(n, 0.008, 0.15)
    punch = thump(200, 55, 0.28, 0.9)
    punch = np.concatenate([np.zeros(int(SR * 0.02)), punch])[:n]
    tail = static_filter(noise(n, seed + 2), highpass(2600)) * env_exp(n, 0.02, 0.18)
    return bmix((launch, 1.0), (punch, 0.75), (tail, 0.30), n=n)


def projectile_whiz(dur=0.35, seed=201, f0=1800.0):
    """Doppler-ish flyby for passing rounds."""
    n = int(SR * dur)
    mid = dur * 0.5
    band = stft_bandpass(noise(n, seed),
                         lambda t: f0 * (1.0 - 0.55 * abs(t - mid) / mid) + 300, bw=0.5)
    env = np.exp(-((np.arange(n) / SR - mid) ** 2) / (2 * (dur * 0.20) ** 2))
    return bmix((band * env, 1.0), n=n)


def metal_clang(dur=0.55, seed=211, base=190.0):
    """Standalone metallic ring for armoured impacts."""
    n = int(SR * dur)
    ring = metallic(n, base, 7, 1.75, 0.16, seed) * env_exp(n, 0.001, 0.13)
    hit = static_filter(noise(n, seed + 1), chain(highpass(1400), lowpass(11000)))
    hit *= env_exp(n, 0.001, 0.030)
    low = thump(base * 0.6, base * 0.35, 0.12, 0.55)
    return bmix((ring, 1.0), (hit, 0.85), (fit(low, n), 0.55), n=n)


def boss_warning(dur=1.40, seed=221):
    """Telegraph sting for a wind-up: two rising pulses then a hover."""
    n = int(SR * dur)
    out = np.zeros(n)
    for i, at in enumerate((0.05, 0.45)):
        f = 300 + i * 120
        pulse = sweep_sine(lambda t, f=f: f * (1.8 ** min(t / 0.18, 1.0)), 0.42)
        pulse *= env_exp(int(SR * 0.42), 0.01, 0.12)
        s = int(SR * at)
        out[s:s + len(pulse)] += pulse[:max(0, n - s)]
    hover = buzz(n, 90, 8) * env_adsr(n, 0.20, 0.10, 0.30, 0.40)
    return bmix((out, 1.0), (hover, 0.35), n=n)


# ============================================================================
# build
# ============================================================================
def build():
    """Collect (relpath, buffer, target_strms_db, category, loop) for the set."""
    jobs = []

    def add(path, buf, target, cat, loop=False):
        jobs.append((path, buf, target, cat, loop))

    # ---------------- player: sword ------------------------------------
    add("Player/SFX_Player_Swing_Light_01", swing(0.34, 520, 2900, 0.45, 1, "player"), -20.0, "sweep")
    add("Player/SFX_Player_Swing_Light_02", swing(0.30, 610, 3300, 0.40, 2, "player"), -20.0, "sweep")
    add("Player/SFX_Player_Swing_Light_03", swing(0.38, 460, 2600, 0.50, 3, "player"), -20.0, "sweep")
    add("Player/SFX_Player_Swing_Light_04", swing(0.32, 560, 3100, 0.42, 4, "player"), -20.0, "sweep")
    add("Player/SFX_Player_Swing_Heavy_01", swing(0.62, 240, 1500, 0.85, 5, "player"), -17.0, "sweep")
    add("Player/SFX_Player_Swing_Heavy_02", swing(0.72, 200, 1250, 0.95, 6, "player"), -17.0, "sweep")
    add("Player/SFX_Player_Swing_Air", swing(0.40, 380, 2200, 0.60, 7, "player"), -18.5, "sweep")

    # ---------------- player: impacts ----------------------------------
    add("Player/SFX_Player_Impact_Slash_01", slash_impact(3, 1.00, 1.00), -14.5, "impact")
    add("Player/SFX_Player_Impact_Slash_02", slash_impact(4, 0.85, 1.15), -14.5, "impact")
    add("Player/SFX_Player_Impact_Slash_03", slash_impact(5, 1.15, 0.85), -14.5, "impact")
    add("Player/SFX_Player_Impact_Blunt", blunt_impact(11, 1.0, "player"), -13.5, "impact")

    # ---------------- player: abilities --------------------------------
    add("Player/SFX_Player_Wave_Cast", sword_wave(0.60, 161), -15.0, "fast")
    add("Player/SFX_Player_Shockwave", shockwave(0.85, 171), -12.5, "impact")
    add("Player/SFX_Player_Charge_Loop", charge_loop(1.20, 61), -19.0, "loop", loop=True)
    add("Player/SFX_Player_Charge_Max", charge_max(0.75, 71), -15.0, "impact")
    add("Player/SFX_Player_Dodge", dodge(0.28, 141, "player"), -19.0, "fast")
    add("Player/SFX_Player_PerfectDodge", perfect_dodge(0.80, 151), -16.5, "sustain")
    add("Player/SFX_Player_Drink", drink(0.75, 131), -19.0, "fast")
    add("Player/SFX_Player_Revive", revive(1.10, 121), -19.0, "fast")
    add("Player/SFX_Player_WeaponSwitch_Blue", weapon_switch(0.55, 141, 1180.0), -18.0, "fast")
    add("Player/SFX_Player_WeaponSwitch_White", weapon_switch(0.55, 142, 1470.0), -18.0, "fast")
    add("Player/SFX_Player_WeaponSwitch_Yellow", weapon_switch(0.55, 143, 1760.0), -18.0, "fast")

    # ---------------- player: reactions ---------------------------------
    add("Player/SFX_Player_Hit_Light_01", hit_react(0.20, 81, False, "player"), -17.5, "impact")
    add("Player/SFX_Player_Hit_Light_02", hit_react(0.22, 82, False, "player"), -17.5, "impact")
    add("Player/SFX_Player_Hit_Heavy", hit_react(0.30, 83, True, "player"), -15.5, "impact")
    add("Player/SFX_Player_Knockdown", knockdown(0.70, 91, "player"), -14.0, "impact")
    add("Player/SFX_Player_Knockup", knockup(0.45, 101, "player"), -16.0, "sustain")
    add("Player/SFX_Player_GetUp", get_up(0.55, 103, "player"), -21.0, "sustain")
    add("Player/SFX_Player_Death", death_sfx(0.95, 111, "player"), -14.0, "sustain")
    add("Player/SFX_Player_Death_Large", death_sfx(1.15, 112, "player"), -13.5, "sustain")
    add("Player/SFX_Player_Death_Knockdown", knockdown(0.80, 113, "player"), -14.0, "impact")

    # ---------------- generic enemy -------------------------------------
    add("Enemy/Common/SFX_Enemy_Swing_Light", swing(0.36, 400, 2100, 0.55, 21, "enemy"), -19.0, "sweep")
    add("Enemy/Common/SFX_Enemy_Swing_Heavy", swing(0.58, 230, 1400, 0.85, 22, "enemy"), -17.0, "sweep")
    add("Enemy/Common/SFX_Enemy_Hit_Light", hit_react(0.22, 23, False, "enemy"), -16.5, "impact")
    add("Enemy/Common/SFX_Enemy_Hit_Heavy", hit_react(0.30, 24, True, "enemy"), -15.0, "impact")
    add("Enemy/Common/SFX_Enemy_Death", death_sfx(0.90, 25, "enemy"), -14.5, "sustain")
    add("Enemy/Common/SFX_Enemy_Knockdown", knockdown(0.70, 26, "enemy"), -14.0, "impact")
    add("Enemy/Common/SFX_Enemy_Knockup", knockup(0.45, 27, "enemy"), -16.0, "sustain")
    add("Enemy/Common/SFX_Enemy_Ranged_Fire", energy_muzzle(0.30, 28, 1.0, 0.0), -17.0, "sustain")
    add("Enemy/Common/SFX_Enemy_Melee_Claw_Swipe", swing(0.30, 700, 3800, 0.35, 29, "enemy"), -19.5, "sweep")

    # ---------------- Area1: Boris (giant, deep) -------------------------
    # f_hi is scaled by pitch(0.62) * bright(0.55); keep the raw values high so
    # the resulting air cut still lands near 1 kHz instead of a 300 Hz rumble.
    add("Enemy/Area1_Boris/SFX_Boris_Swing_01", swing(0.78, 150, 3200, 1.00, 31, "boris"), -15.5, "sweep")
    add("Enemy/Area1_Boris/SFX_Boris_Swing_02", swing(0.90, 130, 2900, 1.10, 32, "boris"), -15.0, "sweep")
    add("Enemy/Area1_Boris/SFX_Boris_Impact_Fist", blunt_impact(33, 1.45, "boris"), -12.0, "impact")
    add("Enemy/Area1_Boris/SFX_Boris_Impact_Blade", slash_impact(34, 0.60, 1.60), -12.5, "impact")
    add("Enemy/Area1_Boris/SFX_Boris_Slam", shockwave(1.00, 35), -11.5, "impact")
    add("Enemy/Area1_Boris/SFX_Boris_Roar_Cone", cone_roar(0.85, 36), -13.0, "sustain")
    add("Enemy/Area1_Boris/SFX_Boris_Warning", boss_warning(1.40, 37), -16.0, "sustain")
    add("Enemy/Area1_Boris/SFX_Boris_Hit", hit_react(0.34, 38, True, "boris"), -14.5, "impact")
    add("Enemy/Area1_Boris/SFX_Boris_Hit_Light", hit_react(0.24, 39, False, "boris"), -16.5, "impact")
    add("Enemy/Area1_Boris/SFX_Boris_Death", death_sfx(1.15, 40, "boris"), -13.0, "sustain")
    add("Enemy/Area1_Boris/SFX_Boris_Knockdown", knockdown(0.85, 41, "boris"), -12.5, "impact")

    # ---------------- Area2: Crunch (mechanical, metal) ------------------
    add("Enemy/Area2_Crunch/SFX_Crunch_Punch_01", blunt_impact(51, 0.95, "crunch"), -13.5, "impact")
    add("Enemy/Area2_Crunch/SFX_Crunch_Punch_02", blunt_impact(52, 1.05, "crunch"), -13.5, "impact")
    add("Enemy/Area2_Crunch/SFX_Crunch_Punch_03", blunt_impact(53, 1.15, "crunch"), -13.5, "impact")
    add("Enemy/Area2_Crunch/SFX_Crunch_Heavy_Punch", blunt_impact(54, 1.45, "crunch"), -12.0, "impact")
    add("Enemy/Area2_Crunch/SFX_Crunch_Uppercut", metal_clang(0.50, 55, 260.0), -13.0, "impact")
    add("Enemy/Area2_Crunch/SFX_Crunch_GutPunch", blunt_impact(56, 1.25, "crunch"), -12.5, "impact")
    add("Enemy/Area2_Crunch/SFX_Crunch_Swing", swing(0.42, 300, 1700, 0.75, 57, "crunch"), -17.0, "sweep")
    add("Enemy/Area2_Crunch/SFX_Crunch_Dash", swing(0.75, 180, 1100, 1.00, 58, "crunch"), -15.5, "sweep")
    add("Enemy/Area2_Crunch/SFX_Crunch_Hook", metal_clang(0.65, 59, 150.0), -13.5, "impact")
    add("Enemy/Area2_Crunch/SFX_Crunch_Hit", hit_react(0.32, 60, True, "crunch"), -14.0, "impact")
    add("Enemy/Area2_Crunch/SFX_Crunch_Death", death_sfx(1.05, 61, "crunch"), -13.0, "sustain")
    add("Enemy/Area2_Crunch/SFX_Crunch_Knockdown", knockdown(0.80, 62, "crunch"), -12.5, "impact")

    # ---------------- Area2: Wraith (electric, bright) -------------------
    add("Enemy/Area2_Wraith/SFX_Wraith_Fire_01", energy_muzzle(0.30, 71, 1.25, 1.0), -16.0, "sustain")
    add("Enemy/Area2_Wraith/SFX_Wraith_Fire_02", energy_muzzle(0.24, 72, 1.55, 1.0), -16.5, "sustain")
    add("Enemy/Area2_Wraith/SFX_Wraith_Fire_Heavy", energy_muzzle(0.45, 73, 0.95, 1.0), -14.5, "sustain")
    add("Enemy/Area2_Wraith/SFX_Wraith_Explore_Middle", explosion(0.70, 74, 0.80), -13.0, "impact")
    add("Enemy/Area2_Wraith/SFX_Wraith_Explore_Remote", strike_launch(0.55, 75), -14.5, "impact")
    add("Enemy/Area2_Wraith/SFX_Wraith_Protect", energy_muzzle(0.55, 76, 1.15, 1.0), -16.0, "sustain")
    add("Enemy/Area2_Wraith/SFX_Wraith_Hit", hit_react(0.28, 77, True, "wraith"), -14.5, "impact")
    add("Enemy/Area2_Wraith/SFX_Wraith_Death", death_sfx(0.95, 78, "wraith"), -13.5, "sustain")
    add("Enemy/Area2_Wraith/SFX_Wraith_Knockdown", knockdown(0.75, 79, "wraith"), -13.0, "impact")
    add("Enemy/Area2_Wraith/SFX_Wraith_Teleport", energy_muzzle(0.50, 80, 1.30, 1.0), -15.0, "sustain")

    # ---------------- shared remote / world ------------------------------
    add("Common/SFX_Energy_Muzzle_01", energy_muzzle(0.32, 91, 1.00, 0.4), -16.5, "sustain")
    add("Common/SFX_Energy_Muzzle_02", energy_muzzle(0.32, 92, 0.82, 0.4), -16.5, "sustain")
    add("Common/SFX_Energy_Hit_01", energy_hit(0.34, 93, 1.00, 0.4), -15.0, "impact")
    add("Common/SFX_Energy_Hit_02", energy_hit(0.34, 94, 0.85, 0.4), -15.0, "impact")
    add("Common/SFX_Energy_Hit_Wall", wall_impact(95, "common"), -17.5, "impact")
    add("Common/SFX_Impact_Wall_Dull", wall_impact(96, "player"), -18.0, "impact")
    add("Common/SFX_Explosion_Small", explosion(0.55, 97, 0.55), -14.0, "impact")
    add("Common/SFX_Explosion_Medium", explosion(0.78, 98, 0.80), -13.0, "impact")
    add("Common/SFX_Explosion_Large", explosion(1.10, 99, 1.15), -11.5, "impact")
    add("Common/SFX_Projectile_Whiz", projectile_whiz(0.35, 100, 1800.0), -20.0, "sustain")
    add("Common/SFX_Metal_Clang", metal_clang(0.55, 101, 190.0), -14.5, "impact")
    add("Common/SFX_Strike_Launch", strike_launch(0.55, 102), -14.5, "impact")

    return jobs


def main():
    jobs = build()

    # wipe previous output so the folder always mirrors this script exactly;
    # hand-written docs (COVERAGE.md) are preserved
    if os.path.isdir(OUT_DIR):
        for root, _dirs, files in os.walk(OUT_DIR):
            for fn in files:
                if fn.endswith((".wav", ".csv", ".png")):
                    os.remove(os.path.join(root, fn))

    rows = []
    for rel, buf, target, cat, loop in jobs:
        dur, pk, s = write_wav(rel, buf, target, loop=loop)
        size = os.path.getsize(os.path.join(OUT_DIR, rel + ".wav"))
        rows.append((rel, cat, dur, pk, s, target, loop, size))

    with open(os.path.join(OUT_DIR, "_manifest.csv"), "w", encoding="utf-8") as f:
        f.write("file,category,duration_s,peak_db,strms_db,target_strms_db,loop,size_kb\n")
        for rel, cat, dur, pk, s, target, loop, size in rows:
            f.write(f"{rel}.wav,{cat},{dur:.3f},"
                    f"{20*math.log10(max(pk, 1e-9)):.1f},"
                    f"{20*math.log10(max(s, 1e-9)):.1f},"
                    f"{target:.1f},{'yes' if loop else 'no'},{size/1024:.1f}\n")

    total = sum(r[7] for r in rows)
    print(f"OUT_DIR {OUT_DIR}")
    print(f"{len(rows)} files, {total/1024/1024:.2f} MB")
    groups = {}
    for rel, *_rest, size in rows:
        groups.setdefault(rel.split("/")[0] if "/" in rel else "(root)", []).append(rel)
    print()
    for g in sorted(groups):
        print(f"  {g:<22} {len(groups[g]):>3} files")
    print()
    print(f"{'file':<52}{'dur':>7}{'peak':>7}{'strms':>7}{'KB':>8}")
    for rel, cat, dur, pk, s, target, loop, size in rows:
        print(f"{rel:<52}{dur:7.2f}{20*math.log10(max(pk,1e-9)):7.1f}"
              f"{20*math.log10(max(s,1e-9)):7.1f}{size/1024:8.1f}")


if __name__ == "__main__":
    main()
