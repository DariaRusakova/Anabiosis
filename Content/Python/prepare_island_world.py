"""Apply baked-material usage, stable bridge seams, player start and ambient layout only to the polish map."""
import unreal as u
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
E=u.get_editor_subsystem(u.EditorActorSubsystem)
L=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert L.load_level('/Game/VisualPolish/L_VisualPolish')
actors=E.get_all_level_actors()
sky=A.load_asset('/Game/VisualPolish/M_IslandSky')
materials=set()
for a in actors:
    if not isinstance(a,u.StaticMeshActor):continue
    for mat in a.static_mesh_component.get_materials():
        if isinstance(mat,u.Material) and mat.get_path_name().startswith('/Game/'):
            materials.add(mat)
for source in ['/Game/Models/rock_tower/Materials/Material_002','/Game/Models/stylized_rock/Materials/Rock_MAT','/Game/Models/Zyklus15_Zeile7/tripo_mat_5f703562']:
    instance=A.load_asset(source)
    parent=instance
    while isinstance(parent,u.MaterialInstanceConstant):
        parent=parent.get_editor_property('parent')
    if isinstance(parent,u.Material) and parent.get_path_name().startswith('/Game/'):
        materials.add(parent)
for mat in materials:
    if not mat.get_editor_property('used_with_static_lighting'):
        mat.set_editor_property('used_with_static_lighting',True)
        u.MaterialEditingLibrary.recompile_material(mat)
        assert A.save_loaded_asset(mat,False)
        u.log('ISLAND material '+mat.get_path_name())
for a in actors:
    label=a.get_actor_label()
    if isinstance(a,u.PlayerStart):
        a.set_actor_location_and_rotation(u.Vector(-520,-2130,115),u.Rotator(pitch=7,yaw=75),False,False)
        a.set_actor_label('Hub_PlayerStart')
    if label=='SM_SkySphere':
        a.static_mesh_component.set_material(0,sky)
    if isinstance(a,u.StaticMeshActor) and '_Bridge' in label and ('_Deck' in label or '_Rail' in label):
        _,ext=a.get_actor_bounds(False)
        if abs(ext.x-181)<.15:
            scale=a.get_actor_scale3d()
            pos=a.get_actor_location()
            center=a.get_actor_bounds(False)[0]
            a.set_actor_scale3d(u.Vector(scale.x*180/ext.x,scale.y,scale.z))
            a.set_actor_location(pos+center-a.get_actor_bounds(False)[0],False,False)
    if isinstance(a,u.StaticMeshActor) and ('_Paving_' in label or '_PortalRune' in label or '_TorchStand' in label):
        a.static_mesh_component.set_editor_property('ld_max_draw_distance',14000.)
    if isinstance(a,u.PointLight) and '_TorchLight' in label:
        light=a.get_component_by_class(u.PointLightComponent)
        light.set_editor_property('max_draw_distance',8500.)
        light.set_editor_property('max_distance_fade_range',1800.)
        light.set_editor_property('intensity',16000.)
        light.set_editor_property('attenuation_radius',510.)
        light.set_light_color(u.LinearColor(1,.28,.065))
for faction,x in [('Angel',-9700),('Demon',9700)]:
    label='VP_Reinforcement_'+faction
    if not any(a.get_actor_label()==label for a in actors):
        source=next(a for a in actors if a.get_actor_label()=='BP_Spawn'+faction)
        actor=E.spawn_actor_from_class(source.get_class(),u.Vector(x,1300,120))
        actor.set_actor_label(label)
        actor.set_folder_path('VisualPolish')
assert L.save_current_level()
u.log('ISLAND saved map')
