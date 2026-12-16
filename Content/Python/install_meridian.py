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
        if not isinstance(a,u.StaticMeshActor):continue
        label=a.get_actor_label()
        folder=str(a.get_folder_path())
        if not folder.startswith(('ThreeIslands/','VisualPolish/Ruins/')):continue
        c=a.static_mesh_component
        mesh=c.get_editor_property('static_mesh')
        if not mesh:continue
        kind=kit_for.get(mesh.get_name().replace('SM_Bake_',''))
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
    original.set_visibility(False,False)
    original.set_hidden_in_game(True,False)
    guide=existing.get('Meridian_Advisor') or actors.spawn_actor_from_class(u.IslandAdvisor,giver.get_actor_location(),giver.get_actor_rotation())
    guide.set_actor_label('Meridian_Advisor')
    guide.set_folder_path('Meridian/Atrium')
    for key,mesh in [('robes','Oracle'),('left_wing','QuillWing'),('right_wing','QuillWing'),('codex','Codex'),('nimbus','Ring')]:
        comp=guide.get_editor_property(key)
        comp.set_static_mesh(asset('SM_'+mesh))
    rule=u.AttachmentRule.KEEP_WORLD
    guide.attach_to_actor(giver,'',rule,rule,rule,False)
    u.log('MERIDIAN placed '+str(len(originals))+' pieces in '+str(len(groups))+' batches on '+path)
    assert levels.save_current_level()
    u.log('MERIDIAN saved '+path)

for path in ['/Game/VisualPolish/L_VisualPolish','/Game/LevelDesign/ThreeIslands/Build_001/L_ThreeIslands_001']:
    install(path)
