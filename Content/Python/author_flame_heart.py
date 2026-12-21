"""Inner ignition plume, sharing the fan's surface clipping and shader."""
import unreal as u
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
L=u.VisualPolishEditorLibrary
p='/Game/VisualPolish/NS_FlameHeart'
system=A.load_asset(p) if A.does_asset_exist(p) else A.duplicate_asset('/Game/VisualPolish/NS_FlameStream',p)
for obj in L.subobjects(system):
    kind=obj.get_class().get_name()
    if kind=='NiagaraStatelessEmitter':
        assert L.set_property_text(obj,'SpawnInfos','((Type=Rate,Rate=(Min=138,Max=138,ChannelConstantsAndRanges=(138))))')
    if kind.endswith('_AddVelocity'):
        assert L.set_property_text(obj,'ConeAngle','24')
    if kind.endswith('_InitializeParticle'):
        assert L.set_property_text(obj,'SpriteSizeDistribution','(Min=(X=24,Y=24),Max=(X=48,Y=48),Mode=UniformRange,ChannelConstantsAndRanges=(24,48))')
assert A.save_loaded_asset(system,False)
