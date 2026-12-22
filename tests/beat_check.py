"""Checks BeatAnalysis against beats whose key, detune and tempo are known, next to Essentia.
   python tests/beat_check.py <BeatCli> <work dir> [count]      needs numpy, scipy, soundfile; essentia is optional"""
import json, os, subprocess, sys
import numpy as np, soundfile as sf
from concurrent.futures import ProcessPoolExecutor
from scipy.signal import lfilter, butter
SR = 44100
N = "C C# D D# E F F# G G# A A# B".split()

def env(n, a, d, s=0.0):
    t = np.arange(n) / SR
    return np.minimum(t / a, 1) * (s + (1 - s) * np.exp(-t / d)) * np.minimum((n - np.arange(n)) / (0.01 * SR), 1)

def tone(f, n, rng, kind):
    t = np.arange(n) / SR
    if kind == "bell":   # slightly inharmonic, like many trap leads
        return sum(a * np.sin(2 * np.pi * f * r * t) * np.exp(-t * d) for r, a, d in ((1, 1, 2), (2.0, .5, 3), (3.01, .3, 5), (4.2, .1, 8)))
    if kind == "pad":
        return sum(np.sin(2 * np.pi * f * 2 ** (c / 1200) * h * t + rng.uniform(0, 6)) / h ** 1.6 for h in range(1, 9) for c in (-7, 0, 7)) / 3
    if kind == "piano":
        return sum(np.sin(2 * np.pi * f * h * np.sqrt(1 + 4e-4 * h * h) * t) / h ** 1.3 * np.exp(-t * (1.5 + h * .7)) for h in range(1, 11))
    return sum(np.sin(2 * np.pi * f * h * t) / h for h in range(1, 14, 1))   # saw-ish

