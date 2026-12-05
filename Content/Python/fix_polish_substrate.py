"""Connect explicit Substrate front-material graphs for the project's Substrate renderer."""
import unreal,re
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
L=unreal.VisualPolishEditorLibrary
M=unreal.MaterialEditingLibrary

def connect(obj,p,source,index=0):
 value=f'(Expression={source.get_class().get_name()}\'{source.get_path_name()}\',OutputIndex={index})'
 assert L.set_property_text(obj,p,value),(obj,p,value)
for p in A.list_assets('/Game/VisualPolish',recursive=True):
 if not p.rsplit('/',1)[-1].startswith('M_'):continue
 mat=unreal.load_asset(p)
 if not isinstance(mat,unreal.Material):continue
 data=next(x for x in L.subobjects(mat) if x.get_class().get_name()=='MaterialEditorOnlyData')
 desc=L.describe_object(data)
 def output_index(prop):
  line=next((x for x in desc.splitlines() if x.startswith(prop+'=')),'')
  match=re.search(r'OutputIndex=(\d+)',line)
  return int(match.group(1)) if match else 0
 if 'FrontMaterial=(Expression=None' not in desc:continue
 if any(t in mat.get_name() for t in ['Demon','Angel']):mat.set_editor_property('used_with_skeletal_mesh',True)
 decal=mat.get_editor_property('material_domain')==unreal.MaterialDomain.MD_DEFERRED_DECAL
 unlit=mat.get_editor_property('shading_model')==unreal.MaterialShadingModel.MSM_UNLIT
 cls=unreal.MaterialExpressionSubstrateUnlitBSDF if unlit else unreal.MaterialExpressionSubstrateSlabBSDF
 bsdf=M.create_material_expression(mat,cls)
 em=M.get_material_property_input_node(mat,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
 if em:
  if 'Angel' in mat.get_name():
   tint=M.create_material_expression(mat,unreal.MaterialExpressionVectorParameter);tint.set_editor_property('parameter_name','VisualTint');tint.set_editor_property('default_value',unreal.LinearColor(1,1,1,1))
   mult=M.create_material_expression(mat,unreal.MaterialExpressionMultiply)
   connect(mult,'A',em);connect(mult,'B',tint);em=mult
  connect(bsdf,'EmissiveColor',em)
 if not unlit:
  for mp,pn in [(unreal.MaterialProperty.MP_BASE_COLOR,'DiffuseAlbedo'),(unreal.MaterialProperty.MP_ROUGHNESS,'Roughness'),(unreal.MaterialProperty.MP_NORMAL,'Normal')]:
   n=M.get_material_property_input_node(mat,mp)
   if n:
    out=M.get_material_property_input_node_output_name(mat,mp)
    names=list(M.get_material_expression_input_names(bsdf))
    # Use native property names for editor-only Substrate inputs.
    connect(bsdf,pn,n,output_index({'DiffuseAlbedo':'BaseColor','Roughness':'Roughness','Normal':'Normal'}[pn]))
 opacity=M.get_material_property_input_node(mat,unreal.MaterialProperty.MP_OPACITY)
 if decal and opacity:
  fade=M.create_material_expression(mat,unreal.MaterialExpressionDecalLifetimeOpacity)
  mult=M.create_material_expression(mat,unreal.MaterialExpressionMultiply)
  connect(mult,'A',opacity);connect(mult,'B',fade);opacity=mult
 if opacity and mat.get_editor_property('blend_mode')!=unreal.BlendMode.BLEND_OPAQUE:
  weight=M.create_material_expression(mat,unreal.MaterialExpressionSubstrateWeight)
  connect(weight,'A',bsdf);connect(weight,'Weight',opacity,0 if decal else output_index('Opacity'));bsdf=weight
 connect(data,'FrontMaterial',bsdf)
 M.recompile_material(mat)
 A.save_loaded_asset(mat,False)
 unreal.log('VP_SUBSTRATE '+p)


