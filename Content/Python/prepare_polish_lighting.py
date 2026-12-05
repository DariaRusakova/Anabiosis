"""Prepare only the polish map for CPU Lightmass; source meshes are duplicated before UV changes."""
import unreal
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
T=unreal.AssetToolsHelpers.get_asset_tools()
E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
S=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.new_object(unreal.StaticMeshEditorSubsystem)
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
levels.load_level('/Game/VisualPolish/L_VisualPolish')
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property('force_no_precomputed_lighting',False)
# Existing source maps keep Lumen. This copied map explicitly selects baked GI.
pp=next((a for a in E.get_all_level_actors() if a.get_actor_label()=='VP_BakedLighting'),None)
if not pp:
 pp=E.spawn_actor_from_class(unreal.PostProcessVolume,unreal.Vector())
 pp.set_actor_label('VP_BakedLighting');pp.set_folder_path('VisualPolish')
pp.set_editor_property('unbound',True)
pp.set_editor_property('priority',100.)
settings=pp.get_editor_property('settings')
settings.set_editor_property('override_dynamic_global_illumination_method',True)
settings.set_editor_property('dynamic_global_illumination_method',unreal.DynamicGlobalIlluminationMethod.NONE)
settings.set_editor_property('override_reflection_method',True)
settings.set_editor_property('reflection_method',unreal.ReflectionMethod.SCREEN_SPACE)
pp.set_editor_property('settings',settings)
clones={}
for a in E.get_all_level_actors():
 if isinstance(a,unreal.DirectionalLight):a.get_component_by_class(unreal.DirectionalLightComponent).set_mobility(unreal.ComponentMobility.STATIONARY)
 if isinstance(a,unreal.SkyLight):a.get_component_by_class(unreal.SkyLightComponent).set_mobility(unreal.ComponentMobility.STATIONARY)
 if not isinstance(a,unreal.StaticMeshActor):continue
 c=a.static_mesh_component
 mesh=c.get_editor_property('static_mesh')
 if not mesh:continue
 if a.get_actor_label().startswith('VP_'):
  if 'TorchStand' in a.get_actor_label():
   torch=unreal.load_asset('/Game/Models/column-torch/source/ColumnLight02')
   if isinstance(torch,unreal.StaticMesh):
    box=torch.get_bounding_box();height=box.max.z-box.min.z
    if height>0:
     c.set_static_mesh(torch);a.set_actor_scale3d(unreal.Vector(150/height,150/height,150/height))
     loc=a.get_actor_location();a.set_actor_location(unreal.Vector(loc.x,loc.y,100-box.min.z*150/height),False,False)
  continue
 if c.get_editor_property('mobility')!=unreal.ComponentMobility.STATIC:continue
 if mesh.get_path_name().startswith('/Engine/'):continue
 if S.get_num_uv_channels(mesh,0)>1:continue
 path=mesh.get_path_name()
 if path not in clones:
  name='SM_Bake_'+mesh.get_name()
  copy=A.load_asset('/Game/VisualPolish/'+name) if A.does_asset_exist('/Game/VisualPolish/'+name) else T.duplicate_asset(name,'/Game/VisualPolish',mesh)
  b=S.get_lod_build_settings(copy,0)
  b.set_editor_property('generate_lightmap_u_vs',True)
  b.set_editor_property('src_lightmap_index',0);b.set_editor_property('dst_lightmap_index',1)
  S.set_lod_build_settings(copy,0,b)
  copy.set_editor_property('light_map_coordinate_index',1)
  copy.set_editor_property('light_map_resolution',64)
  A.save_loaded_asset(copy,False);clones[path]=copy
 c.set_static_mesh(clones[path])
assert levels.save_current_level()
unreal.log('VP_BAKE_PREPARED '+str(len(clones)))


