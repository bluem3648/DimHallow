"""Cuts the bell rattle into a loop that keeps its own rhythm.

The source is a run of separate shakes about 1.17 s apart, each decaying into
near silence. Cutting at an arbitrary 3 s lands in the middle of the silence
before a shake, which leaves the wrap a beat too long, and a crossfade there
drags half of the next shake onto the loop's head: that is the break you hear.

So the loop is cut from just before one shake to just before a later one. Both
ends sit in the silence between shakes, so no crossfade is needed, and the gap
across the wrap is the same as the gap between any two shakes.
"""
import wave

SRC = "C:/Users/anqh3/Downloads/게임용 저작권 없는 음원/517638__samuelgremaud__bell-rattle-2.wav"
DST = "D:/Unreal_Project/project-temp/SourceArt/Audio/S_Kidnapper_Bells_01.wav"
SHAKES = 3        # how many shakes the loop holds: 3 of them is about 3.5 s
ONSET = 0.25      # level a shake's attack passes
EDGE = 0.005      # s of fade at each end, against any clicks
QUIET = 0.010     # s window measured when hunting for the quietest spot

src = wave.open(SRC, "rb")
ch, width, rate, frames = src.getnchannels(), src.getsampwidth(), src.getframerate(), src.getnframes()
raw = src.readframes(frames)
src.close()
FULL = 1 << (width * 8 - 1)


def peak_at(frame):
    off = frame * ch * width
    return max(abs(int.from_bytes(raw[off + c * width:off + (c + 1) * width], "little", signed=True))
               for c in range(ch)) / FULL


# where each shake starts: the first frame of a burst, with a gap before it
step = int(0.002 * rate)
onsets = []
f = 0
while f < frames:
    if peak_at(f) >= ONSET and (not onsets or f - onsets[-1] > int(0.5 * rate)):
        onsets.append(f)
    f += step
print("shakes at: %s" % ", ".join("%.3fs" % (o / rate) for o in onsets[:8]))

if len(onsets) < SHAKES + 1:
    raise SystemExit("only %d shakes found" % len(onsets))


def quietest_before(onset):
    """The quietest spot in the silence ahead of a shake, which is where the cut goes."""
    window = int(QUIET * rate)
    search_from = max(0, onset - int(0.45 * rate))
    best, best_level = search_from, 10.0
    for start in range(search_from, onset - window, int(0.001 * rate)):
        level = max(peak_at(start + i) for i in range(0, window, 8))
        if level < best_level:
            best_level, best = level, start
    return best, best_level


begin, begin_level = quietest_before(onsets[0])
end, end_level = quietest_before(onsets[SHAKES])
N = end - begin
print("loop %.4fs: frames %d..%d (levels %.4f / %.4f at the cuts)" % (N / rate, begin, end, begin_level, end_level))
print("shake spacing inside the loop: %s | across the wrap %.3fs" % (
    ", ".join("%.3fs" % ((onsets[i + 1] - onsets[i]) / rate) for i in range(SHAKES - 1)),
    (N - (onsets[SHAKES - 1] - onsets[0])) / rate))

edge = int(EDGE * rate)
out = bytearray()
for i in range(N):
    gain = min(1.0, i / edge if i < edge else (N - 1 - i) / edge if i >= N - edge else 1.0)
    off = (begin + i) * ch * width
    for c in range(ch):
        o = off + c * width
        v = int(int.from_bytes(raw[o:o + width], "little", signed=True) * gain * 32768 / FULL)
        out += max(-32768, min(32767, v)).to_bytes(2, "little", signed=True)

dst = wave.open(DST, "wb")
dst.setnchannels(ch)
dst.setsampwidth(2)
dst.setframerate(rate)
dst.writeframes(bytes(out))
dst.close()
print("wrote %s: %.3fs, %d ch, 16 bit, %d Hz" % (DST, N / rate, ch, rate))
