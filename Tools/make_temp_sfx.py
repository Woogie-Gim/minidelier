"""임시 효과음 생성. 결과는 SourceAssets/Audio의 16비트 모노 WAV"""
import math
import random
import struct
import wave
from pathlib import Path

RATE = 48000
OUT = Path(__file__).resolve().parent.parent / "SourceAssets" / "Audio"


def tone(length, partials, attack=0.002, noise=0.0, noise_decay=200.0, bend=0.0, seed=1):
    """partials는 (주파수, 크기, 감쇠) 목록"""
    rng = random.Random(seed)
    out = []
    low = 0.0
    for i in range(int(RATE * length)):
        t = i / RATE
        value = sum(a * math.exp(-d * t) * math.sin(2 * math.pi * (f * t + bend * t * t)) for f, a, d in partials)
        low += 0.35 * (rng.uniform(-1, 1) - low)
        value += noise * low * math.exp(-noise_decay * t)
        fade = min(1.0, (length - t) / 0.01)
        out.append(value * min(1.0, t / attack) * fade)
    return out


def mix(length, layers):
    """layers는 (시작 시각, 샘플) 목록"""
    out = [0.0] * int(RATE * length)
    for start, samples in layers:
        base = int(RATE * start)
        for i, value in enumerate(samples):
            if base + i < len(out):
                out[base + i] += value
    return out


def save(name, samples, peak):
    top = max(abs(v) for v in samples)
    data = b"".join(struct.pack("<h", int(v / top * peak * 32767)) for v in samples)
    with wave.open(str(OUT / f"{name}.wav"), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(data)


def bell(freq, length=0.9):
    return tone(length, [(freq, 1.0, 6), (freq * 2, 0.35, 9), (freq * 3.0, 0.15, 14)])


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    save("sfx_pick", tone(0.09, [(880, 0.6, 60), (1760, 0.3, 90)], noise=0.5, noise_decay=140), 0.35)
    save("sfx_place", tone(0.30, [(523.25, 1.0, 18), (2093, 0.35, 45), (1046.5, 0.2, 28)], noise=1.0, noise_decay=220), 0.6)
    save("sfx_wrong", tone(0.28, [(180, 1.0, 16), (270, 0.4, 24)], noise=0.6, noise_decay=60, bend=-120), 0.5)
    save("sfx_drop", tone(0.14, [(300, 0.8, 40), (610, 0.3, 60)], noise=0.9, noise_decay=90), 0.4)
    save("sfx_close", mix(0.5, [
        (0.0, tone(0.22, [(95, 0.2, 10)], attack=0.05, noise=1.2, noise_decay=12, seed=2)),
        (0.2, tone(0.3, [(120, 1.6, 20), (240, 0.7, 30)], noise=1.6, noise_decay=110, seed=3)),
    ]), 0.75)
    save("sfx_build", tone(0.16, [(392, 1.0, 30), (1176, 0.3, 50)], noise=0.9, noise_decay=170, seed=4), 0.45)
    save("sfx_step", mix(1.2, [(0.0, bell(523.25)), (0.09, bell(659.25)), (0.18, bell(783.99))]), 0.6)
    save("sfx_complete", mix(2.4, [
        (0.00, bell(523.25)), (0.13, bell(659.25)), (0.26, bell(783.99)), (0.39, bell(1046.5, 1.4)),
        (0.75, bell(783.99)), (0.90, bell(1046.5, 1.5)), (0.90, bell(1318.5, 1.5)),
    ]), 0.7)


if __name__ == "__main__":
    main()
