"""깨끗한 점토 화풍의 재질 8종 바탕 그림 생성. 결과는 SourceAssets/Textures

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

    def clay(name, seed, rough, press, tint=0.012):
        """손으로 누른 완만한 굴곡만 있는 점토. press는 손자국의 깊이"""
        dents = noise(seed, 2, 9, 1.3)
        save(name, 1 + tint * dents, rough + 0.02 * dents, press * dents, 0.35)

    clay("Clay", 107, 0.52, 2.6)
    clay("Stone", 112, 0.56, 3.4)
    clay("Plant", 115, 0.62, 3.6, 0.02)
    clay("Glass", 109, 0.20, 0.8, 0.004)
    clay("Metal", 110, 0.34, 1.0)
    clay("Cloth", 114, 0.70, 2.4)

    # 벽돌: 광택이 없는 구운 흙. 비누처럼 보이지 않게 고운 결을 조금 남김
    dents, grain = noise(104, 2, 9, 1.3), noise(105, 24, 90, 0.8)
    save("Brick", 1 + 0.02 * dents + 0.012 * grain, 0.84 + 0.02 * grain, 3.0 * dents + 0.35 * grain, 0.4)

    # 나무: 조각칼로 판 듯한 굵은 결 몇 줄만
    sway = noise(101, 1, 5, 1.5, 4)
    groove = soft(np.sin(TAU * 9 * Y + 0.9 * sway), 0.72, 0.28)
    save("Wood", 1.01 - 0.05 * groove + 0.01 * sway, 0.54 + 0.03 * groove, -2.4 * groove + 0.5 * sway, 0.7)


if __name__ == "__main__":
    main()
