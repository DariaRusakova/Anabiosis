import unreal
A=unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
T=unreal.AssetToolsHelpers.get_asset_tools()
E=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
S=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.new_object(unreal.StaticMeshEditorSubsystem)
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
levels.load_level('/Game/VisualPolish/L_VisualPolish')
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors=E.get_all_level_actors();byname={a.get_actor_label():a for a in actors}
name='/Game/VisualPolish/SM_Bake_Torch'
mesh=A.load_asset(name) if A.does_asset_exist(name) else T.duplicate_asset('SM_Bake_Torch','/Game/VisualPolish',unreal.load_asset('/Game/Models/column-torch/source/ColumnLight02'))
b=S.get_lod_build_settings(mesh,0);b.set_editor_property('generate_lightmap_u_vs',True);b.set_editor_property('src_lightmap_index',0);b.set_editor_property('dst_lightmap_index',1)
S.set_lod_build_settings(mesh,0,b);mesh.set_editor_property('light_map_coordinate_index',1);mesh.set_editor_property('light_map_resolution',64);A.save_loaded_asset(mesh,False)
ignore=[a for a in actors if a.get_actor_label().startswith('VP_')]
def ground(a):
 p=a.get_actor_location()
 hit=unreal.SystemLibrary.line_trace_single(world,unreal.Vector(p.x,p.y,p.z+200),unreal.Vector(p.x,p.y,-1500),unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,True,ignore,unreal.DrawDebugTrace.NONE)
 return hit.get_editor_property('impact_point').z if hit else 0.
for a in actors:
 label=a.get_actor_label()
 if 'VP_' in label and 'TorchStand' in label:
  pos=a.get_actor_location();z=ground(a)
  box=mesh.get_bounding_box();scale=150/(box.max.z-box.min.z)
  a.static_mesh_component.set_static_mesh(mesh)
  a.set_actor_scale3d(unreal.Vector(scale,scale,scale));a.set_actor_location(unreal.Vector(pos.x,pos.y,z-box.min.z*scale),False,False)
  fx=byname.get(label.replace('TorchStand','Torch'));light=byname.get(label.replace('TorchStand','TorchLight'))
  if fx:fx.set_actor_location(unreal.Vector(pos.x,pos.y,z+156),False,False)
  if light:light.set_actor_location(unreal.Vector(pos.x,pos.y,z+180),False,False)
 if label.startswith('VP_') and '_Steam' in label:
  pos=a.get_actor_location();a.set_actor_location(unreal.Vector(pos.x,pos.y,ground(a)+3),False,False)
fog=byname.get('VP_Atmosphere')
if not fog:
 fog=E.spawn_actor_from_class(unreal.ExponentialHeightFog,unreal.Vector(0,0,30));fog.set_actor_label('VP_Atmosphere');fog.set_folder_path('VisualPolish')
c=fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
c.set_editor_property('fog_density',.004);c.set_editor_property('fog_height_falloff',.18);c.set_editor_property('start_distance',1000.)
c.set_editor_property('enable_volumetric_fog',True)
pp=byname['VP_BakedLighting'];settings=pp.get_editor_property('settings')
settings.set_editor_property('override_motion_blur_amount',True);settings.set_editor_property('motion_blur_amount',.1)
pp.set_editor_property('settings',settings)
assert levels.save_current_level()

