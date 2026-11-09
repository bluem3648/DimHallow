"""Synthesizes the placeholder game audio (mono 16-bit WAV) with the standard library only.

Usage, with the Python that ships with the engine:
  "<UE>/Engine/Binaries/ThirdParty/Python3/Win64/python.exe" -I make_placeholder_sounds.py SourceAssets/Audio
Writes <root>/Items, <root>/UI and <root>/Music. Then run import_placeholder_sounds.py in the editor
(Cmd: py "<path>/import_placeholder_sounds.py") to reimport them into /Game/Audio.
The music WAVs are not committed because of their size; this script recreates them.
"""
import math
import os
import random
import struct
import sys
import wave

SR = 44100
TAU = 2 * math.pi
random.seed(7)


# ---------- helpers ----------
def silence(sec):
    return [0.0] * int(sec * SR)


def noise(sec):
    return [random.uniform(-1, 1) for _ in range(int(sec * SR))]


def sine(freq, sec, phase=0.0):
    n = int(sec * SR)
    w = TAU * freq / SR
    return [math.sin(phase + w * i) for i in range(n)]


def sweep(f0, f1, sec):
    n = int(sec * SR)
    out, ph = [], 0.0
    for i in range(n):
        f = f0 * (f1 / f0) ** (i / max(n - 1, 1))
        ph += TAU * f / SR
        out.append(math.sin(ph))
    return out


def env_exp(x, decay, attack=0.002):
    a = max(int(attack * SR), 1)
    return [s * (min(i / a, 1.0)) * math.exp(-i / (decay * SR)) for i, s in enumerate(x)]


def gain(x, g):
    return [s * g for s in x]


def mix(*tracks):
    n = max(len(t) for t in tracks)
    out = [0.0] * n
    for t in tracks:
        for i, s in enumerate(t):
            out[i] += s
    return out


def place(dst, src, at_sec, g=1.0):
    o = int(at_sec * SR)
    need = o + len(src)
    if need > len(dst):
        dst.extend([0.0] * (need - len(dst)))
    for i, s in enumerate(src):
        dst[o + i] += s * g
    return dst


def lowpass(x, cutoff):
    a = math.exp(-TAU * cutoff / SR)
    y, out = 0.0, []
    for s in x:
        y = (1 - a) * s + a * y
        out.append(y)
    return out


def highpass(x, cutoff):
    lp = lowpass(x, cutoff)
    return [s - l for s, l in zip(x, lp)]


def bandpass(x, f, q):
    # RBJ biquad band-pass (constant skirt gain)
    w0 = TAU * f / SR
    alpha = math.sin(w0) / (2 * q)
    b0, b1, b2 = alpha, 0.0, -alpha
    a0, a1, a2 = 1 + alpha, -2 * math.cos(w0), 1 - alpha
    b0, b1, b2, a1, a2 = b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0
    x1 = x2 = y1 = y2 = 0.0
    out = []
    for s in x:
        y = b0 * s + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, s, y1, y
        out.append(y)
    return out


def reverb(x, wet=0.25, length=1.2):
    # small Schroeder reverb: 4 combs + 2 allpasses
    tail = x + [0.0] * int(length * SR)
    combs = [(1557, 0.80), (1617, 0.79), (1491, 0.78), (1422, 0.77)]
    acc = [0.0] * len(tail)
    for d, fb in combs:
        buf = [0.0] * d
        idx = 0
        for i, s in enumerate(tail):
            y = buf[idx]
            buf[idx] = s + y * fb
            idx = (idx + 1) % d
            acc[i] += y * 0.25
    for d, g in [(225, 0.5), (556, 0.5)]:
        buf = [0.0] * d
        idx = 0
        for i, s in enumerate(acc):
            b = buf[idx]
            y = -s + b
            buf[idx] = s + b * g
            idx = (idx + 1) % d
            acc[i] = y
    return [d + w * wet for d, w in zip(tail, acc)]


def normalize(x, peak=0.9):
    m = max((abs(s) for s in x), default=1.0) or 1.0
    return [s * peak / m for s in x]


def fade(x, fin=0.003, fout=0.02):
    n = len(x)
    a, b = int(fin * SR), int(fout * SR)
    out = list(x)
    for i in range(min(a, n)):
        out[i] *= i / a
    for i in range(min(b, n)):
        out[n - 1 - i] *= i / b
    return out


def loopify(x, cross=1.5):
    """Crossfades the tail into the head so the clip loops without a click."""
    c = int(cross * SR)
    body, tail = x[:-c], x[-c:]
    for i in range(c):
        t = i / c
        body[i] = body[i] * math.sqrt(t) + tail[i] * math.sqrt(1 - t)
    return body


def write(path, x, peak=0.9):
    x = normalize(x, peak)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, s)) * 32767)) for s in x))
    print(f"{path}  {len(x) / SR:.2f}s")


