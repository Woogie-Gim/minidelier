"""모델, 텍스처, 재질, 소리, 그림을 언리얼로 가져옴. 에디터를 끈 상태에서 실행

UnrealEditor-Cmd.exe Minidelier.uproject -run=pythonscript -AllowCommandletRendering -script="Tools/import_assets.py"
원본을 고쳤으면 다시 실행. 같은 이름은 새 내용으로 바꿈
"""
import glob
import json
import os

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE = os.path.join(ROOT, "SourceAssets")
LIB = unreal.MaterialEditingLibrary
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
BASES = ["Brick", "Clay", "Cloth", "Glass", "Metal", "Plant", "Stone", "Wood"]
PALETTE = json.load(open(os.path.join(ROOT, "Tools", "palette24.json"), encoding="utf-8"))
# 밤에 빛나는 세기. 노란 등은 낮에도 색이 보이게 낮춤
GLOW = {"Glass_yellow": 1.6, "Glass_sky": 0.9, "Glass_mint": 0.12}


def bring(jobs, setup=None):
    """(원본, 폴더, 이름) 목록을 한꺼번에 가져옴"""
    tasks = []
    for file, folder, name in jobs:
        task = unreal.AssetImportTask()
        task.filename, task.destination_path, task.destination_name = file, folder, name
        task.automated, task.replace_existing, task.replace_existing_settings, task.save = True, True, True, False
        if setup:
            setup(task)
        tasks.append(task)
    TOOLS.import_asset_tasks(tasks)
    missing = [j[2] for j in jobs if not ASSETS.does_asset_exist(f"{j[1]}/{j[2]}")]
    if missing:
        raise RuntimeError(f"가져오지 못함: {missing}")


def textures():
    jobs = [(os.path.join(SOURCE, "Textures", f"T_{b}_{s}.png"), "/Game/Materials/Textures", f"T_{b}_{s}") for b in BASES for s in "MN"]
    bring(jobs)
    for _, folder, name in jobs:
        texture = unreal.load_asset(f"{folder}/{name}")
        texture.set_editor_property("srgb", False)
        normal = name.endswith("_N")
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if normal else unreal.TextureCompressionSettings.TC_MASKS)
        ASSETS.save_loaded_asset(texture)
    pictures = [(f, "/Game/UI", os.path.splitext(os.path.basename(f))[0]) for f in sorted(glob.glob(os.path.join(SOURCE, "UI", "*.png")))]
    if pictures:
        bring(pictures)
        for _, folder, name in pictures:
            texture = unreal.load_asset(f"{folder}/{name}")
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
            texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
            ASSETS.save_loaded_asset(texture)
    return len(jobs), len(pictures)


def new_material(path):
    if ASSETS.does_asset_exist(path):
        material = unreal.load_asset(path)
        LIB.delete_all_material_expressions(material)
        return material
    folder, name = path.rsplit("/", 1)
    return TOOLS.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())


class Graph:
    """재질 노드를 짧게 잇는 도구"""

    def __init__(self, material):
        self.material, self.y = material, -600

    def node(self, kind, inputs=(), **values):
        self.y += 90
        made = LIB.create_material_expression(self.material, getattr(unreal, "MaterialExpression" + kind), -900, self.y)
        for key, value in values.items():
            made.set_editor_property(key, value)
        for pin, source in dict(inputs).items():
            out = ""
            if isinstance(source, tuple):
                source, out = source
            if not LIB.connect_material_expressions(source, out, made, pin):
                raise RuntimeError(f"연결 실패 {kind}.{pin}")
        return made

    def multiply(self, a, b):
        return self.node("Multiply", {"A": a, "B": b})

    def add(self, a, b):
        return self.node("Add", {"A": a, "B": b})

    def constant(self, value):
        return self.node("Constant", r=value)

    def color(self, r, g, b):
        return self.node("Constant3Vector", constant=unreal.LinearColor(r, g, b, 1))

    def primitive(self, name, index):
        return self.node("ScalarParameter", parameter_name=name, default_value=0.0, use_custom_primitive_data=True, primitive_data_index=index)

    def out(self, source, prop, pin=""):
        if not LIB.connect_material_property(source, pin, getattr(unreal.MaterialProperty, prop)):
            raise RuntimeError(f"연결 실패 {prop}")


