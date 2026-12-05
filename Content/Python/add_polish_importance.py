import unreal
L=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert L.load_level('/Game/VisualPolish/L_VisualPolish')
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
names={a.get_actor_label() for a in E.get_all_level_actors()}
for x in [-8500,0,8500]:
 if f'VP_Importance_{x}' not in names:
  assert unreal.VisualPolishEditorLibrary.add_importance_volume(world,unreal.Vector(x,0,1000),unreal.Vector(7000,10000,5000))
assert L.save_current_level()
unreal.log('VP_IMPORTANCE_VOLUMES_READY')
