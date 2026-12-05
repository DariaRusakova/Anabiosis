"""Author VisualPolish assets in UE 5.7.4. Existing source packages are never saved."""
import unreal, json, math
from pathlib import Path
P=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
ROOT='/Game/VisualPolish'
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
T=unreal.AssetToolsHelpers.get_asset_tools()
L=unreal.VisualPolishEditorLibrary
M=unreal.MaterialEditingLibrary
REPORT={'success':False,'assets':[]}
def save(obj):
 A.save_loaded_asset(obj,False); REPORT['assets'].append(obj.get_path_name()); return obj
def asset(name,cls,factory):
 return A.load_asset(ROOT+'/'+name) if A.does_asset_exist(ROOT+'/'+name) else T.create_asset(name,ROOT,cls,factory)
def duplicate(src,name):
 return A.load_asset(ROOT+'/'+name) if A.does_asset_exist(ROOT+'/'+name) else T.duplicate_asset(name,ROOT,unreal.load_asset(src))
def node(mat,cls,**props):
 n=M.create_material_expression(mat,cls)
 for k,v in props.items():n.set_editor_property(k,v)
 return n
def wire(a,b,pin='',output=''):assert M.connect_material_expressions(a,output,b,pin)
def prop(a,material,property,output=''):assert M.connect_material_property(a,output,property)
def parameter(mat,name,color):
 return node(mat,unreal.MaterialExpressionVectorParameter,parameter_name=name,default_value=unreal.LinearColor(*color))
