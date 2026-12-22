"""Regenerate the main level extensions and rebuild the tutorial from its shell.
Run via -ExecutePythonScript with rendering enabled in an offline editor.
This replaces tutorial geometry and all Journey_ actors in the main level.
"""
import unreal as u, math
L=u.get_editor_subsystem(u.LevelEditorSubsystem)
E=u.get_editor_subsystem(u.EditorActorSubsystem)
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
V,R=u.Vector,u.Rotator
main='/Game/Maps/L_VisualPolish'
lesson='/Game/Maps/L_Tutorial'
cache={}
def asset(key):
 if key not in cache:
  cache[key]=u.load_asset('/Game/VisualPolish/Meridian/'+key)
  assert cache[key],key
 return cache[key]
def part(kind,x,y,z,w,d,h,theme,yaw=0):
 mesh=asset('SM_'+kind)
 b=mesh.get_bounding_box()
 size=b.max-b.min
 s=V(w/size.x,d/size.y,h/size.z)
 off=(b.min+b.max)*.5*s
 theta=math.radians(yaw)
 pos=V(x-off.x*math.cos(theta)+off.y*math.sin(theta),y-off.x*math.sin(theta)-off.y*math.cos(theta),z+h*.5-off.z)
 a=E.spawn_actor_from_class(u.StaticMeshActor,pos,R(yaw=yaw))
 a.set_folder_path('Journeys/'+theme)
 a.set_actor_label('Journey_'+theme+'_'+kind,True)
 c=a.static_mesh_component
 c.set_mobility(u.ComponentMobility.MOVABLE)
 c.set_static_mesh(mesh)
 c.set_material(0,asset('M_'+theme))
 c.set_editor_property('use_default_collision',False)
 c.set_collision_profile_name('BlockAll')
 a.set_actor_scale3d(s)
 return a
def span(x,y,w,d,theme):
 part('Course',x,y,-190,w,d,190,theme)
 part('Keel',x,y,-1230,w*.97,d*.97,1060,theme,0)
def mark(x,y,team):
 a=E.spawn_actor_from_class(u.TargetPoint,V(x,y,100))
 a.set_actor_label('Journey_'+team+'_Spawn',True)
 a.set_folder_path('Journeys/Encounters')
 a.set_editor_property('tags',[team+'Nest'])
def finish():
 world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
 u.SystemLibrary.execute_console_command(world,'RebuildNavigation')
 assert L.save_current_level()
 u.log('JOURNEY SAVED '+world.get_path_name())
assert L.load_level(main)
for a in list(E.get_all_level_actors()):
 name=a.get_actor_label()
 cls=a.get_class().get_name()
 if name.startswith('Journey_') or cls in ['BP_SpawnDemon_C','BP_SpawnAngel_C','BP_SpawnFlyingAngel_C','BP_SpawnFlyingDemon_C','BP_EnemyAngel_C']:
  assert E.destroy_actor(a)
 elif cls=='NavMeshBoundsVolume':
  a.set_actor_scale3d(V(1.48,1.55,1.3)*a.get_actor_scale3d() if a.get_actor_bounds(False)[1].x<14000 else a.get_actor_scale3d())
for side,theme,team in [(-1,'Choir','Angel'),(1,'Caldera','Demon')]:
 # Two walkways meet the original clear bridge mouths.
 for y in [-1350,1350]:
  part('Bridge',side*11700,y,-100,1400,485,100,theme)
  for j in [-1,1]:
   part('Rail',side*11700,y+j*245,0,1390,42,74,theme)
 span(side*13950,0,3100,3820,theme)
 for j in range(-3,4):
  for k in [-1,1]:
   x=side*(13950+j*435)
   height=330+(j+3)*90 if k==1 else 560-(j%3)*120
   part('Flute' if side<0 else 'SpireRock',x,k*1810,-120,210,190,height,theme,j*17)
 for row in [-1,1]:
  for i in range(3):
   x=side*(12900+i*965)
   if side<0:
    part('Flute',x,row*755,0,152,152,635,theme)
    part('Lintel',x,row*755,635,420,265,80,theme)
    part('Glass',x,row*755,714,100,94,250,theme)
   else:
    part('Cinder',x,row*(540+i*150),-70,415,370,310+i*105,theme,31*i)
    part('Reef',x+210,row*(570+i*145),-18,230,232,200,theme)
 if side<0:
  part('Vault',side*15100,0,0,1190,300,1100,theme,90)
  for j in [-1,1]:part('Obelisk',side*15200,j*1150,0,235,260,1350,theme)
 else:
  for j in range(7):
   angle=(j-3)*.39
   part('SpireRock',13760+1450*math.cos(angle),1460*math.sin(angle),-150,370,350,800+220*(3-abs(j)),theme,37*j)
 for x,y in [(6720,-1290),(7220,1190),(7680,-1890),(8670,-1250),(9450,-1850),(9890,1180),(10400,-900),(10500,1320),(12750,-1290),(12750,1280),(13460,0),(14100,-1320),(14400,1250),(14600,0)]:
  mark(x*side,y,team)
# Place one shard in each new court, keeping an earlier pickup in reach.
for a in E.get_all_level_actors():
 k=a.get_actor_label()
 if k in ['GateFragment_2','GateFragment_3']:
  a.set_actor_location(V(-14300 if k.endswith('2') else 14300,0,96),False,True)
finish()
if not A.does_asset_exist(lesson):
 assert L.new_level_from_template(lesson,main)
else:assert L.load_level(lesson)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_name()=='L_Tutorial',world.get_path_name()
remove=[]
for a in list(E.get_all_level_actors()):
 k=a.get_actor_label()
 cls=a.get_class().get_name()
 if cls=='PlayerStart':
  a.set_actor_location_and_rotation(V(0,-2550,114),R(yaw=90),False,True)
 elif k in ['SM_SkySphere','VP_Director','VP_BakedLighting','VP_Atmosphere','DirectionalLight','SkyLight'] or cls in ['NavMeshBoundsVolume','RecastNavMesh','WorldSettings','DefaultPhysicsVolume','Brush','LightmassImportanceVolume','LevelScriptActor','SkyAtmosphere','VolumetricCloud']:continue
 else:remove.append(a)
assert E.destroy_actors(remove)
for j,theme in enumerate(['Atrium','Choir','Caldera']):
 y=-2100+2100*j
 span(0,y,1960,1870,theme)
 if j<2:part('Bridge',0,y+1050,-90,760,230,90,theme)
 for side in [-1,1]:
  part('Rail',side*935,y,0,88,1860,102,theme)
  for k in [-1,1]:
   part('Flute' if j!=2 else 'SpireRock',side*830,y+k*700,-15,158,178,630+150*j,theme)
   part('Glass',side*830,y+k*700,612+150*j,95,95,270,theme)
  part('Block',side*675,y,-5,380,440,130,theme)
  part('Obelisk',side*670,y,125,170,165,420,theme)
  if j<2:part('Rail',side*390,y+1050,0,50,230,87,theme)
 if j in [0,2]:
  for side in [-1,1]:
   part('Flute',side*325,y+640,0,134,128,550,theme)
  part('Lintel',0,y+640,550,825,160,115,theme)
  part('Glass',0,y+640,667,124,152,208,theme)
for i in range(16):
 a=i*math.pi/8
 part('SpireRock',2950*math.cos(a),5000*math.sin(a),-2200,960,1060,2300+850*math.cos(3*a),'Choir' if i%2 else 'Caldera',i*45)
finish()