def click(f=3200, decay=0.004, body=900, body_decay=0.012):
    tick = env_exp(bandpass(noise(0.03), f, 2.0), decay, 0.0005)
    thump = env_exp(sine(body, 0.05), body_decay, 0.0005)
    return mix(gain(tick, 1.0), gain(thump, 0.35))


# ---------- sounds ----------
def flashlight(on):
    # plastic switch: two quick clicks (press and latch), the "on" one a little brighter
    x = silence(0.18)
    place(x, click(3400 if on else 2600, 0.003, 1100 if on else 800), 0.0, 1.0)
    place(x, click(4200 if on else 2200, 0.002, 1500 if on else 700), 0.035, 0.6)
    return fade(reverb(x, 0.08, 0.15))


def shotgun_fire():
    n = noise(1.4)
    crack = env_exp(highpass(n, 1800), 0.025, 0.0005)
    blast = env_exp(lowpass(n, 1600), 0.16, 0.0008)
    thump = env_exp(sweep(140, 38, 0.6), 0.14, 0.001)
    tail = env_exp(lowpass(noise(1.4), 700), 0.45, 0.02)
    x = mix(gain(crack, 0.6), gain(blast, 1.0), gain(thump, 1.2), gain(tail, 0.25))
    return fade(reverb(x, 0.35, 1.4), 0.0005, 0.3)


def shotgun_dry():
    x = silence(0.15)
    place(x, click(2800, 0.003, 600, 0.01), 0.0)
    place(x, click(5000, 0.0015, 1800, 0.004), 0.012, 0.4)
    return fade(x)


def slide(sec, f0, f1):
    n = noise(sec)
    out = []
    for i, s in enumerate(n):
        t = i / len(n)
        out.append(s * math.sin(math.pi * t) ** 0.7)
    return bandpass(out, (f0 + f1) / 2, 1.5)


def shotgun_reload():
    x = silence(1.15)
    # shell pressed into the tube
    place(x, gain(slide(0.07, 2000, 3000), 0.5), 0.05)
    place(x, click(1800, 0.004, 420, 0.03), 0.12, 1.0)
    # pump back...
    place(x, gain(slide(0.12, 1200, 2400), 0.8), 0.48)
    place(x, click(2400, 0.005, 300, 0.05), 0.60, 1.2)
    # ...and forward
    place(x, gain(slide(0.10, 1500, 2800), 0.8), 0.72)
    place(x, click(3000, 0.004, 380, 0.04), 0.82, 1.4)
    return fade(reverb(x, 0.12, 0.3))


def item_pickup():
    x = silence(0.45)
    rustle = env_exp(bandpass(noise(0.25), 2600, 0.8), 0.07, 0.01)
    place(x, rustle, 0.0, 0.7)
    place(x, env_exp(sine(180, 0.15), 0.04, 0.002), 0.07, 0.8)
    place(x, click(2200, 0.003, 500, 0.02), 0.08, 0.5)
    return fade(reverb(x, 0.1, 0.2))


def medkit_bandage():
    # looping wrap: rustling fabric with periodic short rips
    sec = 2.4
    base = bandpass(noise(sec + 0.5), 3200, 0.7)
    out = []
    for i, s in enumerate(base):
        t = i / SR
        wob = 0.55 + 0.45 * math.sin(TAU * 1.25 * t) ** 2
        out.append(s * wob * 0.5)
    for at in (0.2, 0.95, 1.7):
        rip = env_exp(highpass(noise(0.18), 2500), 0.05, 0.004)
        rip = [s * (1 + 0.8 * math.sin(TAU * 90 * i / SR)) for i, s in enumerate(rip)]
        place(out, rip, at, 0.9)
    return loopify(out, 0.5)


def flare_ignite():
    x = silence(1.8)
    place(x, click(2600, 0.004, 400, 0.02), 0.0, 1.0)
    pop = env_exp(lowpass(noise(0.2), 2200), 0.05, 0.001)
    place(x, pop, 0.04, 0.9)
    hiss = highpass(noise(1.7), 2500)
    hiss = [s * min(i / (0.08 * SR), 1.0) * (0.75 + 0.25 * math.sin(TAU * 7 * i / SR)) for i, s in enumerate(hiss)]
    place(x, hiss, 0.06, 0.45)
    return fade(x, 0.001, 0.4)


def ui_click():
    x = silence(0.12)
    place(x, env_exp(sine(1450, 0.08), 0.012, 0.0008), 0.0, 0.6)
    place(x, env_exp(sine(2900, 0.05), 0.006, 0.0008), 0.0, 0.25)
    place(x, click(5200, 0.0015, 700, 0.008), 0.0, 0.35)
    return fade(reverb(x, 0.12, 0.15))


def ui_hover():
    x = env_exp(bandpass(noise(0.05), 4200, 3.0), 0.006, 0.001)
    return fade(x + silence(0.03))


