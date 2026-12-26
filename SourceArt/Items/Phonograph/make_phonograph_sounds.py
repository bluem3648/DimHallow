"""Makes the phonograph's sounds from nothing (no samples, own tune, free to use):
    Phonograph_Loop.wav    24 s waltz in A minor on a worn 78 rpm record: narrow band, wow, crackle. Loops without a seam
    Phonograph_Needle.wav  the needle torn across the record
    D:/Blender/blender.exe -b --python SourceArt/Items/Phonograph/make_phonograph_sounds.py
"""
import os
import wave
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
SR = 44100
BEAT = 0.5
rng = np.random.default_rng(78)


def save(name, x):
    x = x / np.abs(x).max() * 0.82
    with wave.open(os.path.join(HERE, name), "wb") as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(SR)
        w.writeframes((x * 32767).astype("<i2").tobytes())
    print("SOUND", name, "%.2f s" % (len(x) / SR), "rms %.3f" % np.sqrt((x ** 2).mean()), "seam %.4f" % abs(x[0] - x[-1]))


def band(x, lo, hi, soft=0.25):
    """Circular band-pass, so a loop stays a loop"""
    F = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR) + 1e-6
    F *= 1 / (1 + (lo / f) ** (2 / soft)) / (1 + (f / hi) ** (1.5 / soft))
    return np.fft.irfft(F, len(x))


def hz(n):
    return 440.0 * 2 ** ((n - 69) / 12)


N = int(48 * BEAT * SR)
mix = np.zeros(N)


def put(t, x):
    i = (int(t * SR) + np.arange(len(x))) % N
    np.add.at(mix, i, x)


def violin(n, d, v):
    t = np.arange(int((d + 0.18) * SR)) / SR
    ph = 2 * np.pi * np.cumsum(hz(n) * (1 + 0.006 * np.sin(2 * np.pi * 5.4 * t) * np.clip(t / 0.3, 0, 1))) / SR
    x = sum(np.sin(k * ph) / k ** 1.25 for k in range(1, 9))
    return v * x * np.clip(t / 0.07, 0, 1) * np.clip((d + 0.18 - t) / 0.18, 0, 1)


def piano(n, d, v):
    t = np.arange(int(1.3 * SR)) / SR
    x = sum(np.sin(2 * np.pi * hz(n) * k * (1 + 0.0004 * k * k) * t) / k ** 1.1 * np.exp(-t * (2.2 + k)) for k in range(1, 7))
    return v * x * np.clip(t / 0.004, 0, 1) * np.clip((1.3 - t) / 0.2, 0, 1)


# 16 bars of three. Bass note and the two upper chord notes per bar
AM, DM, E7, F, C = (45, (60, 64)), (50, (62, 65)), (40, (62, 68)), (41, (60, 65)), (48, (60, 67))
CHORDS = [AM, AM, DM, AM, F, C, E7, E7, AM, AM, DM, F, AM, E7, AM, E7]
TUNE = [[(76, 2), (72, 1)], [(69, 3)], [(74, 1.5), (76, .5), (77, 1)], [(76, 3)], [(81, 2), (79, 1)], [(76, 2), (72, 1)], [(71, 1), (72, 1), (74, 1)], [(68, 3)],
        [(76, 2), (72, 1)], [(69, 2), (72, 1)], [(77, 1.5), (76, .5), (74, 1)], [(72, 2), (69, 1)], [(76, 1), (75, 1), (76, 1)], [(74, 2), (71, 1)], [(69, 3)], [(0, 3)]]
for b, ((bass, up), notes) in enumerate(zip(CHORDS, TUNE)):
    t = b * 3 * BEAT
    put(t, piano(bass, 1, 0.8))
    for k in (1, 2):
        for n in up:
            put(t + k * BEAT, piano(n, 1, 0.32))
    q = t
    for n, d in notes:
        if n:
            put(q, violin(n, d * BEAT * 0.96, 0.42))
        q += d * BEAT
# the disc is pressed a little off centre and the spring motor hunts
t = np.arange(N) / SR
L = N / SR
warp = 0.0011 * np.sin(2 * np.pi * 31 * t / L) + 0.0045 * np.sin(2 * np.pi * 5 * t / L + 1)
mix = np.interp((t + warp) % L, t, mix, period=L)
x = band(mix, 330, 2900)
x = np.tanh(2.2 * x / np.abs(x).max()) * 0.5
hiss = band(rng.normal(size=N), 900, 5200)
x += hiss / hiss.std() * 0.012 * (1 + 0.5 * np.sin(2 * np.pi * 31 * t / L))
pops = np.zeros(N)
for _ in range(620):
    pops[rng.integers(N)] += rng.choice([-1, 1]) * rng.exponential(0.5)
scar = [int(((k + 0.3) * L / 31) * SR) for k in range(31)]          # one scratch comes round with every turn
for i in scar:
    pops[(i + np.array([0, 90, 310])) % N] += [2.2, -1.4, 0.8]
x += band(pops, 700, 6500) * 1.1
save("Phonograph_Loop.wav", x)

# needle: a last smear of the tune, then the tear
n = int(1.1 * SR)
t = np.arange(n) / SR
smear = np.interp(np.cumsum(np.clip(1 - t / 0.22, 0, 1) ** 1.5), np.arange(N), x)
f0 = 3400 * np.exp(-t * 3.2) + 300
noise = np.zeros(n)
lp = bp = 0.0
src = rng.normal(size=n)
for i in range(n):
    f = 2 * np.sin(np.pi * f0[i] / SR)
    lp += f * bp
    bp += f * (src[i] - lp - 0.35 * bp)
    noise[i] = bp
env = np.clip((t - 0.08) / 0.03, 0, 1) * np.exp(-np.clip(t - 0.16, 0, None) * 6.5) * (0.65 + 0.35 * np.sin(2 * np.pi * (70 * t - 26 * t * t)))
y = smear * np.exp(-t * 7) * 0.9 + noise / np.abs(noise).max() * env * 1.5
thud = np.sin(2 * np.pi * 95 * t) * np.exp(-np.clip(t - 0.62, 0, None) * 30) * (t > 0.62)
y = (y + 0.5 * thud) * np.clip((1.1 - t) / 0.15, 0, 1)
save("Phonograph_Needle.wav", y)
