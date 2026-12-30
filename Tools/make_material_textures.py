"""재질 8종의 바탕 그림 생성. 결과는 SourceAssets/Textures

T_이름_M: R 색 밝기 배율(0.5가 1배), G 거칠기, B 높이
T_이름_N: 노멀(DirectX 방식, 언리얼 기준)
한 장은 8cm이고 상하좌우가 이어짐
"""
from pathlib import Path

import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parent.parent / "SourceAssets" / "Textures"
N = 1024
Y, X = np.mgrid[0:N, 0:N] / N
TAU = 2 * np.pi


def noise(seed, low, high, power=1.0, stretch=1.0):
    """주파수를 골라 만든 이어지는 잡음. stretch가 크면 가로로 길어짐"""
    rng = np.random.default_rng(seed)
    f = np.fft.fft2(rng.standard_normal((N, N)))
    fy, fx = np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N, indexing="ij")
    r = np.hypot(fx * stretch, fy)
    keep = np.where((r >= low) & (r <= high), 1.0 / np.maximum(r, 1) ** power, 0)
    v = np.fft.ifft2(f * keep).real
    return v / v.std()


def soft(v, edge, width):
    t = np.clip((v - edge) / width, 0, 1)
    return t * t * (3 - 2 * t)


def save(name, tint, rough, height, strength):
    """strength는 높이 1의 실제 크기(픽셀)"""
    height = height - height.mean()
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * 0.5 * strength
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * 0.5 * strength
    n = np.dstack([-dx, -dy, np.ones_like(dx)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    span = max(np.abs(height).max(), 1e-6)
    m = np.dstack([tint * 0.5, rough, height / span * 0.5 + 0.5])
    for suffix, image in (("M", m), ("N", n * 0.5 + 0.5)):
        Image.fromarray((np.clip(image, 0, 1) * 255 + 0.5).astype(np.uint8)).save(OUT / f"T_{name}_{suffix}.png")


def main():
    OUT.mkdir(parents=True, exist_ok=True)

    # 나무: 가로 결과 나이테
    grain = noise(1, 12, 300, 0.7, 14)
    rings = np.sin(TAU * (7 * Y) + 1.5 * noise(2, 1, 6, 1.5, 4))
    pores = soft(noise(3, 60, 400, 0.2, 22), 1.5, 0.8)
    save("Wood", 1 + 0.07 * grain + 0.09 * rings - 0.22 * pores, 0.58 + 0.04 * grain + 0.1 * pores, 0.5 * grain + 0.4 * rings - 2 * pores, 1.1)

    # 벽돌: 거친 알갱이와 작은 구멍
    pits = soft(noise(4, 20, 140, 0.8), 1.7, 0.5)
    grit = noise(5, 60, 400, 0.4)
    blotch = noise(6, 1, 9, 1.0)
    save("Brick", 1 + 0.08 * blotch + 0.05 * grit - 0.28 * pits, 0.86 + 0.04 * grit, 0.35 * grit + 0.5 * blotch - 4 * pits, 1.3)

    # 점토: 손으로 빚은 완만한 굴곡
    dents = noise(7, 2, 14, 1.2)
    fine = noise(8, 80, 380, 0.4)
    save("Clay", 1 + 0.04 * dents + 0.025 * fine, 0.66 + 0.05 * dents + 0.02 * fine, 2.2 * dents + 0.2 * fine, 1.0)

    # 유리: 아주 약한 일렁임
    wave = noise(9, 1, 6, 1.5)
    save("Glass", 1 + 0.02 * wave, 0.08 + 0.02 * wave, 3 * wave, 1.0)

    # 금속: 가로로 닦은 자국
    brush = noise(10, 30, 420, 0.4, 40)
    wear = noise(11, 1, 12, 1.0)
    save("Metal", 1 + 0.06 * brush + 0.05 * wear, 0.36 + 0.06 * wear + 0.04 * brush, 0.35 * brush + 0.6 * wear, 0.8)

    # 돌: 반점과 거친 면
    speck = noise(12, 90, 400, 0.2)
    rock = noise(13, 3, 60, 1.1)
    save("Stone", 1 + 0.07 * rock + 0.09 * soft(speck, 1.2, 1.0) - 0.12 * soft(-speck, 1.2, 1.0), 0.82 + 0.03 * rock, 2.6 * rock + 0.3 * speck, 1.1)

    # 천: 교차하는 실
    k = 56
    warp = np.abs(np.sin(TAU * k / 2 * X))
    weft = np.abs(np.sin(TAU * k / 2 * Y))
    over = (np.floor(X * k) + np.floor(Y * k)) % 2
    weave = np.where(over > 0, warp * (0.6 + 0.4 * weft), weft * (0.6 + 0.4 * warp))
    slub = noise(14, 3, 60, 0.8)
    save("Cloth", 0.82 + 0.26 * weave + 0.03 * slub, 0.93 - 0.04 * weave, 4 * weave + 0.4 * slub, 1.0)

    # 식물: 얼룩과 잔결
    leaf = noise(15, 6, 50, 0.9)
    vein = noise(16, 50, 300, 0.5)
    save("Plant", 1 + 0.12 * leaf + 0.05 * vein, 0.72 + 0.05 * leaf, 3.5 * leaf + 0.5 * vein, 1.2)


if __name__ == "__main__":
    main()
