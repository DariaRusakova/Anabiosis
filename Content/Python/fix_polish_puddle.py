import unreal
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
L=unreal.VisualPolishEditorLibrary
M=unreal.MaterialEditingLibrary
mat=unreal.load_asset('/Game/VisualPolish/M_WaterPuddle')
fade=M.create_material_expression(mat,unreal.MaterialExpressionScalarParameter)
fade.set_editor_property('parameter_name','PuddleFade');fade.set_editor_property('default_value',1.)
for o in L.subobjects(mat):
 if o.get_class().get_name()=='MaterialExpressionMultiply':
  desc=L.describe_object(o)
  for p in ['A','B']:
   line=next((s for s in desc.splitlines() if s.startswith(p+'=')),'')
   if 'DecalLifetimeOpacity' in line:
    assert L.set_property_text(o,p,f'(Expression=MaterialExpressionScalarParameter\'{fade.get_path_name()}\')')
M.recompile_material(mat);A.save_loaded_asset(mat,False)
