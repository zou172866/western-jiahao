"""Create stylized vertex-color material /Game/Frontier/Materials/M_AtlasVertexColor for Stage 5 Atlas maps."""
import unreal as ue

ASSET = ue.EditorAssetLibrary
ME = ue.MaterialEditingLibrary
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
DST = "/Game/Frontier/Materials"
NAME = "M_AtlasVertexColor"
PATH = f"{DST}/{NAME}"

if ASSET.does_asset_exist(PATH):
    mat = ASSET.load_asset(PATH)
else:
    mat = TOOLS.create_asset(NAME, DST, ue.Material, ue.MaterialFactoryNew())

assert mat is not None, "Failed to create M_AtlasVertexColor"
ME.delete_all_material_expressions(mat)
mat.set_editor_property("two_sided", True)

vc = ME.create_material_expression(mat, ue.MaterialExpressionVertexColor, -400, -120)
rough = ME.create_material_expression(mat, ue.MaterialExpressionConstant, -400, 80)
rough.set_editor_property("r", 0.78)
metal = ME.create_material_expression(mat, ue.MaterialExpressionConstant, -400, 200)
metal.set_editor_property("r", 0.08)

ME.connect_material_property(vc, "", ue.MaterialProperty.MP_BASE_COLOR)
ME.connect_material_property(rough, "", ue.MaterialProperty.MP_ROUGHNESS)
ME.connect_material_property(metal, "", ue.MaterialProperty.MP_METALLIC)
ME.recompile_material(mat)
assert ASSET.save_loaded_asset(mat, only_if_is_dirty=False)
ue.log("ATLAS_MAT_READY " + PATH)
