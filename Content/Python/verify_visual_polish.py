"""Read-only asset checks plus Blueprint compilation in UE5.7.4."""
import unreal,json
from pathlib import Path
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
L=unreal.VisualPolishEditorLibrary
checks=[]
def check(name,value):
 checks.append({'name':name,'passed':bool(value)})
 if not value:raise RuntimeError(name)
check('engine 5.7.4',unreal.SystemLibrary.get_engine_version().startswith('5.7.4'))
for name in ['BP_EnemyDemonNormal','BP_EnemyDemonFast','BP_EnemyAngelNormal','BP_EnemyAngelFlying']:
 bp=unreal.load_asset('/Game/VisualPolish/'+name)
 check(name+' exists',isinstance(bp,unreal.Blueprint))
 unreal.BlueprintEditorLibrary.compile_blueprint(bp)
 check(name+' compiles',unreal.ElementalWeaponEditorLibrary.is_blueprint_compiled(bp))
for name in ['NS_FlameStream','NS_WaterSplash','NS_DemonHit','NS_AngelHit','NS_DemonDeath','NS_AngelDeath','NS_Steam','NS_Torch']:
 fx=unreal.load_asset('/Game/VisualPolish/'+name)
 check(name+' Niagara',isinstance(fx,unreal.NiagaraSystem))
 check(name+' sprite renderer',any(o.get_class().get_name()=='NiagaraSpriteRendererProperties' for o in L.subobjects(fx)))
puddle=unreal.get_default_object(unreal.VisualPuddle)
check('puddle defaults five seconds',abs(puddle.get_editor_property('initial_life_span')-5)<.001)
check('puddle fade material parameter','PuddleFade' in [str(x) for x in unreal.MaterialEditingLibrary.get_scalar_parameter_names(unreal.load_asset('/Game/VisualPolish/M_WaterPuddle'))])
for p in A.list_assets('/Game/VisualPolish'):
 if p.rsplit('/',1)[-1].startswith('M_'):
  m=unreal.load_asset(p)
  if not isinstance(m,unreal.Material):continue
  data=next(o for o in L.subobjects(m) if o.get_class().get_name()=='MaterialEditorOnlyData')
  check(m.get_name()+' front material','FrontMaterial=(Expression=None' not in L.describe_object(data))
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
check('playable map loads',levels.load_level('/Game/VisualPolish/L_VisualPolish'))
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
check('one director',sum(isinstance(a,unreal.VisualPolishDirector) for a in actors)==1)
check('torches',sum('TorchStand' in a.get_actor_label() for a in actors)==12)
check('steam',sum('_Steam' in a.get_actor_label() for a in actors)==6)
check('portal accents',sum('_PortalRune' in a.get_actor_label() for a in actors)==36)
check('baked GI volume',any(a.get_actor_label()=='VP_BakedLighting' for a in actors))
check('three Lightmass importance volumes',sum(a.get_actor_label().startswith('VP_Importance_') for a in actors)==3)
P=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
(P/'Saved/VisualPolish/asset-checks.json').write_text(json.dumps({'passed':True,'checks':checks},indent=2),encoding='utf8')
unreal.log('VP_ASSET_CHECKS PASS '+str(len(checks)))