# ---------- music ----------
def pad(freqs, sec, detune=0.6, lp=900):
    out = [0.0] * int(sec * SR)
    for f in freqs:
        for d in (-detune, detune):
            w = TAU * (f + d) / SR
            ph = random.uniform(0, TAU)
            for i in range(len(out)):
                out[i] += math.sin(ph + w * i)
    return lowpass(out, lp)


def bell(f, sec=3.5):
    partials = [(1, 1.0), (2.76, 0.4), (5.4, 0.2), (8.93, 0.1)]
    x = mix(*[gain(env_exp(sine(f * p, sec), sec / (1 + 2 * k), 0.003), a) for k, (p, a) in enumerate(partials)])
    return x


def swell(x, period):
    return [s * (0.55 + 0.45 * math.sin(TAU * i / (period * SR)) ** 2) for i, s in enumerate(x)]


def music_title():
    sec = 48
    # D minor-ish drone with a slowly breathing high pad
    low = swell(pad([36.71, 55.0, 73.42], sec + 2, 0.25, 260), 16)
    high = swell(pad([293.66, 349.23, 440.0], sec + 2, 0.9, 1200), 12)
    x = mix(gain(low, 0.9), gain(high, 0.18))
    # sparse music-box notes in D minor
    notes = [587.33, 698.46, 880.0, 659.25, 523.25, 587.33, 440.0]
    t = 2.0
    while t < sec - 4:
        place(x, bell(random.choice(notes), 4.0), t, 0.22)
        t += random.uniform(3.5, 6.5)
    return loopify(reverb(x, 0.4, 2.5), 2.0)


def music_lobby():
    sec = 44
    # warmer, calmer: F major 7 / D minor 9 alternating every 11 s
    chords = [[87.31, 130.81, 174.61, 220.0, 329.63], [73.42, 110.0, 174.61, 220.0, 329.63]]
    x = []
    for k in range(4):
        seg = pad(chords[k % 2], 11 + 1.5, 0.5, 700)
        seg = [s * min(i / (1.5 * SR), 1.0) * min((len(seg) - i) / (1.5 * SR), 1.0) for i, s in enumerate(seg)]
        place(x, seg, k * 11)
    x = x[: int((sec + 1.5) * SR)]
    t = 1.0
    while t < sec - 3:
        place(x, bell(random.choice([440.0, 523.25, 659.25, 698.46]), 3.0), t, 0.12)
        t += random.uniform(4.0, 7.0)
    return loopify(reverb(x, 0.35, 2.0), 1.5)


def ambience_game():
    sec = 50
    wind = noise(sec + 2)
    wind = bandpass(wind, 420, 0.6)
    wind = [s * (0.45 + 0.55 * (0.5 + 0.5 * math.sin(TAU * i / (9.0 * SR))) * (0.6 + 0.4 * math.sin(TAU * i / (3.7 * SR)))) for i, s in enumerate(wind)]
    drone = swell(pad([41.2, 61.74], sec + 2, 0.15, 180), 20)
    x = mix(gain(wind, 0.7), gain(drone, 0.8))
    # distant wood creaks
    t = 4.0
    while t < sec - 3:
        f0 = random.uniform(180, 320)
        creak = env_exp(sweep(f0, f0 * random.uniform(0.6, 0.85), 0.6), 0.25, 0.08)
        creak = [s * (1 + 0.9 * math.sin(TAU * 31 * i / SR)) for i, s in enumerate(creak)]
        place(x, lowpass(creak, 1200), t, 0.12)
        t += random.uniform(6, 11)
    return loopify(reverb(x, 0.3, 2.0), 2.0)


def main():
    root = sys.argv[1]
    write(os.path.join(root, "Items", "SW_FlashlightOn.wav"), flashlight(True), 0.6)
    write(os.path.join(root, "Items", "SW_FlashlightOff.wav"), flashlight(False), 0.55)
    write(os.path.join(root, "Items", "SW_ShotgunFire.wav"), shotgun_fire(), 0.95)
    write(os.path.join(root, "Items", "SW_ShotgunDryFire.wav"), shotgun_dry(), 0.5)
    write(os.path.join(root, "Items", "SW_ShotgunReload.wav"), shotgun_reload(), 0.7)
    write(os.path.join(root, "Items", "SW_ItemPickup.wav"), item_pickup(), 0.6)
    write(os.path.join(root, "Items", "SW_MedkitBandage.wav"), medkit_bandage(), 0.55)
    write(os.path.join(root, "Items", "SW_FlareIgnite.wav"), flare_ignite(), 0.7)
    write(os.path.join(root, "UI", "SW_UIClick.wav"), ui_click(), 0.5)
    write(os.path.join(root, "UI", "SW_UIHover.wav"), ui_hover(), 0.18)
    write(os.path.join(root, "Music", "SW_MusicTitle.wav"), music_title(), 0.6)
    write(os.path.join(root, "Music", "SW_MusicLobby.wav"), music_lobby(), 0.55)
    write(os.path.join(root, "Music", "SW_AmbienceGame.wav"), ambience_game(), 0.6)


if __name__ == "__main__":
    main()
