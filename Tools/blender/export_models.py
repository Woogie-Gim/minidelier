"""모든 모델을 언리얼용 FBX로. 사용: blender --background --factory-startup --python 이파일 -- 저장폴더 [묶음 번호/묶음 수 또는 clay]

clay를 붙이면 점토 화풍 개선안만 Clay 폴더에 저장. 부품은 Parts, 집 받침과 물은 Houses, 가구와 도구는 Furniture 폴더. 블렌더 1을 1cm로 내보냄
"""
import sys
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bases
import clay_parts
import furniture
import houses
import world_parts


def jobs():
    for name, (_, make) in world_parts.PARTS.items():
        yield f"Parts/SM_{name}", lambda name=name, make=make: make(name)
    for name, info in houses.HOUSES.items():
        yield f"Houses/SM_base_{name}", lambda name=name, info=info: bases.make(name, info["radius"], info["yaw"], False)
    yield "Houses/SM_water_cliff", lambda: bases.make_water(houses.HOUSES["cliff"]["yaw"])
    for name in furniture.FURNITURE:
        yield f"Furniture/SM_{name}", lambda name=name: furniture.make(name)


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    out = Path(args[0]).resolve()
    clay = args[1:] == ["clay"]
    part, parts = map(int, args[1].split("/")) if len(args) > 1 and not clay else (0, 1)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.preferences.addon_enable(module="io_scene_fbx")
    for index, (path, make) in enumerate(clay_parts.jobs() if clay else jobs()):
        if index % parts != part:
            continue
        file = out / (path + ".fbx")
        file.parent.mkdir(parents=True, exist_ok=True)
        mesh = make()
        obj = bpy.data.objects.new(file.stem, mesh)
        bpy.context.scene.collection.objects.link(obj)
        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.export_scene.fbx(filepath=str(file), use_selection=True, object_types={"MESH"}, global_scale=0.01, mesh_smooth_type="FACE", use_tspace=False, add_leaf_bones=False, bake_anim=False)
        print("EXPORT", path, len(mesh.polygons), [round(v, 2) for v in obj.dimensions], [m.name for m in mesh.materials])
        bpy.data.objects.remove(obj)


if __name__ == "__main__":
    main()
