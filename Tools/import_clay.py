"""점토 화풍 개선안만 /Game/Clay로 가져옴. 기존 에셋은 건드리지 않음. 실행 방법은 import_assets와 같음"""
import glob
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools"))
import import_assets as base

ROOT = "/Game/Clay"
# 밤에 빛나는 세기. 노란 등은 낮에도 색이 보이게 낮춤
GLOW = {"Glass_yellow": 1.6}


def main():
    jobs = [(f, ROOT + "/Textures", os.path.splitext(os.path.basename(f))[0].replace("T_", "T_Clay_")) for f in sorted(glob.glob(os.path.join(base.SOURCE, "Textures", "Clay", "*.png")))]
    base.bring(jobs)
    for _, folder, name in jobs:
        texture = unreal.load_asset(f"{folder}/{name}")
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if name.endswith("_N") else unreal.TextureCompressionSettings.TC_MASKS)
        base.ASSETS.save_loaded_asset(texture)

    solid = base.surface(ROOT + "/M_MdlClay", False, 0.12)
    files = sorted(glob.glob(os.path.join(base.SOURCE, "Models", "Clay", "*.fbx")))
    meshes = [(f, ROOT + "/Models", os.path.splitext(os.path.basename(f))[0]) for f in files]
    base.bring(meshes, base.mesh_options)
    made = {}
    for _, folder, name in meshes:
        mesh = unreal.load_asset(f"{folder}/{name}")
        for index, slot in enumerate(mesh.static_materials):
            label = str(slot.material_slot_name)
            if label not in made:
                made[label] = base.instance(label, solid, solid, ROOT + "/Materials", ROOT + "/Textures/T_Clay_", GLOW)
            mesh.set_material(index, made[label])
        size = mesh.get_bounding_box()
        unreal.log(f"점토 {name} {[round(b - a, 2) for a, b in zip(size.min.to_tuple(), size.max.to_tuple())]} 삼각형 {mesh.get_num_triangles(0)}")
        base.ASSETS.save_loaded_asset(mesh)
    unreal.log(f"점토 가져오기 끝 텍스처 {len(jobs)}, 모델 {len(meshes)}, 재질 {len(made)}")


if __name__ == "__main__":
    main()
