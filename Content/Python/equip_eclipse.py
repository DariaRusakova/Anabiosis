"""Update only the two VisualPolish view models, retaining original poses and gameplay data."""
import unreal as u
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
for name,model,end,hip in [('DA_Flamethrower','Solstice',(62,0,2),(28,16,-16)),('DA_WaterGun','Tide',(39,0,5),(29,15,-16))]:
    asset=A.load_asset('/Game/VisualPolish/'+name)
    mesh=A.load_asset('/Game/VisualPolish/Eclipse/SM_'+model)
    assert asset and mesh
    for k,v in dict(mesh=mesh,mesh_translation=u.Vector(),mesh_rotation=u.Rotator(),mesh_scale=1.,
                    muzzle_offset=u.Vector(*end),hip_location=u.Vector(*hip)).items():
        asset.set_editor_property(k,v)
    # Keep both new silhouettes below the horizon when zoomed.
    fire=model=='Solstice'
    asset.set_editor_property('aim_location',u.Vector(29,11,-16) if fire else u.Vector(34,11,-17))
    asset.set_editor_property('aim_rotation',u.Rotator(pitch=-1.5,yaw=-3))
    if fire:asset.set_editor_property('left_hand_offset',u.Vector(18,-5,-9))
    assert A.save_loaded_asset(asset,False)
    u.log('VIEW saved '+asset.get_name())
