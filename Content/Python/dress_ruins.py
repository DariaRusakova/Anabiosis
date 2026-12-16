"""Dress only the visual polish level. Run after ruins_materials.py, then bake the level."""
import math
import unreal as u
E=u.get_editor_subsystem(u.EditorActorSubsystem)
L=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert L.load_level('/Game/VisualPolish/L_VisualPolish')
V,R=u.Vector,u.Rotator
def load(name):
    obj=u.load_asset(name if name.startswith('/') else '/Game/VisualPolish/'+name)
    assert obj,name
    return obj
actors={a.get_actor_label():a for a in E.get_all_level_actors()}
mats={k:load('MI_Masonry_'+k) for k in ('Base','Angel','Demon')}
plane=load('/Engine/BasicShapes/Plane')
slab=load('SM_Bake_SM_slab')
def part(name,mesh,mat,pos,dimensions,rot=R(),far=11500):
    label='Ruins_'+theme+'_'+name
    a=actors.get(label) or E.spawn_actor_from_class(u.StaticMeshActor,V(*pos))
    a.set_actor_label(label)
    a.set_folder_path('VisualPolish/Ruins/'+theme)
    c=a.static_mesh_component
    c.set_mobility(u.ComponentMobility.MOVABLE)
    c.set_static_mesh(mesh)
    c.set_material(0,mat)
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    c.set_cast_shadow(False)
    c.set_editor_property('ld_max_draw_distance',float(far))
    a.set_actor_rotation(rot,False)
    box=mesh.get_bounding_box()
    size=box.max-box.min
    a.set_actor_scale3d(V(*(s/max(.01,b) for s,b in zip(dimensions,(size.x,size.y,size.z)))))
    a.set_actor_location(a.get_actor_location()+V(*pos)-a.get_actor_bounds(False)[0],False,False)
    return a
# Preserve imported texture bindings and instance overrides without editing engine plugins.
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
M=u.MaterialEditingLibrary
def local_copy(obj):
    prefix='Torch_' if obj.get_path_name().startswith('/Game/Models/column-torch/source/Material_002.') else ''
    path='/Game/VisualPolish/Stone_'+prefix+obj.get_name()
    if A.does_asset_exist(path):return A.load_asset(path)
    parent=local_copy(obj.get_editor_property('parent')) if isinstance(obj,u.MaterialInstanceConstant) else None
    duplicate=A.duplicate_asset(obj.get_path_name(),path)
    assert duplicate,path
    if parent:
        M.set_material_instance_parent(duplicate,parent)
        M.update_material_instance(duplicate)
    else:
        duplicate.set_editor_property('used_with_static_lighting',True)
        assert u.VisualPolishEditorLibrary.set_property_text(duplicate,'bUsedWithNanite','True')
        M.recompile_material(duplicate)
    assert A.save_loaded_asset(duplicate,False)
    return duplicate
# More than one imported instance can share a plugin master. Check every slot.
for actor in actors.values():
    if not isinstance(actor,u.StaticMeshActor):continue
    comp=actor.static_mesh_component
    for idx,m in enumerate(comp.get_materials()):
        if not m or not m.get_path_name().startswith('/Game/Models/'):continue
        root=m
        while isinstance(root,u.MaterialInstanceConstant):root=root.get_editor_property('parent')
        if isinstance(root,u.Material) and not root.get_editor_property('used_with_static_lighting'):
            u.log('RUINS adapt '+m.get_path_name())
            comp.set_material(idx,local_copy(m))
count=0
for label,a in actors.items():
    if not isinstance(a,u.StaticMeshActor) or label.startswith('Ruins_'):continue
    c=a.static_mesh_component
    for i,m in enumerate(c.get_materials()):
        if m and m.get_name() in ('M_Neutral_floor','M_Angel_floor','M_Demon_floor'):
            key=m.get_name().split('_')[1]
            c.set_material(i,mats.get(key,mats['Base']))
            count+=1
    if '_Paving_' in label:
        # Embed underside in substrate instead of resting two faces at z=0.
        o,b=a.get_actor_bounds(False)
        if b.z<3.9:
            scale=a.get_actor_scale3d()
            a.set_actor_scale3d(V(scale.x,scale.y,scale.z*4/b.z))
            a.set_actor_location(a.get_actor_location()+V(o.x,o.y,1)-a.get_actor_bounds(False)[0],False,False)
        c.set_cast_shadow(False)
    if '_RimRock' in label:
        o,b=a.get_actor_bounds(False)
        if abs(o.z+b.z)<1.:
            a.set_actor_location(a.get_actor_location()-V(0,0,6),False,False)
    if '_Deck' in label and '_Bridge' in label:
        # Keep collision continuous but separate the walkable surface from the island lip.
        o,b=a.get_actor_bounds(False)
        if o.z+b.z<3:
            a.set_actor_location(a.get_actor_location()+V(0,0,4-o.z-b.z),False,False)
    if '_Rail' in label and '_Bridge' in label:
        o,b=a.get_actor_bounds(False)
        if o.z-b.z<3:
            a.set_actor_location(a.get_actor_location()+V(0,0,4-o.z+b.z),False,False)
