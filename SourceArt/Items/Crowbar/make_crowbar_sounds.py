"""Synthesises the crowbar's sounds (48 kHz 16 bit mono), nothing downloaded:
Crowbar_Swing: a quick whoosh of air.  Crowbar_Hit: a heavy blow into a body (thump, smack, faint ring of the bar).
Crowbar_HitHard: the bar striking something hard (clang with an inharmonic metallic ring).
python make_crowbar_sounds.py"""
import numpy as np, wave, os
HERE = os.path.dirname(os.path.abspath(__file__)); SR = 48000; rng = np.random.default_rng(3)
def save(name, x):
    x = x / (np.max(np.abs(x)) + 1e-9) * 0.89
    n = int(SR * 0.004); x[:n] *= np.linspace(0, 1, n); x[-n:] *= np.linspace(1, 0, n)
    with wave.open(os.path.join(HERE, name + ".wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32767).astype("<i2").tobytes())
def bandpass_sweep(noise, f_lo, f_hi, q):
    """Time-varying 2-pole resonator; f_lo/f_hi arrays of centre frequency per sample."""
    y = np.zeros_like(noise); y1 = y2 = 0.0
    for i in range(len(noise)):
        f = f_lo[i]; r = np.exp(-np.pi * f / (q * SR)); c = 2 * r * np.cos(2 * np.pi * f / SR)
        v = noise[i] * (1 - r) + c * y1 - r * r * y2; y[i] = v; y2, y1 = y1, v
    return y
def lowpass(x, fc):
    a = np.exp(-2 * np.pi * fc / SR); y = np.zeros_like(x); s = 0.0
    for i in range(len(x)): s = (1 - a) * x[i] + a * s; y[i] = s
    return y
# 휘두르기: 0.34초, 소리 높이가 올라갔다 내려오고 가운데가 가장 큼
T = 0.34; n = int(SR * T); t = np.linspace(0, 1, n)
env = np.sin(np.pi * np.clip(t * 1.15, 0, 1)) ** 2.2
f = 300 + 900 * np.sin(np.pi * np.clip(t * 1.1, 0, 1)) ** 1.5
sw = bandpass_sweep(rng.standard_normal(n), f, f, 2.5) * env
sw += 0.35 * bandpass_sweep(rng.standard_normal(n), f * 2.2, f * 2.2, 4) * env ** 1.5
save("Crowbar_Swing", sw)
# 몸에 맞음: 낮게 쿵 + 퍽 하는 잡음 + 아주 짧은 쇠 울림
T = 0.45; n = int(SR * T); tt = np.arange(n) / SR
thump = np.sin(2 * np.pi * (95 * tt - 30 * tt ** 2 * 10)) * np.exp(-tt / 0.07)
smack = lowpass(rng.standard_normal(n), 1800) * np.exp(-tt / 0.025) * 2.5
squish = lowpass(rng.standard_normal(n), 600) * np.exp(-tt / 0.09) * 1.2
ring = sum(a * np.sin(2 * np.pi * fr * tt) * np.exp(-tt / d) for fr, a, d in ((1180, 0.10, 0.12), (2870, 0.06, 0.08), (4630, 0.04, 0.05)))
save("Crowbar_Hit", thump * 1.4 + smack + squish + ring)
# 단단한 데 맞음: 쨍 하는 쇠 소리
T = 0.9; n = int(SR * T); tt = np.arange(n) / SR
click = rng.standard_normal(n) * np.exp(-tt / 0.006) * 1.5
ring = sum(a * np.sin(2 * np.pi * fr * tt + rng.uniform(0, 6)) * np.exp(-tt / d)
           for fr, a, d in ((612, 0.5, 0.35), (1693, 0.55, 0.28), (3310, 0.4, 0.2), (5470, 0.25, 0.12), (8190, 0.12, 0.06)))
knock = np.sin(2 * np.pi * 140 * tt) * np.exp(-tt / 0.04) * 0.6
save("Crowbar_HitHard", click + ring + knock)
print("CROWBAR sounds ok")
