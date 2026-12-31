"""효과음과 배경음악 합성. 외부 음원 없이 numpy로만 만듦. 결과는 SourceAssets/Audio의 16비트 모노 WAV

배경음악 4곡은 곡마다 층 3개(피아노, 기타, 현과 종). 층 길이가 같아 겹쳐 틀고 집이 지어질수록 층을 늘림
"""
import wave
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

OUT = Path(__file__).resolve().parent.parent / "SourceAssets" / "Audio"
SFX_RATE = 48000
MUSIC_RATE = 24000


def save(name, data, rate, peak):
    data = data / max(np.abs(data).max(), 1e-9) * peak
    OUT.mkdir(parents=True, exist_ok=True)
    with wave.open(str(OUT / f"{name}.wav"), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(rate)
        f.writeframes((data * 32767).astype("<i2").tobytes())


def smooth(noise, amount):
    """한 번 걸러 낮은 소리만 남김. amount가 클수록 둔함"""
    size = max(1, int(amount))
    return np.convolve(noise, np.ones(size) / size, "same")


def hit(length, partials, noise=0.0, decay=200.0, dull=3, attack=0.0015, bend=0.0, seed=1):
    """두드린 소리. partials는 (주파수, 크기, 감쇠)"""
    t = np.arange(int(SFX_RATE * length)) / SFX_RATE
    out = sum(a * np.exp(-d * t) * np.sin(2 * np.pi * (f * t + bend * t * t)) for f, a, d in partials) if partials else np.zeros_like(t)
    if noise:
        out = out + noise * smooth(np.random.default_rng(seed).uniform(-1, 1, t.size), dull) * np.sqrt(dull) * np.exp(-decay * t)
    return out * np.minimum(1, t / attack) * np.minimum(1, (length - t) / 0.01)


def mix(length, layers, rate=SFX_RATE):
    out = np.zeros(int(rate * length))
    for start, data in layers:
        i = int(rate * start)
        n = min(data.size, out.size - i)
        out[i:i + n] += data[:n]
    return out


def bell(f, length=0.9, soft=1.0):
    return hit(length, [(f, 1, 6 * soft), (f * 2, 0.35, 9 * soft), (f * 3.01, 0.14, 15 * soft)])


def effects():
    c = 523.25
    place = {
        "brick": hit(0.26, [(c, 0.9, 22), (c * 2.4, 0.3, 50)], 1.2, 170, 6),
        "stone": hit(0.26, [(c / 2, 0.9, 26), (c * 1.52, 0.35, 48)], 1.5, 130, 9),
        "tile": hit(0.34, [(c, 0.8, 17), (c * 2.76, 0.5, 26), (c * 4.1, 0.2, 40)], 0.8, 240, 3),
        "glass": hit(0.55, [(c * 2, 0.8, 9), (c * 5.4, 0.35, 14), (c * 8.2, 0.12, 22)], 0.25, 400, 1),
        "wood": hit(0.24, [(c, 1.0, 30), (c * 1.98, 0.45, 48), (c * 3.9, 0.15, 80)], 0.9, 260, 5),
        "metal": hit(0.6, [(c, 0.6, 9), (c * 2.76, 0.5, 11), (c * 5.4, 0.25, 15)], 0.3, 300, 2),
        "clay": hit(0.3, [(c, 1.0, 19), (c * 1.5, 0.3, 30)], 0.8, 150, 7),
        "soft": hit(0.2, [(c, 0.8, 32), (c * 2, 0.15, 60)], 1.1, 70, 16),
    }
    for name, data in place.items():
        save("sfx_place_" + name, data, SFX_RATE, 0.55)
    save("sfx_pick", hit(0.09, [(880, 0.6, 60), (1760, 0.3, 90)], 0.4, 140, 3), SFX_RATE, 0.32)
    save("sfx_drop", hit(0.16, [(300, 0.8, 40), (610, 0.3, 60)], 0.9, 90, 8), SFX_RATE, 0.4)
    save("sfx_wrong", hit(0.28, [(180, 1.0, 16), (270, 0.4, 24)], 0.5, 60, 10, bend=-120), SFX_RATE, 0.45)
    save("sfx_nudge", hit(0.18, [(330, 0.8, 30), (247, 0.5, 26)], 0.2, 120, 8), SFX_RATE, 0.3)
    save("sfx_flip", mix(0.24, [(0, hit(0.12, [], 1, 30, 5, 0.03)), (0.1, hit(0.12, [(740, 0.5, 50)], 0.5, 160, 4))]), SFX_RATE, 0.32)
    save("sfx_close", mix(0.55, [(0, hit(0.22, [(95, 0.2, 10)], 0.9, 12, 14, 0.05, seed=2)), (0.2, hit(0.34, [(110, 1.6, 17), (220, 0.7, 26)], 1.2, 110, 10, seed=3))]), SFX_RATE, 0.72)
    save("sfx_build", hit(0.16, [(392, 1.0, 30), (1176, 0.3, 50)], 0.7, 170, 5, seed=4), SFX_RATE, 0.42)
    save("sfx_step", mix(1.2, [(0, bell(c)), (0.09, bell(c * 1.26)), (0.18, bell(c * 1.5))]), SFX_RATE, 0.55)
    save("sfx_complete", mix(2.6, [(0, bell(c)), (0.13, bell(c * 1.26)), (0.26, bell(c * 1.5)), (0.39, bell(c * 2, 1.4)), (0.75, bell(c * 1.5)), (0.9, bell(c * 2, 1.6)), (0.9, bell(c * 2.52, 1.6))]), SFX_RATE, 0.65)
    save("sfx_postcard", mix(0.5, [(0, hit(0.3, [], 1, 11, 4, 0.08, seed=5)), (0.26, hit(0.2, [(210, 0.5, 40)], 0.7, 90, 8))]), SFX_RATE, 0.35)
    save("sfx_gift", mix(1.4, [(0.08 * i, bell(c * r, 0.9)) for i, r in enumerate((1, 1.125, 1.26, 1.5, 1.89, 2))]), SFX_RATE, 0.5)
    save("sfx_buy", mix(0.8, [(0, bell(1174.7, 0.5)), (0.08, bell(1568, 0.7)), (0, hit(0.1, [], 0.6, 90, 2))]), SFX_RATE, 0.45)
    save("sfx_tray", hit(0.22, [(262, 0.8, 26), (524, 0.4, 36)], 0.9, 90, 12, seed=6), SFX_RATE, 0.4)
    save("sfx_sorter", mix(0.3, [(0.05 * i, hit(0.06, [(1400 - 90 * i, 0.4, 90)], 0.4, 200, 3, seed=i)) for i in range(5)]), SFX_RATE, 0.22)
    save("sfx_light", mix(1.6, [(0, hit(0.08, [(900, 0.5, 80)], 0.8, 200, 2)), (0.05, bell(c * 1.5, 1.5, 0.6)), (0.05, bell(c * 2.25, 1.5, 0.6) * 0.5)]), SFX_RATE, 0.4)
    # 물소리는 처음과 끝이 이어지게 겹침
    rng = np.random.default_rng(9)
    n, fade = SFX_RATE * 5, SFX_RATE
    raw = smooth(rng.uniform(-1, 1, n + fade), 9) * 2 + smooth(rng.uniform(-1, 1, n + fade), 60) * 5
    raw *= 1 + 0.25 * np.sin(2 * np.pi * np.arange(n + fade) / SFX_RATE * 0.7)
    ramp = np.linspace(0, 1, fade)
    raw[:fade] = raw[:fade] * np.sqrt(ramp) + raw[n:] * np.sqrt(1 - ramp)
    save("sfx_waterfall", raw[:n], SFX_RATE, 0.3)


def note(number):
    return 440 * 2 ** ((number - 69) / 12)


def piano(number, length, strength):
    f, t = note(number), np.arange(int(MUSIC_RATE * (length + 1.4))) / MUSIC_RATE
    out = np.zeros_like(t)
    for k in range(1, 8):
        partial = f * k * np.sqrt(1 + 0.0004 * k * k)
        if partial < MUSIC_RATE * 0.42:
            out += np.sin(2 * np.pi * partial * t) * np.exp(-t * (1.0 + 0.55 * k) * (f / 300) ** 0.35) / k ** (1.7 - 0.35 * strength)
    release = np.clip((length + 1.4 - t) / 1.2, 0, 1)
    knock = smooth(np.random.default_rng(number).uniform(-1, 1, t.size), 12) * np.exp(-t * 90) * 0.25
    return (out + knock) * np.minimum(1, t / 0.004) * release * strength


def guitar(number, length, strength):
    """줄을 튕긴 소리. 잡음을 돌려 가며 깎음"""
    period = MUSIC_RATE / note(number)
    size = int(period)
    count = int(MUSIC_RATE * (length + 0.8))
    burst = smooth(np.random.default_rng(number * 3).uniform(-1, 1, size), 4)
    rows = [burst - burst.mean()]
    for _ in range(count // size + 1):
        last = rows[-1]
        rows.append(0.9965 * (0.5 * last + 0.5 * np.roll(last, 1)))
    t = np.arange(count) / MUSIC_RATE
    data = np.concatenate(rows)
    # 정수 길이의 음높이 오차를 읽는 속도로 맞춤
    data = np.interp(np.arange(count) * size / period, np.arange(data.size), data)
    return data * np.clip((length + 0.8 - t) / 0.5, 0, 1) * strength * 2.4


def strings(number, length, strength):
    f, t = note(number), np.arange(int(MUSIC_RATE * (length + 1.0))) / MUSIC_RATE
    out = np.zeros_like(t)
    for shift in (-0.0022, 0.0, 0.0026):
        wobble = 0.0016 * np.sin(2 * np.pi * (4.6 + shift * 90) * t) / 4.6 * f
        out += sum(np.sin(2 * np.pi * k * (f * (1 + shift) * t + wobble)) / k ** 1.9 for k in range(1, 6) if f * k < 9000)
    return out * np.clip(t / 0.7, 0, 1) * np.clip((length + 1.0 - t) / 1.0, 0, 1) * strength * 0.3


def chime(number, length, strength):
    f, t = note(number), np.arange(int(MUSIC_RATE * 2.4)) / MUSIC_RATE
    return (np.sin(2 * np.pi * f * t) * np.exp(-2.2 * t) + 0.3 * np.sin(2 * np.pi * f * 2.76 * t) * np.exp(-5 * t)) * np.minimum(1, t / 0.003) * strength


# 코드는 (밑음, 구성음). 한 마디에 하나
MAJ, MIN, MAJ7, MIN7, DOM, SUS = (0, 4, 7), (0, 3, 7), (0, 4, 7, 11), (0, 3, 7, 10), (0, 4, 7, 10), (0, 5, 7)
SONGS = {
    # 이름: 박자 수, 빠르기, 조, 코드 8마디씩 두 도막
    "workbench": (4, 76, 60, [(0, MAJ7), (9, MIN7), (5, MAJ7), (7, DOM), (4, MIN7), (9, MIN7), (2, MIN7), (7, SUS)], [(5, MAJ7), (7, DOM), (4, MIN7), (9, MIN7), (5, MAJ7), (2, MIN7), (7, SUS), (0, MAJ7)]),
    "afternoon": (3, 92, 65, [(0, MAJ), (5, MAJ7), (0, MAJ), (7, SUS), (9, MIN7), (5, MAJ7), (2, MIN7), (7, DOM)], [(5, MAJ7), (4, MIN7), (2, MIN7), (0, MAJ), (5, MAJ7), (9, MIN7), (7, SUS), (0, MAJ)]),
    "evening": (4, 66, 62, [(9, MIN7), (5, MAJ7), (0, MAJ7), (7, DOM), (9, MIN7), (2, MIN7), (5, MAJ7), (7, SUS)], [(0, MAJ7), (4, MIN7), (5, MAJ7), (0, MAJ), (2, MIN7), (4, MIN7), (5, MAJ7), (7, SUS)]),
    "snowlight": (6, 104, 67, [(0, MAJ7), (4, MIN7), (5, MAJ7), (0, MAJ), (9, MIN7), (4, MIN7), (5, MAJ7), (7, SUS)], [(2, MIN7), (7, DOM), (0, MAJ7), (9, MIN7), (2, MIN7), (5, MAJ7), (7, SUS), (0, MAJ7)]),
}
SCALE = (0, 2, 4, 7, 9)


def melody(rng, chord, beats, last):
    """코드 음에서 시작해 5음계로 움직이는 짧은 가락"""
    root, shape = chord
    tones = [12 * o + s for o in range(0, 3) for s in SCALE]
    chord_tones = [(root + s) % 12 for s in shape]
    out, at = [], 0.0
    while at < beats - 0.01:
        length = min(float(rng.choice([1, 1, 2, 0.5, 1.5])), beats - at)
        near = sorted(tones, key=lambda n: abs(n - last) + (1.5 if at == 0 and n % 12 not in chord_tones else 0) + rng.uniform(0, 3.5) + (6 if n == last else 0))
        last = near[0]
        if rng.random() < 0.78:
            out.append((at, last, length))
        at += length
    return out, last


def song(name):
    beats, tempo, key, first, second = SONGS[name]
    rng = np.random.default_rng(sum(map(ord, name)))
    beat = 60 / tempo
    bars = first + second
    total = len(bars) * beats * beat
    layers = {"piano": [], "guitar": [], "strings": []}
    last = 7
    for index, chord in enumerate(bars):
        start = index * beats * beat
        root, shape = chord
        low = key - 24 + root - (12 if root > 6 else 0)
        # 피아노. 왼손은 펼친 화음, 오른손은 가락
        layers["piano"].append((start, piano(low, beats * beat * 0.9, 0.55)))
        for i in range(1, beats):
            layers["piano"].append((start + i * beat, piano(low + 12 + shape[i % len(shape)], beat, 0.28)))
        line, last = melody(rng, chord, beats, last)
        for at, tone, length in line:
            layers["piano"].append((start + at * beat + rng.uniform(0, 0.012), piano(key + 12 + tone - (12 if tone > 19 else 0), length * beat, 0.62)))
        # 기타. 반 박마다 줄을 하나씩
        order = [0, 2, 1, 2, 3 % len(shape), 2, 1, 2, 0, 2, 1, 2]
        for i in range(beats * 2):
            tone = low + 12 + shape[order[i % len(order)] % len(shape)] + (12 if i % 4 == 3 else 0)
            layers["guitar"].append((start + i * beat / 2 + rng.uniform(0, 0.01), guitar(tone, beat * 0.9, 0.55 if i % beats == 0 else 0.4)))
        # 현과 종
        for s in shape[:3]:
            layers["strings"].append((start, strings(low + 24 + s, beats * beat, 0.5)))
        if index % 2 == 1:
            layers["strings"].append((start + beat, chime(key + 24 + root % 12, 2, 0.16)))
            layers["strings"].append((start + 2 * beat, chime(key + 24 + (root + shape[2]) % 12, 2, 0.12)))
    size = int(total * MUSIC_RATE)
    for layer, notes in layers.items():
        out = np.zeros(size + MUSIC_RATE * 4)
        for at, data in notes:
            i = int(at * MUSIC_RATE)
            out[i:i + data.size] += data[:out.size - i]
        # 방 울림
        for delay, gain in ((0.031, 0.25), (0.067, 0.2), (0.113, 0.15), (0.191, 0.11), (0.283, 0.07)):
            d = int(delay * MUSIC_RATE)
            out[d:] += out[:-d] * gain
        # 끝의 여운을 처음에 겹쳐 끊김 없이 되풀이
        tail = out[size:]
        out[:tail.size] += tail
        save(f"music_{name}_{layer}", out[:size], MUSIC_RATE, {"piano": 0.5, "guitar": 0.3, "strings": 0.26}[layer])
    return name, round(total, 1)


if __name__ == "__main__":
    effects()
    with ProcessPoolExecutor(4) as pool:
        for result in pool.map(song, SONGS):
            print(*result)
