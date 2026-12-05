"""Enable native weapon visuals on the current player without changing its Blueprint identity."""
import unreal,json
from pathlib import Path
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
T=unreal.AssetToolsHelpers.get_asset_tools()
L=unreal.VisualPolishEditorLibrary
P=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
bp=unreal.load_asset('/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter')
old_names={o.get_name() for o in L.subobjects(bp) if o.get_class().get_name()=='SCS_Node'}
loadout=[]
for name,old,gun in [('DA_Flamethrower','DA_flamethrower','BP_weponFireGun'),('DA_WaterGun','DA_water_pistol','BP_weponWaterGun')]:
 path='/Game/VisualPolish/'+name
 definition=A.load_asset(path) if A.does_asset_exist(path) else T.duplicate_asset(name,'/Game/VisualPolish',unreal.load_asset('/Game/Weapons/Elemental/Build_003/Definitions/'+old))
 gun_class=unreal.load_class(None,f'/Game/FirstPersonFire/{gun}.{gun}_C')
 definition.set_editor_property('stream_range',unreal.get_default_object(gun_class).get_editor_property('Long'))
 if name=='DA_WaterGun':definition.set_editor_property('stream_material',unreal.load_asset('/Game/VisualPolish/M_Splash'))
 assert A.save_loaded_asset(definition,False)
 loadout.append(definition)
unreal.BlueprintEditorLibrary.reparent_blueprint(bp,unreal.load_class(None,'/Script/Anabiosis.ElementalFirstPersonCharacter'))
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.ElementalWeaponEditorLibrary.is_blueprint_compiled(bp)
cls=unreal.BlueprintEditorLibrary.generated_class(bp)
cdo=unreal.get_default_object(cls)
cdo.set_editor_property('weapon_loadout',loadout)
cdo.set_editor_property('require_visual_director',True)
new_names={o.get_name() for o in L.subobjects(bp) if o.get_class().get_name()=='SCS_Node'}
assert old_names==new_names,('Gameplay component nodes changed',old_names,new_names)
assert cdo.get_editor_property('require_visual_director')
assert len(cdo.get_editor_property('weapon_loadout'))==2
assert A.save_loaded_asset(bp,False)
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert levels.load_level('/Game/VisualPolish/L_VisualPolish')
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
gm=unreal.load_class(None,'/Game/FirstPerson/Blueprints/BP_FirstPersonGameMode.BP_FirstPersonGameMode_C')
assert unreal.get_default_object(gm).get_editor_property('default_pawn_class')==cls
world.get_world_settings().set_editor_property('default_game_mode',gm)
assert levels.save_current_level()
report={'success':True,'player':cls.get_path_name(),'component_nodes_preserved':sorted(old_names),'game_mode':gm.get_path_name(),'loadout':[d.get_path_name() for d in loadout],'combat':'Existing Blueprint input handlers and firing loop retained; native visuals require map director'}
(P/'Saved/VisualPolish/gameplay-setup.json').write_text(json.dumps(report,indent=2),encoding='utf8')
unreal.log('VP_GAMEPLAY_SETUP PASS')
