"""Apply the modular art to both island maps. Original mesh components retain collision and navigation."""
import sys, math, unreal as u
from pathlib import Path
from collections import defaultdict
sys.path.insert(0,str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir()))/'Python'))
from three_islands_layout import make_layout

V,R=u.Vector,u.Rotator
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
kit='/Game/VisualPolish/Meridian/'
library={}

def asset(name):
    if name not in library:
        obj=u.load_asset(kit+name)
        assert obj,name
        library[name]=obj
    return library[name]

layout={p['id']:p for p in make_layout()['pieces']}
kit_for={'SM_cube':'Course','SM_slab':'Block','SM_column':'Flute','SM_dwarf':'Obelisk',
         'SM_pillar':'Spire','SM_cliff':'Escarpment','SM_crystal':'Glass','SM_arch':'Vault',
         'SM_rock_tower':'SpireRock','SM_lava':'Cinder','SM_rock_big':'Crag','SM_basalt':'Reef',
         'SM_stairs':'Tread','SM_ruined_arcade':'Ruin','SM_rock':'Scree'}

# Keep flat walkways on continuous box collision. Non-planar scenery uses
# the visible triangles on the original static actor so navigation still sees it.
solid={'Escarpment','Glass','Keel','Ruin','Flute','Spire','Obelisk','Vault','Cinder','Scree','Crag','Reef','SpireRock'}
def prepare_collision():
    editor=u.get_editor_subsystem(u.EditorAssetSubsystem)
    for kind in sorted(solid | {'Oracle','QuillWing','Codex','Ring'}):
        model=asset('SM_'+kind)
        body=model.get_editor_property('body_setup')
        assert body and body.get_outer()==model,kind
        flag=u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
        if body.get_editor_property('collision_trace_flag')!=flag or not body.get_editor_property('double_sided_geometry'):
            body.set_editor_property('collision_trace_flag',flag)
            body.set_editor_property('double_sided_geometry',True)
            assert editor.save_loaded_asset(model,False)

def vector(p):return p.x,p.y,p.z
def rotate(r,v):
    p,y,b=map(math.radians,(r.pitch,r.yaw,r.roll))
    sp,sy,sb=map(math.sin,(p,y,b))
    cp,cy,cb=map(math.cos,(p,y,b))
    return (V(cp*cy,cp*sy,sp)*v.x+V(sb*sp*cy-cb*sy,sb*sp*sy+cb*cy,-sb*cp)*v.y+
            V(-cb*sp*cy-sb*sy,-cb*sp*sy+sb*cy,cb*cp)*v.z)
def size(mesh):
    b=mesh.get_bounding_box()
    return (b.min+b.max)*.5,b.max-b.min

