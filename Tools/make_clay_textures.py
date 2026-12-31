"""깨끗한 점토 화풍의 바탕 그림. 결과는 SourceAssets/Textures/Clay

채널 구성은 make_material_textures와 같음. 얼룩과 잔구멍을 없애고 손으로 누른 완만한 굴곡만 남김
"""
import numpy as np

import make_material_textures as base

TAU = 2 * np.pi


def main():
    base.OUT = base.OUT / "Clay"
    base.OUT.mkdir(parents=True, exist_ok=True)
    noise, soft, save = base.noise, base.soft, base.save

    def clay(name, seed, rough, press, tint=0.012):
        """press는 손자국의 깊이"""
        dents = noise(seed, 2, 9, 1.3)
        save(name, 1 + tint * dents, rough + 0.02 * dents, press * dents, 0.35)

    clay("Clay", 107, 0.52, 2.6)
    clay("Brick", 104, 0.58, 3.0)
    clay("Stone", 112, 0.56, 3.4)
    clay("Plant", 115, 0.62, 3.6, 0.02)
    clay("Glass", 109, 0.20, 0.8, 0.004)
    clay("Metal", 110, 0.34, 1.0)
    clay("Cloth", 114, 0.70, 2.4)

    # 나무: 조각칼로 판 듯한 굵은 결 몇 줄만
    sway = noise(101, 1, 5, 1.5, 4)
    wave = np.sin(TAU * 9 * base.Y + 0.9 * sway)
    groove = soft(wave, 0.72, 0.28)
    save("Wood", 1.01 - 0.05 * groove + 0.01 * sway, 0.54 + 0.03 * groove, -2.4 * groove + 0.5 * sway, 0.7)


if __name__ == "__main__":
    main()
