import unreal
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
materials=[]
for p in A.list_assets('/Game/VisualPolish',recursive=True):
 if p.rsplit('/',1)[-1].startswith('M_'):
  m=unreal.load_asset(p)
  if isinstance(m,unreal.Material):
   unreal.log('VP_COMPILE '+p)
   unreal.MaterialEditingLibrary.recompile_material(m)
   materials.append(m)
unreal.VisualPolishEditorLibrary.finish_compilation()
for m in materials:A.save_loaded_asset(m,False)
unreal.VisualPolishEditorLibrary.finish_compilation()
unreal.log('VP_COMPILE FINISHED')
