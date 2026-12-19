"""Read-only checks for the floor, gateway and bridge geometry on L_VisualPolish."""
import unreal as u
from itertools import combinations
assert u.get_editor_subsystem(u.LevelEditorSubsystem).load_level('/Game/Maps/L_VisualPolish')
actors=u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
floor=[]
veils=ash=stones=0
for actor in actors:
    if isinstance(actor,u.IslandAdvisor):
        for part in actor.get_components_by_class(u.StaticMeshComponent):
            assert part.get_collision_enabled()!=u.CollisionEnabled.NO_COLLISION,part.get_name()
            assert part.get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN)==u.CollisionResponseType.ECR_BLOCK
    if not isinstance(actor,u.StaticMeshActor):continue
    label=actor.get_actor_label()
    comp=actor.static_mesh_component
    if '_TorchStand' in label:
        assert any(m and m.get_name()=='Stone_Torch_Material_002' for m in comp.get_materials()),label
    for material in comp.get_materials():
        if not material or not material.get_name().startswith('Stone_'):continue
        while isinstance(material,u.MaterialInstanceConstant):
            material=material.get_editor_property('parent')
        assert material.get_editor_property('used_with_static_lighting'),label
    if label!='SM_SkySphere' and not any(token in label for token in ('_Veil','_Sparks','_Air')):
        assert actor.get_actor_enable_collision() and comp.get_collision_enabled()!=u.CollisionEnabled.NO_COLLISION,label
        assert comp.get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN)==u.CollisionResponseType.ECR_BLOCK,label
    center,extent=actor.get_actor_bounds(False)
    if label.startswith('Ruins_') or '_PortalRune' in label:
        if any(token in label for token in ('_Veil','_Sparks','_Air')):
            assert comp.get_collision_enabled()==u.CollisionEnabled.NO_COLLISION,label
        if any(token in label for token in ('_Veil','_Sparks','_Foot','_PortalRune')):
            assert '_Base_' in label,label
        if label.endswith('_Veil'):
            veils+=1
            assert extent.x>215 and extent.y<1 and extent.z>215,label
            assert abs(center.z-(235 if '_Base_' in label else 820))<1,label
        if '_Air' in label or '_Sparks' in label:ash+=1
        if '_PortalRune' in label:stones+=1
    if not ('_Ground_' in label or '_Paving_' in label or ('_Bridge' in label and '_Deck' in label)):continue
    assert comp.get_material(0).get_name().startswith('MI_Masonry_'),label
    floor.append((label,center,extent))
    if '_Paving_' in label:
        assert comp.get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN)==u.CollisionResponseType.ECR_BLOCK,label
        assert center.z-extent.z<-2.9 and abs(center.z+extent.z-5)<.1,label
    if '_Ground_' in label or '_Deck' in label:
        assert comp.get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN)==u.CollisionResponseType.ECR_BLOCK,label
    if '_Deck' in label:assert abs(center.z+extent.z-4)<.1,label
assert (veils,ash,stones)==(1,14,12),(veils,ash,stones)
assert len(floor)==490,len(floor)
for (name,p,e),(other,q,f) in combinations(floor,2):
    if abs(p.x-q.x)>=e.x+f.x-.1 or abs(p.y-q.y)>=e.y+f.y-.1:continue
    assert abs((p.z+e.z)-(q.z+f.z))>.5,(name,other)
u.log(f'RUINS CHECK PASS: {len(floor)} ground, paving and bridge surfaces; {veils} gates, {stones} keystones, {ash} particle fields')
