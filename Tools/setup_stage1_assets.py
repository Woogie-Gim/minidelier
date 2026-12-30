"""1단계 에셋 생성. 언리얼 에디터의 파이썬에서 실행. 이미 있는 에셋은 건드리지 않음"""
import os

import unreal

MATERIAL = "/Game/Materials/M_MdlPart"
LEVEL = "/Game/Maps/L_Workbench"
AUDIO = "/Game/Audio/Temp"


def make_material():
    if unreal.EditorAssetLibrary.does_asset_exist(MATERIAL):
        return "있음"
    folder, name = MATERIAL.rsplit("/", 1)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    material = tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    lib = unreal.MaterialEditingLibrary

    color = lib.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -700, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    lib.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # 인스턴스별 강조. 일반 메시는 0
    glow = lib.create_material_expression(material, unreal.MaterialExpressionPerInstanceCustomData, -700, 250)
    glow.set_editor_property("data_index", 0)
    glow.set_editor_property("const_default_value", 0.0)
    tint = lib.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -700, 400)
    tint.set_editor_property("constant", unreal.LinearColor(0.35, 0.28, 0.14, 1.0))
    emissive = lib.create_material_expression(material, unreal.MaterialExpressionMultiply, -400, 300)
    lib.connect_material_expressions(glow, "", emissive, "A")
    lib.connect_material_expressions(tint, "", emissive, "B")
    lib.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    rough = lib.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 150)
    rough.set_editor_property("r", 0.65)
    lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    lib.set_base_material_usage(material, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    lib.recompile_material(material)
    return unreal.EditorAssetLibrary.save_asset(MATERIAL)


def import_sounds():
    source = os.path.join(unreal.SystemLibrary.get_project_directory(), "SourceAssets", "Audio")
    tasks = []
    for file in sorted(os.listdir(source)):
        name = os.path.splitext(file)[0]
        if file.endswith(".wav") and not unreal.EditorAssetLibrary.does_asset_exist(f"{AUDIO}/{name}"):
            task = unreal.AssetImportTask()
            task.filename = os.path.join(source, file)
            task.destination_path = AUDIO
            task.automated = True
            task.save = True
            tasks.append(task)
    if tasks:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    return unreal.EditorAssetLibrary.list_assets(AUDIO)


def make_level():
    if unreal.EditorAssetLibrary.does_asset_exist(LEVEL):
        return "있음"
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    levels.new_level(LEVEL)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 100))
    return levels.save_current_level()


RESULT = {"material": str(make_material()), "sounds": [str(s) for s in import_sounds()], "level": str(make_level())}
print(RESULT)