def surface(path, glass, spread=0.12):
    """모든 부품의 바탕. spread는 부품끼리의 밝기 차이. 값 번호는 MdlVisual::EPrimitiveData와 같음"""
    material = new_material(path)
    if glass:
        material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    g = Graph(material)
    masks = g.node("TextureSampleParameter2D", parameter_name="Masks", texture=unreal.load_asset("/Game/Materials/Textures/T_Wood_M"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    bumps = g.node("TextureSampleParameter2D", parameter_name="Bumps", texture=unreal.load_asset("/Game/Materials/Textures/T_Wood_N"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    tint = g.node("VectorParameter", parameter_name="Color", default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1))
    # 부품마다 밝기를 조금씩 다르게
    vary = g.add(g.multiply(g.node("PerInstanceRandom"), g.constant(spread)), g.constant(1.98 - spread / 2))
    base = g.multiply(tint, g.multiply((masks, "R"), vary))
    g.out(base, "MP_BASE_COLOR")
    g.out(masks, "MP_ROUGHNESS", "G")
    g.out(bumps, "MP_NORMAL")
    g.out(g.node("ScalarParameter", parameter_name="Metallic", default_value=0.0), "MP_METALLIC")
    # 가리킨 부품과 서랍, 틀린 서랍, 밤의 창
    mark = g.add(g.node("PerInstanceCustomData", data_index=0, const_default_value=0.0), g.primitive("Glow", 1))
    glow = g.multiply(mark, g.color(0.35, 0.26, 0.12))
    alert = g.multiply(g.primitive("Alert", 2), g.color(0.6, 0.06, 0.03))
    night = g.multiply(g.multiply(g.primitive("Night", 0), g.node("ScalarParameter", parameter_name="NightGlow", default_value=0.0)), g.node("VectorParameter", parameter_name="NightColor", default_value=unreal.LinearColor(1.0, 0.62, 0.26, 1)))
    g.out(g.add(g.add(glow, alert), night), "MP_EMISSIVE_COLOR")
    if glass:
        g.out(g.node("ScalarParameter", parameter_name="Opacity", default_value=0.42), "MP_OPACITY")
    LIB.set_base_material_usage(material, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    LIB.recompile_material(material)
    ASSETS.save_loaded_asset(material)
    return material


def falling_water():
    material = new_material("/Game/Materials/M_MdlWater")
    g = Graph(material)
    place = g.node("WorldPosition")
    flat = g.node("ComponentMask", {"": place}, r=False, g=True, b=False, a=False)
    high = g.node("ComponentMask", {"": place}, r=False, g=False, b=True, a=False)
    speed = g.add(high, g.multiply(g.node("Time"), g.constant(26.0)))
    uv = g.node("AppendVector", {"A": g.multiply(flat, g.constant(0.16)), "B": g.multiply(speed, g.constant(0.022))})
    foam = g.node("TextureSample", {"UVs": uv}, texture=unreal.load_asset("/Game/Materials/Textures/T_Cloth_M"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    streak = g.node("TextureSample", {"UVs": g.multiply(uv, g.constant(2.3))}, texture=unreal.load_asset("/Game/Materials/Textures/T_Wood_M"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    mix = g.node("Saturate", {"": g.multiply(g.add(g.add((foam, "R"), (streak, "R")), g.constant(-0.86)), g.constant(3.2))})
    g.out(g.node("LinearInterpolate", {"A": g.color(0.20, 0.48, 0.66), "B": g.color(0.86, 0.92, 0.94), "Alpha": mix}), "MP_BASE_COLOR")
    g.out(g.constant(0.22), "MP_ROUGHNESS")
    material.set_editor_property("two_sided", True)
    LIB.recompile_material(material)
    ASSETS.save_loaded_asset(material)
    return material


def linear(code):
    values = [int(code[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return [v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in values]


def instance(name, solid, glass):
    folder = "/Game/Materials/Parts"
    path = f"{folder}/MI_{name}"
    if not ASSETS.does_asset_exist(path):
        TOOLS.create_asset(f"MI_{name}", folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    made = unreal.load_asset(path)
    base, color = name.split("_")
    LIB.set_material_instance_parent(made, glass if name == "Glass_mint" else solid)
    LIB.set_material_instance_texture_parameter_value(made, "Masks", unreal.load_asset(f"/Game/Materials/Textures/T_{base}_M"))
    LIB.set_material_instance_texture_parameter_value(made, "Bumps", unreal.load_asset(f"/Game/Materials/Textures/T_{base}_N"))
    LIB.set_material_instance_vector_parameter_value(made, "Color", unreal.LinearColor(*linear(PALETTE[color]), 1))
    LIB.set_material_instance_scalar_parameter_value(made, "Metallic", 1.0 if base == "Metal" else 0.0)
    LIB.set_material_instance_scalar_parameter_value(made, "NightGlow", GLOW.get(name, 0.0))
    LIB.update_material_instance(made)
    ASSETS.save_loaded_asset(made)
    return made


def mesh_options(task):
    options = unreal.FbxImportUI()
    options.import_mesh, options.import_materials, options.import_textures, options.import_as_skeletal = True, False, False, False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = options.static_mesh_import_data
    data.combine_meshes, data.auto_generate_collision, data.generate_lightmap_u_vs, data.remove_degenerates = True, True, False, True
    data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    data.vertex_color_import_option = unreal.VertexColorImportOption.IGNORE
    task.options = options


def meshes(solid, glass, water):
    jobs = []
    for folder in ("Parts", "Houses", "Furniture"):
        for file in sorted(glob.glob(os.path.join(SOURCE, "Models", folder, "*.fbx"))):
            jobs.append((file, f"/Game/{folder}", os.path.splitext(os.path.basename(file))[0]))

    bring(jobs, mesh_options)
    made, sizes = {}, {}
    for _, folder, name in jobs:
        mesh = unreal.load_asset(f"{folder}/{name}")
        for index, slot in enumerate(mesh.static_materials):
            label = str(slot.material_slot_name)
            if name == "SM_water_cliff":
                mesh.set_material(index, water)
                continue
            if label.count("_") != 1 or label.split("_")[1] not in PALETTE:
                raise RuntimeError(f"{name}의 재질 이름 오류: {label}")
            made[label] = made.get(label) or instance(label, solid, glass)
            mesh.set_material(index, made[label])
        size = mesh.get_bounding_box()
        sizes[name] = [round(b - a, 2) for a, b in zip(size.min.to_tuple(), size.max.to_tuple())]
        ASSETS.save_loaded_asset(mesh)
    return len(jobs), len(made), sizes


def sounds():
    jobs = []
    for file in sorted(glob.glob(os.path.join(SOURCE, "Audio", "*.wav"))):
        name = os.path.splitext(os.path.basename(file))[0]
        if name != "sfx_place":
            jobs.append((file, "/Game/Audio", name))
    bring(jobs)
    for _, folder, name in jobs:
        sound = unreal.load_asset(f"{folder}/{name}")
        if name.startswith("music_") or name == "sfx_waterfall":
            sound.set_editor_property("looping", True)
            # 소리가 작아져도 멈추지 않아야 악기끼리 박자가 맞음
            sound.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
        ASSETS.save_loaded_asset(sound)
    return len(jobs)


def main():
    report = {"textures": textures()}
    solid = surface("/Game/Materials/M_MdlSurface", False)
    glass = surface("/Game/Materials/M_MdlGlass", True)
    report["meshes"], report["materials"], report["sizes"] = meshes(solid, glass, falling_water())
    report["sounds"] = sounds()
    out = os.path.join(ROOT, "Saved", "import_report.json")
    json.dump(report, open(out, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    unreal.log("가져오기 끝 " + str({k: v for k, v in report.items() if k != "sizes"}))


if __name__ == "__main__":
    main()
