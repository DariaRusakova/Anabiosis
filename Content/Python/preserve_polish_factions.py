import unreal
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
for name,faction in [('BP_EnemyDemonNormal','Demon'),('BP_EnemyDemonFast','Demon'),('BP_EnemyAngelNormal','Angel'),('BP_EnemyAngelFlying','Angel')]:
 bp=unreal.load_asset('/Game/VisualPolish/'+name)
 cdo=unreal.get_default_object(unreal.BlueprintEditorLibrary.generated_class(bp))
 tags=[str(x) for x in cdo.get_editor_property('tags')]
 tags=list(dict.fromkeys(tags+['Enemy',faction]))
 cdo.set_editor_property('tags',[unreal.Name(x) for x in tags])
 A.save_loaded_asset(bp,False)