def procedural_material(name,color,flame=False,decal=False,steam=False):
 mat=asset(name,unreal.Material,unreal.MaterialFactoryNew())
 M.delete_all_material_expressions(mat)
 mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
 mat.set_editor_property('two_sided',True)
 if decal:mat.set_editor_property('material_domain',unreal.MaterialDomain.MD_DEFERRED_DECAL)
 else:
  mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
  mat.set_editor_property('used_with_niagara_sprites',True)
 uv=node(mat,unreal.MaterialExpressionTextureCoordinate)
 time=node(mat,unreal.MaterialExpressionTime)
 custom=node(mat,unreal.MaterialExpressionCustom,output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1)
 inputs=[]
 for s in ['UV','T']:
  inp=unreal.CustomInput();inp.set_editor_property('input_name',s);inputs.append(inp)
 custom.set_editor_property('inputs',inputs)
 if flame:
  code='float2 p=UV*2-1; p.x+=0.18*sin(p.y*9-T*17)+0.08*sin(p.y*23+T*9); float d=length(p*float2(1.1,0.8)); float n=0.78+0.22*sin(p.x*15+p.y*21-T*24); return saturate(1-d)*n;'
 elif decal:
  code='float2 p=(UV-0.5)*2; float r=length(p); float edge=0.83+0.055*sin(atan2(p.y,p.x)*7)+0.025*sin(atan2(p.y,p.x)*13); return saturate((edge-r)*13)*0.62;'
 else:code='float2 p=(UV-.5)*2; return pow(saturate(1-dot(p,p)),2);'
 custom.set_editor_property('code',code)
 wire(uv,custom,'UV');wire(time,custom,'T')
 col=parameter(mat,'Color',color)
 if decal:
  prop(col,mat,unreal.MaterialProperty.MP_BASE_COLOR)
  rough=node(mat,unreal.MaterialExpressionConstant,r=.12);prop(rough,mat,unreal.MaterialProperty.MP_ROUGHNESS)
 else:
  mul=node(mat,unreal.MaterialExpressionMultiply);wire(col,mul,'A');wire(custom,mul,'B');prop(mul,mat,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
 opacity=custom
 if decal:
  fade=node(mat,unreal.MaterialExpressionDecalLifetimeOpacity)
  mul=node(mat,unreal.MaterialExpressionMultiply);wire(custom,mul,"A");wire(fade,mul,"B");opacity=mul
 if not decal:
  pc=node(mat,unreal.MaterialExpressionParticleColor)
  mul=node(mat,unreal.MaterialExpressionMultiply);wire(custom,mul,'A');wire(pc,mul,'B','A');opacity=mul
 prop(opacity,mat,unreal.MaterialProperty.MP_OPACITY)
 M.recompile_material(mat);return save(mat)
def text(obj,p,v):
 if not L.set_property_text(obj,p,v):raise RuntimeError(f'Cannot set {obj.get_name()}.{p}={v}')
def dist1(vmin,vmax=None):
 vmax=vmin if vmax is None else vmax
 return f'(Min={vmin},Max={vmax},Mode=UniformRange,ChannelConstantsAndRanges=({vmin},{vmax}))'
def dist2(vmin,vmax):
 return f'(Min=(X={vmin},Y={vmin}),Max=(X={vmax},Y={vmax}),Mode=UniformRange,ChannelConstantsAndRanges=({vmin},{vmax}))'
def system(name,material,burst=False,flame=False,steam=False,death=False):
 src='/Niagara/DefaultAssets/Templates/Systems/'+('DirectionalBurstLightweight' if burst else 'FountainLightweight')
 s=duplicate(src,name)
 for o in L.subobjects(s):
  cls=o.get_class().get_name()
  if cls=='NiagaraStatelessEmitter':
   text(o,'FixedBounds','(Min=(X=-1500,Y=-1500,Z=-1500),Max=(X=1500,Y=1500,Z=1500),IsValid=True)')
   if not burst:text(o,'SpawnInfos',f'((Type=Rate,Rate=(Min={32 if steam else 160},Max={32 if steam else 160},ChannelConstantsAndRanges=({32 if steam else 160}))))')
  if 'InitializeParticle' in cls:
   text(o,'LifetimeDistribution',dist1(.8,1.5) if steam else dist1(.32,.5) if flame else dist1(.25,.8))
   text(o,'SpriteSizeDistribution',dist2(28,50) if flame else dist2(25,55) if steam else dist2(5,16) if death else dist2(2,7))
  if 'AddVelocity' in cls:
   text(o,'ConeVelocityDistribution',dist1(900,1100) if flame else dist1(30,75) if steam else dist1(100,320) if death else dist1(60,180))
   text(o,'ConeAngle','9' if flame else '22' if steam else '75')
  if 'GravityForce' in cls and (flame or steam):text(o,'bModuleEnabled','False')
  if 'Drag' in cls:text(o,'bModuleEnabled','False' if flame else 'True')
 assert L.set_sprite_material(s,material)>0
 return save(s)
def tint_material(source,name,tint):
 original=source
 while isinstance(source,unreal.MaterialInstance):source=source.get_editor_property('parent')
 if not isinstance(source,unreal.Material):raise RuntimeError(str(original))
 base=duplicate(source.get_path_name(),'M_'+name)
 # Rebuild only on first authoring; source graphs remain intact.
 if 'VisualTint' not in [str(n) for n in M.get_vector_parameter_names(base)]:
  old=M.get_material_property_input_node(base,unreal.MaterialProperty.MP_BASE_COLOR)
  output=M.get_material_property_input_node_output_name(base,unreal.MaterialProperty.MP_BASE_COLOR)
  tintnode=parameter(base,'VisualTint',tint)
  mul=node(base,unreal.MaterialExpressionMultiply)
  if old:wire(old,mul,'A',output)
  else:
   white=node(base,unreal.MaterialExpressionConstant3Vector,constant=unreal.LinearColor(1,1,1,1));wire(white,mul,'A')
  wire(tintnode,mul,'B');prop(mul,base,unreal.MaterialProperty.MP_BASE_COLOR)
  flash=node(base,unreal.MaterialExpressionScalarParameter,parameter_name='HitFlash',default_value=0)
  bright=parameter(base,'FlashColor',(5,3,1,1));flashmul=node(base,unreal.MaterialExpressionMultiply);wire(flash,flashmul,'A');wire(bright,flashmul,'B')
  oldem=M.get_material_property_input_node(base,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
  if oldem:
   add=node(base,unreal.MaterialExpressionAdd);wire(oldem,add,'A');wire(flashmul,add,'B');flashmul=add
  prop(flashmul,base,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
 M.recompile_material(base);save(base)
 if isinstance(original,unreal.MaterialInstance):
  instance=duplicate(original.get_path_name(),'MI_'+name)
  M.set_material_instance_parent(instance,base)
  M.set_material_instance_vector_parameter_value(instance,'VisualTint',unreal.LinearColor(*tint))
  return save(instance)
 return base

def main():
 flame=procedural_material('M_Flame',(14,2.1,.12,1),flame=True)
 water=procedural_material('M_Splash',(.3,2.5,5,1))
 demon=procedural_material('M_Embers',(8,.2,.025,1))
 angel=procedural_material('M_HolySparks',(2.5,5,9,1))
 steam=procedural_material('M_Steam',(.38,.48,.58,1),steam=True)
 puddle=procedural_material('M_WaterPuddle',(.025,.16,.22,1),decal=True)
 effects={
 'flame_fx':system('NS_FlameStream',flame,flame=True),
 'water_fx':system('NS_WaterSplash',water,burst=True),
 'demon_hit_fx':system('NS_DemonHit',demon,burst=True),
 'angel_hit_fx':system('NS_AngelHit',angel,burst=True),
 'demon_death_fx':system('NS_DemonDeath',demon,burst=True,death=True),
 'angel_death_fx':system('NS_AngelDeath',angel,burst=True,death=True)}
 steamfx=system('NS_Steam',steam,steam=True)
 torchfx=system('NS_Torch',flame,steam=True)
 presets={}
 for name,bp,tint in [('Demon','BP_EnemyDemon',(1,1,1,1)),('FastDemon','BP_EnemyDemon',(.38,.035,.02,1)),('Angel','BP_EnemyAngel',(1,1,1,1)),('FlyingAngel','BP_EnemyAngel',(.65,.82,1,1))]:
  c=unreal.get_default_object(unreal.BlueprintEditorLibrary.generated_class(unreal.load_asset('/Game/Enemy/'+bp)))
  presets[name]=[tint_material(mat,f'{name}_{i}',tint) for i,mat in enumerate(c.mesh.get_materials()) if mat]
 source='/Game/LevelDesign/ThreeIslands/Build_001/L_ThreeIslands_001'
 target=ROOT+'/L_VisualPolish'
 if not A.does_asset_exist(target):A.duplicate_asset(source,target)
 levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
 if not levels.load_level(target):raise RuntimeError('Map load failed')
 world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
 gm=unreal.load_class(None,'/Game/Weapons/Elemental/Build_003/Blueprints/BP_ElementalGameMode.BP_ElementalGameMode_C')
 if not gm:raise RuntimeError('Prepared elemental weapon game mode missing')
 world.get_world_settings().set_editor_property('default_game_mode',gm)
 actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
 for a in actors.get_all_level_actors():
  if a.get_actor_label().startswith('VP_'):actors.destroy_actor(a)
 def spawn(cls,label,pos,rot=None):
  a=actors.spawn_actor_from_class(cls,unreal.Vector(*pos),rot or unreal.Rotator())
  a.set_actor_label('VP_'+label);a.set_folder_path('VisualPolish');return a
 d=spawn(unreal.VisualPolishDirector,'Director',(0,0,0))
 for p,v in effects.items():d.set_editor_property(p,v)
 d.set_editor_property('puddle_material',puddle)
 for n,mats in presets.items():
  propname={'Demon':'demon_materials','FastDemon':'fast_demon_materials','Angel':'angel_materials','FlyingAngel':'flying_angel_materials'}[n]
  d.set_editor_property(propname,mats)
 # Existing island accents establish the three factions' palette.
 for a in actors.get_all_level_actors():
  if isinstance(a,unreal.DirectionalLight):
   light=a.get_component_by_class(unreal.DirectionalLightComponent)
   light.set_editor_property('intensity',18000.)
   light.set_light_color(unreal.LinearColor(1,.81,.65,1))
   a.set_actor_rotation(unreal.Rotator(pitch=-32,yaw=-38,roll=0),False)
  if isinstance(a,unreal.SkyLight):a.get_component_by_class(unreal.SkyLightComponent).set_editor_property('intensity',1.)
 # Match landmark positions from the current map rather than moving gameplay actors.
 for ox,theme,color in [(-8500,'Angel',(.3,.65,1)),(0,'Base',(1,.5,.15)),(8500,'Demon',(1,.12,.025))]:
  for j,(x,y) in enumerate([(-380,-850),(380,-850),(-380,850),(380,850)]):
   z=190
   stand=spawn(unreal.StaticMeshActor,f'{theme}_TorchStand{j}',(ox+x,y,z-55))
   sc=stand.static_mesh_component;sc.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cylinder'));stand.set_actor_scale3d(unreal.Vector(.12,.12,1.1))
   fx=spawn(unreal.NiagaraActor,f'{theme}_Torch{j}',(ox+x,y,z))
   fx.get_component_by_class(unreal.NiagaraComponent).set_asset(torchfx)
   lamp=spawn(unreal.PointLight,f'{theme}_TorchLight{j}',(ox+x,y,z+30))
   lc=lamp.get_component_by_class(unreal.PointLightComponent);lc.set_mobility(unreal.ComponentMobility.MOVABLE);lc.set_editor_property('intensity',650.);lc.set_editor_property('attenuation_radius',450.);lc.set_editor_property('cast_shadows',False);lc.set_light_color(unreal.LinearColor(*color,1))
  for j,x in enumerate([-220,220]):
   fx=spawn(unreal.NiagaraActor,f'{theme}_Steam{j}',(ox+x,550,100));fx.get_component_by_class(unreal.NiagaraComponent).set_asset(steamfx)
  # Emissive portal ornaments around a non-blocking central landmark.
  for j in range(12):
   angle=j*math.tau/12
   orb=spawn(unreal.StaticMeshActor,f'{theme}_PortalRune{j}',(ox+math.cos(angle)*155,1200,340+math.sin(angle)*155))
   comp=orb.static_mesh_component;comp.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Sphere'));comp.set_material(0,angel if theme=='Angel' else demon if theme=='Demon' else flame);comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
   orb.set_actor_scale3d(unreal.Vector(.14,.14,.14))
 # Four editable named presets, inheriting existing AI and faction code.
 for name,parent,style in [('BP_EnemyDemonNormal','BP_EnemyDemon','Demon'),('BP_EnemyDemonFast','BP_EnemyDemon','FastDemon'),('BP_EnemyAngelNormal','BP_EnemyAngel','Angel'),('BP_EnemyAngelFlying','BP_EnemyAngel','FlyingAngel')]:
  bp=A.load_asset(ROOT+'/'+name)
  if not bp:
   factory=unreal.BlueprintFactory();factory.set_editor_property('parent_class',unreal.load_class(None,f'/Game/Enemy/{parent}.{parent}_C'))
   bp=T.create_asset(name,ROOT,unreal.Blueprint,factory)
  cdo=unreal.get_default_object(unreal.BlueprintEditorLibrary.generated_class(bp))
  if style in ['FastDemon','FlyingAngel']:
   tags=list(cdo.get_editor_property('tags'))
   tags.extend([unreal.Name('Enemy'),unreal.Name('Demon' if 'Demon' in style else 'Angel'),unreal.Name(style)])
   cdo.set_editor_property('tags',list(dict.fromkeys(tags)))
  unreal.BlueprintEditorLibrary.compile_blueprint(bp)
  assert unreal.ElementalWeaponEditorLibrary.is_blueprint_compiled(bp)
  save(bp)
 if not levels.save_current_level():raise RuntimeError('Could not save polished map')
 REPORT.update(success=True,map=target,lighting='Lumen dynamic; not baked',source_map=source)
 (P/'Saved/VisualPolish/setup.json').write_text(json.dumps(REPORT,indent=2),encoding='utf8')
main()



