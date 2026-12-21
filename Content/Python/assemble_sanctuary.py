import unreal as u
L=u.get_editor_subsystem(u.LevelEditorSubsystem)
E=u.get_editor_subsystem(u.EditorActorSubsystem)
assert L.load_level('/Game/Maps/L_VisualPolish')
D={a.get_actor_label():a for a in E.get_all_level_actors()}
V=u.Vector
def vec(p):return tuple(round(x) for x in (p.x,p.y,p.z))
R=u.Rotator
def move(a,x,y,z,yaw=None):
 a.modify()
 a.set_actor_location(V(x,y,z),False,True)
 if yaw is not None:a.set_actor_rotation(R(yaw=yaw),False)
def tag(a,name):
 a.modify()
 a.set_editor_property('tags',list(dict.fromkeys([str(x) for x in a.get_editor_property('tags')]+[name])))
def place(label,model,x,y,z,yaw):
 a=D.get(label) or E.spawn_actor_from_class(u.StaticMeshActor,V(x,y,z))
 a.set_actor_label(label)
 a.set_folder_path('Sanctuary')
 c=a.static_mesh_component
 c.modify()
 c.set_mobility(u.ComponentMobility.MOVABLE)
 c.set_static_mesh(u.load_asset('/Game/VisualPolish/Eclipse/SM_'+model))
 move(a,x,y,z,yaw)
 return a
# Clear the view from the spawn and keep the proxy in sync with its render instance.
column=D['0492_Neutral_BrokenForumColumn1']
old=column.get_actor_location()
if abs(old.x)<100:
 for key,batch in D.items():
  if not key.startswith('Meridian_Atrium_'):continue
  comp=batch.get_component_by_class(u.InstancedStaticMeshComponent)
  for i in range(comp.get_instance_count()):
   t=comp.get_instance_transform(i,True)
   if (t.translation-old).length()<2:
    comp.modify()
    t.translation=V(1510,-2000,old.z)
    comp.update_instance_transform(i,t,True,True,True)
    u.log('COLUMN '+key)
 move(column,1510,-2000,old.z)
landmark=D['0489_Neutral_StylizedRock_Landmark']
pos=landmark.get_actor_location()
if abs(pos.y-1170)>1:
 comp=D['Meridian_Atrium_Scree'].get_component_by_class(u.InstancedStaticMeshComponent)
 for i in range(comp.get_instance_count()):
  t=comp.get_instance_transform(i,True)
  if (t.translation-pos).length()<3:
   comp.modify()
   t.translation=V(pos.x,1170,pos.z)
   comp.update_instance_transform(i,t,True,True,True)
   move(landmark,pos.x,1170,pos.z)
   break
move(D['Hub_PlayerStart'],0,-2150,115,90)
move(D['QuestAngel_CentralRock'],-510,-1020,4)
move(D['Meridian_Advisor'],-510,-1020,4)
move(D['QuestDemon_CentralRock'],510,-1020,4)
for i in [0,1]:
 for p in ('TorchStand','Torch','TorchLight'):
  a=D['VP_Base_'+p+str(i)]
  move(a,(i*2-1)*325,-465,a.get_actor_location().z)
# Six identical removable sectors join the broken sill.
import math
arc=u.load_asset('/Game/VisualPolish/Eclipse/SM_Keystone')
assert arc

dy=-465-D['VP_Base_PortalRune0'].get_actor_location().y
for k,a in D.items():
 if not k.startswith(('VP_Base_PortalRune','Ruins_Base_Foot','Ruins_Base_Veil','Ruins_Base_Sparks','Ruins_Base_Glow')):continue
 p=a.get_actor_location()
 move(a,p.x,p.y+dy,p.z)
 if 'Foot' in k:continue
 if 'PortalRune' in k:
  ix=int(k.split('Rune')[-1])
  if ix>6:continue
  if ix==3:
   # The former seventh cap straddles the new crown seam.
   assert E.destroy_actor(a)
   continue
  angle=3.75+34.5*(ix if ix<3 else ix-1)
  t=math.radians(angle)
  c=a.static_mesh_component
  c.modify()
  c.set_mobility(u.ComponentMobility.MOVABLE)
  c.set_static_mesh(arc)
  c.set_material(0,arc.get_material(0))
  c.set_collision_profile_name('BlockAll')
  a.set_actor_scale3d(V(1,1,1))
  a.set_actor_rotation(R(yaw=-90,roll=90-angle),False)
  move(a,208*math.cos(t),-465,238+208*math.sin(t))
  tag(a,'PortalStone')
  stage=[1,3,5,6,6,4,2][ix]
  tag(a,'GateStage'+str(stage))
 else:
  if 'Veil' in k:move(a,0,-465,238)
  tag(a,'GateStage6')
 a.set_actor_hidden_in_game(True)
 a.set_actor_enable_collision(False)
 if 'Glow' in k:
  a.get_component_by_class(u.PointLightComponent).set_visibility(False)
tag(D['Ruins_Base_Veil'],'RepairAnchor')
shop=place('Soul_Bazaar','SoulBazaar',904,-950,5,-133)
tag(shop,'SoulShop')
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
S=u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.new_object(u.StaticMeshEditorSubsystem)
if not S.get_simple_collision_count(arc):
 S.add_simple_collisions(arc,u.ScriptingCollisionShapeType.BOX)
 assert A.save_loaded_asset(arc,False)
mesh=shop.static_mesh_component.static_mesh
if not S.get_simple_collision_count(mesh):
 S.add_simple_collisions(mesh,u.ScriptingCollisionShapeType.BOX)
 assert A.save_loaded_asset(mesh,False)
shop.static_mesh_component.set_collision_profile_name('BlockAll')
sill=place('Gate_Fracture','Fracture',0,-465,3,-90)
# The original lower keystones and two stone plinths retain the blocking collision.
sill.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
for i,(x,y) in enumerate([(6940,1090),(8200,-1260),(10100,-1110)]):
 for side in [-1,1]:
  a=place('GateFragment_'+str(i*2+(side>0)),'Keystone',side*x,y,95,-90)
  tag(a,'GateFragment')
  a.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
  a.static_mesh_component.set_cast_shadow(False)
assert L.save_current_level()
u.log('HUB BUILT')