u.log('RUINS material overrides '+str(count))
for theme,x,y,z,radius,light in [('Base',0,1200,235,213,(1,.35,.08)),('Angel',-8500,2260,820,194,(.35,.7,1)),('Demon',8500,2260,820,194,(1,.065,.018))]:
    floor=0 if theme=='Base' else 600
    door=load('MI_EclipseGate_'+theme)
    dust=load('MI_DriftingAsh_'+theme)
    width=radius*2.38
    part('Veil',plane,door,(x,y-23,z),(width,width,.01),R(roll=90))
    for j in range(12):
        # Reuse the original twelve anchors as keystones.
        a=actors['VP_'+theme+'_PortalRune'+str(j)]
        ang=math.tau*j/12
        c=a.static_mesh_component
        c.set_mobility(u.ComponentMobility.MOVABLE)
        c.set_static_mesh(slab)
        c.set_material(0,mats['Demon' if theme=='Demon' else 'Base'])
        c.set_cast_shadow(False)
        c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        box=slab.get_bounding_box()
        size=box.max-box.min
        a.set_actor_scale3d(V(radius*.455/size.x,42/size.y,(51 if j%3==0 else 29)/size.z))
        a.set_actor_rotation(R(pitch=90+j*30),False)
        center=V(x+radius*math.cos(ang),y,z+radius*math.sin(ang))
        a.set_actor_location(a.get_actor_location()+center-a.get_actor_bounds(False)[0],False,False)
    for sign in (-1,1):
        for j in range(3):
            part(f'Foot{sign}_{j}',slab,mats[theme],(x+sign*radius*.77,y,floor+17+j*34),
                 (115-18*j,102-15*j,33),R(yaw=sign*j*4))
        part(f'Sparks{sign}',plane,dust,(x+sign*radius*.89,y-75,z),(350,520,.01),R(roll=90,yaw=sign*30),6500)
        for j in range(2):
            part(f'Air{sign}_{j}',plane,dust,(x+sign*(1100+j*1080),-990+j*2010,235+j*140),
                 (1110,620,.01),R(roll=90,yaw=sign*(40+j*61)),6000)
    # Side courses wrap only the solid outer corners, leaving stair openings untouched.
    for s in (-1,1):
        px=x+s*(850 if theme=='Base' else 1050)
        py=800 if theme=='Base' else 950
        height=360 if theme=='Base' else 600
        for j,(size,h,level) in enumerate([(115,60,30),(74,height-121,height/2),(112,58,height-30)]):
            part(f'Buttress{s}_{j}',slab,mats[theme],(px,py,level),(size,size,h))
        for j in (0,1):
            part(f'Band{s}_{j}',slab,mats[theme],(px+s*(320 if theme=='Base' else -320),py,36+j*(height-72)),(545,43,42))
        # Hanging blades below exposed island edges keep bridge sight lines clear.
        for j in range(3):
            for side in (-1,1):
                a=math.radians(49+j*16)
                h=(710,1150,540)[j]
                part(f'Shard{s}_{side}_{j}',load('SM_Bake_SM_crystal'),load('/Game/LevelDesign/ThreeIslands/Build_001/Materials/M_crystal_source'),
                     (x+s*3210*math.cos(a),side*3210*math.sin(a),-140-h*.5),
                     (330,380,h),R(pitch=180+s*14,yaw=j*72,roll=side*11),15200)
    label='Ruins_'+theme+'_Glow'
    a=actors.get(label) or E.spawn_actor_from_class(u.PointLight,V(x,y-95,z))
    a.set_actor_label(label)
    a.set_folder_path('VisualPolish/Ruins/'+theme)
    c=a.get_component_by_class(u.PointLightComponent)
    c.set_mobility(u.ComponentMobility.MOVABLE)
    c.set_cast_shadows(False)
    c.set_light_color(u.LinearColor(*light,1))
    for k,v in dict(intensity=63000.,attenuation_radius=600.,max_draw_distance=7800.,max_distance_fade_range=1500.).items():
        c.set_editor_property(k,v)
def collision_pass():
    for obj in E.get_all_level_actors():
        if not isinstance(obj,u.StaticMeshActor):continue
        label=obj.get_actor_label()
        comp=obj.static_mesh_component
        if label.startswith('Ruins_') or '_PortalRune' in label:
            obj.modify()
            comp.modify()
            comp.set_editor_property('use_default_collision',False)
            comp.set_collision_profile_name('NoCollision')
            obj.set_actor_enable_collision(False)
        elif '_Paving_' in label:
            # The continuous island foundation carries pawns. Keep surface traces for decals.
            comp.modify()
            comp.set_editor_property('use_default_collision',False)
            comp.set_collision_response_to_channel(u.CollisionChannel.ECC_PAWN,u.CollisionResponseType.ECR_IGNORE)
collision_pass()
assert L.save_current_level()
u.log('RUINS saved level')

