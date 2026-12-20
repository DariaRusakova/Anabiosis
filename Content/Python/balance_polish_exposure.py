"""Keep unlit project characters and VFX readable under physical daylight exposure."""
import unreal,re
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
M=unreal.MaterialEditingLibrary
L=unreal.VisualPolishEditorLibrary
for p in A.list_assets('/Game/VisualPolish'):
 if not p.rsplit('/',1)[-1].startswith('M_'):continue
 mat=unreal.load_asset(p)
 if not isinstance(mat,unreal.Material):continue
 for o in L.subobjects(mat):
  if o.get_class().get_name()!='MaterialExpressionSubstrateUnlitBSDF':continue
  line=next((s for s in L.describe_object(o).splitlines() if s.startswith('EmissiveColor=')),'')
  if 'EyeAdaptationInverse' in line:continue
  source=re.search(r"Expression=\"?([^']+)'([^']+)'",line)
  index=re.search(r'OutputIndex=(\d+)',line)
  if not source:continue
  inv=M.create_material_expression(mat,unreal.MaterialExpressionEyeAdaptationInverse)
  assert L.set_property_text(inv,'LightValueInput',f'(Expression={source.group(1)}\'{source.group(2)}\',OutputIndex={index.group(1) if index else 0})')
  alpha=M.create_material_expression(mat,unreal.MaterialExpressionConstant);alpha.set_editor_property('r',1.)
  assert L.set_property_text(inv,'AlphaInput',f'(Expression=MaterialExpressionConstant\'{alpha.get_path_name()}\')')
  assert L.set_property_text(o,'EmissiveColor',f'(Expression=MaterialExpressionEyeAdaptationInverse\'{inv.get_path_name()}\')')
 M.recompile_material(mat);A.save_loaded_asset(mat,False)
