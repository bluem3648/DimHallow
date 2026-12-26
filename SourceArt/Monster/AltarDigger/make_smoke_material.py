"""죽은 제단 괴물을 덮는 연기 재질 M_AltarDigger_Smoke를 만든다. UnrealEditor-Cmd -run=pythonscript -script=... 로 실행."""
import unreal

PATH = '/Game/Monster/AltarDigger/M_AltarDigger_Smoke'
TEXTURE = '/Game/NiagaraExamples/Textures/Sprites/T_SmokePuffLight_EOO_Loop'  # 8x8 그림, R 불빛 G 차폐 A 불투명도
UV_CODE = '''float2 p = UV - 0.5;
float s, c; sincos(Angle, s, c);
p = float2(p.x * c - p.y * s, p.x * s + p.y * c) + 0.5;
float inside = all(p > 0.0) && all(p < 1.0) ? 1.0 : 0.0;
float f = floor(fmod(Frame, 64.0));
return float3((clamp(p, 0.01, 0.99) + float2(fmod(f, 8.0), floor(f / 8.0))) / 8.0, inside);'''

L = unreal.MaterialEditingLibrary
P = unreal.MaterialProperty
# 코드가 불러 쓰는 재질이라 열린 채로는 노드를 지울 수 없다(엔진이 멈춘다). 고칠 때는 uasset 파일을 먼저 지우고 돌린다
if unreal.EditorAssetLibrary.does_asset_exist(PATH):
    raise RuntimeError(PATH + ' 파일을 지우고 다시 실행하세요')
folder, name = PATH.rsplit('/', 1)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('two_sided', True)


def node(cls, x, y, **props):
    e = L.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def link(a, out, b, pin):
    assert L.connect_material_expressions(a, out, b, pin), (a.get_name(), out, b.get_name(), pin)


def param(name, value, y):
    return node(unreal.MaterialExpressionScalarParameter, -1300, y, parameter_name=name, default_value=value)


inputs = []
for name in ('UV', 'Frame', 'Angle'):
    i = unreal.CustomInput()
    i.set_editor_property('input_name', name)
    inputs.append(i)
uv = node(unreal.MaterialExpressionCustom, -1000, 0, code=UV_CODE, inputs=inputs, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
link(node(unreal.MaterialExpressionTextureCoordinate, -1300, -120), '', uv, 'UV')
link(param('Frame', 0.0, 0), '', uv, 'Frame')
link(param('Angle', 0.0, 100), '', uv, 'Angle')
xy = node(unreal.MaterialExpressionComponentMask, -780, -40, r=True, g=True, b=False, a=False)
inside = node(unreal.MaterialExpressionComponentMask, -780, 100, r=False, g=False, b=True, a=False)
link(uv, '', xy, '')
link(uv, '', inside, '')

texture = unreal.load_asset(TEXTURE)
srgb = texture.get_editor_property('srgb')
masks = texture.get_editor_property('compression_settings') == unreal.TextureCompressionSettings.TC_MASKS
kind = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if srgb else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS if masks else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
smoke = node(unreal.MaterialExpressionTextureSample, -560, 0, texture=texture, sampler_type=kind)
link(xy, '', smoke, 'UVs')

color = node(unreal.MaterialExpressionVectorParameter, -560, -260, parameter_name='Color', default_value=unreal.LinearColor(0.09, 0.075, 0.06, 1.0))
shade = node(unreal.MaterialExpressionMultiply, -260, -160)
link(color, '', shade, 'A')
link(smoke, 'G', shade, 'B')
L.connect_material_property(shade, '', P.MP_BASE_COLOR)
L.connect_material_property(node(unreal.MaterialExpressionConstant, -260, -40, r=1.0), '', P.MP_ROUGHNESS)
L.connect_material_property(node(unreal.MaterialExpressionConstant, -260, 0, r=0.0), '', P.MP_SPECULAR)

a = node(unreal.MaterialExpressionMultiply, -380, 160)
link(smoke, 'A', a, 'A')
link(inside, '', a, 'B')
b = node(unreal.MaterialExpressionMultiply, -240, 200)
link(a, '', b, 'A')
link(param('Opacity', 1.0, 260), '', b, 'B')
sat = node(unreal.MaterialExpressionSaturate, -160, 200)
link(b, '', sat, '')
# 바닥과 만나는 선이 칼로 자른 듯 보이지 않게
fade = node(unreal.MaterialExpressionDepthFade, -80, 200, fade_distance_default=12.0)
link(sat, '', fade, 'Opacity')
L.connect_material_property(fade, '', P.MP_OPACITY)

L.recompile_material(mat)
unreal.log('SMOKE saved %s sampler %s' % (unreal.EditorAssetLibrary.save_loaded_asset(mat), kind))
