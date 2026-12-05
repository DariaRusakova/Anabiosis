"""Clip world-space fire sprites to the current weapon trace using a per-component MID."""
import unreal
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
M=unreal.MaterialEditingLibrary
L=unreal.VisualPolishEditorLibrary
mat=unreal.load_asset('/Game/VisualPolish/M_Flame')
def node(cls,**props):
 o=M.create_material_expression(mat,cls)
 for k,v in props.items():o.set_editor_property(k,v)
 return o
def connect(o,p,src):
 assert L.set_property_text(o,p,f'(Expression={src.get_class().get_name()}\'{src.get_path_name()}\')')
if 'ClipEnabled' not in [str(x) for x in M.get_scalar_parameter_names(mat)]:
 custom=node(unreal.MaterialExpressionCustom,output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1)
 inputs=[]
 for name in ['World','Origin','Direction','Range','Enabled']:
  i=unreal.CustomInput();i.set_editor_property('input_name',name);inputs.append(i)
 custom.set_editor_property('inputs',inputs)
 custom.set_editor_property('code','float a=dot(World-Origin,Direction); return lerp(1,saturate(min(a,Range-a)*2),Enabled);')
 values=[node(unreal.MaterialExpressionWorldPosition),node(unreal.MaterialExpressionVectorParameter,parameter_name='ClipOrigin',default_value=unreal.LinearColor(0,0,0,1)),node(unreal.MaterialExpressionVectorParameter,parameter_name='ClipDirection',default_value=unreal.LinearColor(0,0,1,1)),node(unreal.MaterialExpressionScalarParameter,parameter_name='ClipLength',default_value=100000),node(unreal.MaterialExpressionScalarParameter,parameter_name='ClipEnabled',default_value=0)]
 for name,v in zip(['World','Origin','Direction','Range','Enabled'],values):assert M.connect_material_expressions(v,'',custom,name)
 opacity=M.get_material_property_input_node(mat,unreal.MaterialProperty.MP_OPACITY)
 mult=node(unreal.MaterialExpressionMultiply);connect(mult,'A',opacity);connect(mult,'B',custom)
 weight=next(o for o in L.subobjects(mat) if o.get_class().get_name()=='MaterialExpressionSubstrateWeight')
 connect(weight,'Weight',mult)
 M.recompile_material(mat);A.save_loaded_asset(mat,False)
for name in ['NS_FlameStream','NS_Torch']:
 s=unreal.load_asset('/Game/VisualPolish/'+name)
 assert L.set_sprite_material(s,mat)>0
 A.save_loaded_asset(s,False)