def make(args):
    i, path = args
    rng = np.random.default_rng(1000 + i)
    tonic, minor = int(rng.integers(12)), bool(rng.random() < .75)
    cents = float(rng.choice([0, 0, rng.uniform(-48, 48), rng.uniform(-30, 30)]))
    bpm = float(rng.choice([rng.integers(75, 175), rng.integers(120, 165), round(rng.uniform(80, 170), 2)]))
    ref = 440 * 2 ** (cents / 1200)
    hz = lambda m: ref * 2 ** ((m - 69) / 12)
    scale = [0, 2, 3, 5, 7, 8, 10] if minor else [0, 2, 4, 5, 7, 9, 11]
    prog = [[0, 5, 2, 6], [0, 3, 4, 0], [0, 5, 3, 4], [0, 2, 5, 4], [0, 0, 5, 5]][int(rng.integers(5))]
    beat = 60 / bpm
    bars = int(np.ceil(42 / (4 * beat)))
    lead = float(rng.uniform(0, .4))
    y = np.zeros(int((lead + (bars * 4 + 2) * beat) * SR) + SR)
    def put(x, t, g):
        a = int((lead + t) * SR); x = x[:max(0, len(y) - a)]; y[a:a + len(x)] += g * x
    kinds = ["bell", "pad", "piano", "saw"]; ck, mk = rng.choice(kinds, 2)
    deg = lambda d: tonic + scale[d % 7] + 12 * (d // 7)
    trap = rng.random() < .6
    hook = [(float(b), int(rng.integers(0, 8))) for b in np.arange(0, 8, .5) if rng.random() < .55]
    kick = [0, 2.5] if trap else [0, 2]
    if rng.random() < .5: kick = kick + [float(rng.choice([.75, 1.5, 3.25]))]
    for bar in range(bars):
        root, t0 = prog[bar % 4], bar * 4 * beat
        n = int(4 * beat * SR)
        for k in (0, 2, 4):
            put(tone(hz(48 + deg(root + k)), n, rng, ck) * env(n, .02, 2.0, .3), t0, .07)
        for b, d in hook:
            if int(b // 4) == bar % 2:
                m = int(beat * .9 * SR); put(tone(hz(60 + deg(d)), m, rng, mk) * env(m, .004, .5), t0 + (b % 4) * beat, .11)
        drums = bar >= (4 if rng.random() < .3 else 0)
        for k in kick:     # 808: slides down to the root
            m = int(beat * 1.4 * SR); t = np.arange(m) / SR; f = hz(24 + deg(root)); f = f * 2 if f < 40 else f
            ph = 2 * np.pi * np.cumsum(f * (1 + 2.5 * np.exp(-t / .02))) / SR
            put(np.tanh(1.8 * np.sin(ph)) * env(m, .002, .5), t0 + k * beat, .38)
        if drums:
            for s in ([2] if trap else [1, 3]):
                m = int(.18 * SR); put(rng.standard_normal(m) * env(m, .001, .06), t0 + s * beat, .22)
            for h in np.arange(0, 4, .5 if rng.random() < .7 else .25):
                m = int(.05 * SR); b, a = butter(2, 7000 / (SR / 2), "high")
                put(lfilter(b, a, rng.standard_normal(m)) * env(m, .001, .015), t0 + h * beat, .12)
    y = np.tanh(y / np.max(np.abs(y)) * 1.6) * .8
    sf.write(path, np.stack([y, y], 1), SR, subtype="PCM_16")
    return dict(tonic=tonic, minor=minor, cents=cents, bpm=bpm, first=lead)

def essentia_guess(path):
    import essentia, essentia.standard as es
    essentia.log.infoActive = False; essentia.log.warningActive = False
    x = es.MonoLoader(filename=path)()
    k, s, _ = es.KeyExtractor(profileType="bgate")(x)
    flat = {"Db": "C#", "Eb": "D#", "Gb": "F#", "Ab": "G#", "Bb": "A#"}
    return N.index(flat.get(k, k)), s == "minor", float(es.RhythmExtractor2013(method="multifeature")(x)[0])

def cents_off(a, b): d = (a - b + 50) % 100 - 50; return d
def key_true(t):   # a detune beyond +-50 would name the neighbour; stays inside here
    return t["tonic"], t["minor"]

if __name__ == "__main__":
    cli, work = sys.argv[1], sys.argv[2]; count = int(sys.argv[3]) if len(sys.argv) > 3 else 40
    os.makedirs(work, exist_ok=True)
    files = [f"{work}/beat{i:02}.wav" for i in range(count)]
    with ProcessPoolExecutor() as ex:
        truth = list(ex.map(make, enumerate(files)))
        out = subprocess.run([cli] + files, capture_output=True, text=True).stdout.splitlines()
        try: es = list(ex.map(essentia_guess, files))
        except Exception as e: es = None; print("no essentia:", e)
    same = 0
    key = tune = tempo = octave = beat = 0; ek = et = eo = 0
    for i, (t, o) in enumerate(zip(truth, map(json.loads, out))):
        k = (o["tonic"], bool(o["minor"])) == key_true(t); key += k
        rel = lambda x: (x[0] + (3 if x[1] else 0)) % 12
        same += rel((o['tonic'], o['minor'])) == rel(key_true(t))
        c = abs(cents_off(o["cents"], t["cents"])); tune += c < 4
        r = o["bpm"] / t["bpm"]; b = abs(o["bpm"] - t["bpm"]) < .06; tempo += b
        b2 = min(abs(r - x) for x in (.5, 1, 2)) < .001; octave += b2
        d = ((o["first"] - t["first"]) / (60 / o["bpm"])) if o["bpm"] else 9; d = abs(d - round(d)) * 60 / max(1, o["bpm"]); beat += d < .025
        if es:
            ek += es[i][:2] == key_true(t); et += abs(es[i][2] - t["bpm"]) < .5; eo += min(abs(es[i][2] / t["bpm"] - x) for x in (.5, 1, 2)) < .01
        if not (k and c < 4 and b and d < .025):
            print(f"{i:02} true {N[t['tonic']]}{'m' if t['minor'] else ''} {t['cents']:+.1f}c {t['bpm']:.2f} | got {N[o['tonic']]}{'m' if o['minor'] else ''} ({o['kc']}) alt {N[o['alt']]}{'m' if o['altMinor'] else ''} {o['cents']:+.1f}c ({o['tc']}) {o['bpm']:.2f} ({o['bc']}) beat off {d*1000:.0f} ms")
    print(f"of {count}: key {key} (same notes {same}), detune within 4 cents {tune}, tempo exact {tempo} (half/double counted {octave}), beat position {beat}")
    if es: ek2 = sum(rel(e[:2]) == rel(key_true(t)) for e, t in zip(es, truth))
    if es: print(f"essentia: key {ek} (same notes {ek2}), tempo within 0.5 {et} (half/double counted {eo})")