def install(path):
    assert levels.load_level(path)
    all_actors=list(actors.get_all_level_actors())
    existing={a.get_actor_label():a for a in all_actors}
    groups=defaultdict(list)
    originals=[]
    for a in all_actors:
        label=a.get_actor_label()
        if any(label.startswith(('VP_'+side+'_PortalRune','Ruins_'+side+'_Veil',
                'Ruins_'+side+'_Glow','Ruins_'+side+'_Sparks','Ruins_'+side+'_Foot'))
                for side in ('Angel','Demon')):
            assert actors.destroy_actor(a)
            continue
        if not isinstance(a,u.StaticMeshActor):continue
        if '_PortalRune' in label:
            a.set_actor_enable_collision(True)
            a.static_mesh_component.set_collision_profile_name('BlockAll')
        folder=str(a.get_folder_path())
        if not folder.startswith(('ThreeIslands/','VisualPolish/Ruins/')):continue
        c=a.static_mesh_component
        mesh=c.get_editor_property('static_mesh')
        if not mesh:continue
        kind=kit_for.get(mesh.get_name().replace('SM_Bake_',''))
        if mesh.get_path_name().startswith(kit) and mesh.get_name()[3:] in solid:
            kind=mesh.get_name()[3:]
        if label in layout and layout[label]['role']=='stairs':kind='Tread'
        if not kind:continue
        if '_Paving_' in label:kind='Flag'
        elif '_Deck' in label:kind='Bridge'
        elif '_Lintel' in label or '_Band' in label:kind='Lintel'
        elif '_Rail' in label:kind='Rail'
        elif 'CrystalFoundation' in label:kind='Keel'
        theme='Choir' if 'Angel' in folder else 'Caldera' if 'Demon' in folder else 'Atrium'
        rotation=c.get_world_rotation()
        offset,dims=size(mesh)
        old=c.get_world_scale()
        ext=V(*(abs(v*s) for v,s in zip(vector(dims),vector(old))))
        center=c.get_world_location()+rotate(rotation,offset*old)
        # The rear middle pillars originally occupied the two forum doorways.
        if label.endswith(('ForumColonnade-1_C1_1','ForumColonnade1_C1_1')):
            center.x=math.copysign(1960,center.x)
            center.y=1650
        if kind=='Tread':
            # Fit to the measured walkable run rather than the old staircase's tall handrails.
            stair=layout[label]
            ext=V(*stair['size'])
            center=V(*stair['location'])+V(0,0,ext.z*.5)
            rotation=R(yaw=stair['yaw'])
        if kind=='Flag' and ext.z<7:
            ext.z=8
            center.z=1
        pivot,new_size=size(asset('SM_'+kind))
        factor=V(*(d/s for d,s in zip(vector(ext),vector(new_size))))
        origin=center-rotate(rotation,pivot*factor)
        tr=u.Transform(location=origin,rotation=rotation,scale=factor)
        # Each physical piece owns one collider, shared with the visible instance.
        a.modify()
        c.modify()
        a.set_actor_enable_collision(True)
        c.set_editor_property('use_default_collision',False)
        c.set_collision_profile_name('BlockAll')
        if kind=='Tread':
            # Align the top of a continuous ramp to the centre of every visible tread.
            # A capsule can snag on the bevel of the first step even below MaxStepHeight.
            a.modify()
            c.modify()
            c.set_static_mesh(u.load_asset('/Engine/BasicShapes/Cube'))
            c.set_editor_property('use_default_collision',False)
            c.set_collision_profile_name('BlockAll')
            c.set_editor_property('can_character_step_up_on',u.CanBeCharacterBase.ECB_YES)
            slope=R(roll=-math.degrees(math.atan2(ext.z,ext.y)),yaw=rotation.yaw)
            ramp_center=center+rotate(rotation,V(0,-ext.y/32,0))-rotate(slope,V(0,0,12))
            scale=V(ext.x,math.hypot(ext.y,ext.z),24)*.01
            a.set_actor_transform(u.Transform(location=ramp_center,rotation=slope,scale=scale),False,True)
            # Bridge the final half-tread to the terrace for narrow traces and feet.
            cap_name='Landing_'+label
            cap=existing.get(cap_name) or actors.spawn_actor_from_class(u.StaticMeshActor,V())
            cap.set_actor_label(cap_name)
            cap.set_folder_path('Meridian/Collision')
            part=cap.static_mesh_component
            part.modify()
            part.set_static_mesh(c.get_editor_property('static_mesh'))
            part.set_collision_profile_name('BlockAll')
            part.set_visibility(False)
            part.set_hidden_in_game(True)
            part.set_cast_shadow(False)
            pos=center+rotate(rotation,V(0,ext.y*15.5/32,ext.z*.5-12))
            cap.set_actor_transform(u.Transform(location=pos,rotation=rotation,scale=V(ext.x,ext.y/32,24)*.01),False,True)
        elif kind in solid and c.get_collision_enabled()!=u.CollisionEnabled.NO_COLLISION and a.get_actor_enable_collision():
            a.modify()
            c.modify()
            c.set_static_mesh(asset('SM_'+kind))
            a.set_actor_transform(tr,False,True)
            assert c.get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN)==u.CollisionResponseType.ECR_BLOCK,label
        groups[theme,kind].append(tr)
        originals.append(c)
    assert len(originals)>=950,len(originals)
    for (theme,kind),transforms in sorted(groups.items()):
        label='Meridian_'+theme+'_'+kind
        batch=existing.get(label) or actors.spawn_actor_from_class(u.IslandModuleBatch,V())
        batch.set_actor_label(label)
        batch.set_folder_path('Meridian/'+theme)
        comp=batch.get_editor_property('geometry')
        comp.modify()
        comp.clear_instances()
        comp.set_static_mesh(asset('SM_'+kind))
        comp.set_material(0,asset('M_'+theme))
        comp.set_cast_shadow(kind not in ('Flag','Glass'))
        comp.add_instances(transforms,False,True,False)
        assert comp.get_instance_count()==len(transforms)
        assert comp.get_collision_enabled()==u.CollisionEnabled.NO_COLLISION
    for c in originals:
        c.modify()
        c.set_visibility(False)
        c.set_hidden_in_game(True)
    # Preserve the exact actor referenced by the quest HUD, including its definition component.
    giver=next(a for a in all_actors if a.get_class().get_name()=='BP_QuestAngel_C')
    original=giver.get_component_by_class(u.SkeletalMeshComponent)
    original.modify()
    original.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    original.set_visibility(False,False)
    original.set_hidden_in_game(True,False)
    guide=existing.get('Meridian_Advisor') or actors.spawn_actor_from_class(u.IslandAdvisor,giver.get_actor_location(),giver.get_actor_rotation())
    guide.set_actor_label('Meridian_Advisor')
    guide.set_folder_path('Meridian/Atrium')
    for key,mesh in [('robes','Oracle'),('left_wing','QuillWing'),('right_wing','QuillWing'),('codex','Codex'),('nimbus','Ring')]:
        comp=guide.get_editor_property(key)
        comp.modify()
        comp.set_static_mesh(asset('SM_'+mesh))
        comp.set_collision_profile_name('BlockAllDynamic')
    rule=u.AttachmentRule.KEEP_WORLD
    guide.attach_to_actor(giver,'',rule,rule,rule,False)
    u.log('MERIDIAN placed '+str(len(originals))+' pieces in '+str(len(groups))+' batches on '+path)
    assert levels.save_current_level()
    u.log('MERIDIAN saved '+path)

prepare_collision()
for path in ['/Game/Maps/L_VisualPolish','/Game/Maps/L_ThreeIslands_001']:
    install(path)
