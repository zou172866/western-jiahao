"""Create HDR additive unlit emissive vertex-color material /Game/Frontier/Materials/M_FrontierVfxEmissive for combat tracers, explosions, projectiles & grapple cable."""
import unreal as ue

ASSET = ue.EditorAssetLibrary
ME = ue.MaterialEditingLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
DST = "/Game/Frontier/Materials"
NAME = "M_FrontierVfxEmissive"
PATH = f"{DST}/{NAME}"

if ASSET.does_asset_exist(PATH):
    mat = ASSET.load_asset(PATH)
else:
    mat = TOOLS.create_asset(NAME, DST, ue.Material, ue.MaterialFactoryNew())

assert mat is not None, "Failed to create M_FrontierVfxEmissive"
ME.delete_all_material_expressions(mat)
mat.set_editor_property("blend_mode", ue.BlendMode.BLEND_ADDITIVE)
mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property("two_sided", True)

vc = ME.create_material_expression(mat, ue.MaterialExpressionVertexColor, -520, -80)
boost = ME.create_material_expression(mat, ue.MaterialExpressionScalarParameter, -520, 120)
boost.set_editor_property("parameter_name", "EmissiveBoost")
boost.set_editor_property("default_value", 2.8)
mul = ME.create_material_expression(mat, ue.MaterialExpressionMultiply, -240, 0)

ME.connect_material_expressions(vc, "", mul, "A")
ME.connect_material_expressions(boost, "", mul, "B")
ME.connect_material_property(mul, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
ME.recompile_material(mat)
assert ASSET.save_loaded_asset(mat, only_if_is_dirty=False)
ue.log("FRONTIER_VFX_MAT_READY " + PATH)
