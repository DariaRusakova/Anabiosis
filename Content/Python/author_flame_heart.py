"""Narrow ignition plume, sharing the fan's surface clipping and shader."""
import unreal as u
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
L=u.VisualPolishEditorLibrary
p='/Game/VisualPolish/NS_FlameHeart'
system=A.load_asset(p) if A.does_asset_exist(p) else A.duplicate_asset('/Game/VisualPolish/NS_FlameStream',p)
for obj in L.subobjects(system):
    kind=obj.get_class().get_name()
    if kind=='NiagaraStatelessEmitter':
        assert L.set_property_text(obj,'SpawnInfos','((Type=Rate,Rate=(Min=68,Max=68,ChannelConstantsAndRanges=(68))))')
    if kind.endswith('_AddVelocity'):
        assert L.set_property_text(obj,'ConeAngle','9')
    if kind.endswith('_InitializeParticle'):
        assert L.set_property_text(obj,'SpriteSizeDistribution','(Min=(X=17,Y=17),Max=(X=35,Y=35),Mode=UniformRange,ChannelConstantsAndRanges=(17,35))')
assert A.save_loaded_asset(system,False)
