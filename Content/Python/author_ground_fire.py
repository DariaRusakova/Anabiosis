"""Author looping ground fire independently of the weapon stream."""
import unreal as u
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
L=u.VisualPolishEditorLibrary
M=u.MaterialEditingLibrary
root='/Game/VisualPolish/'
def duplicate(src,name):
    return A.load_asset(root+name) if A.does_asset_exist(root+name) else A.duplicate_asset(root+src,root+name)
def set_field(o,k,v):
    assert L.set_property_text(o,k,v),k
def scalar(a,b):
    return f'(Min={a},Max={b},Mode=UniformRange,ChannelConstantsAndRanges=({a},{b}))'

mat=duplicate('M_SolarJet','M_GroundFlame')
def custom_nodes(material):
    return {tuple(str(i.get_editor_property('input_name')) for i in n.get_editor_property('inputs')):n
            for n in L.subobjects(material) if isinstance(n,u.MaterialExpressionCustom)}
nodes=custom_nodes(mat)
for pins,original in custom_nodes(A.load_asset(root+'M_SolarJet')).items():
    if 'Age' not in pins:
        nodes[pins].set_editor_property('code',original.get_editor_property('code'))
node=nodes[('UV','T','Age')]
node.set_editor_property('code',"""
float2 p=UV*2.-1.;
float y=1.-UV.y;
float phase=T*5.7+Age*12.;
float wind=sin(y*6.-phase)*.15+sin(y*11.-phase*.75)*.09;
float x=p.x-wind*y-.08*sin(T*4.+y*4.);
float v=y-Age*.75-T*.36;
float turbulence=sin(13.*x+sin(v*13.))*sin(14.*v+sin(x*7.+phase));
turbulence+=.45*sin(32.*v+11.*x+sin(22.*x));
float width=(.48-.39*y)*(1.-.55*Age);
float d=width-abs(x)+.134*turbulence-.24*smoothstep(.60,.98,y);
float heat=saturate(d*1.95+.42-y*.64-Age*.93);
float3 col=lerp(float3(.78,.023,.002),float3(1.46,.165,.004),smoothstep(.08,.57,heat));
col=lerp(col,float3(2.6,1.35,.17),smoothstep(.56,.94,heat));
float alpha=(.43*smoothstep(-.05,.105,d)+.04*smoothstep(-.24,.13,d));
alpha*=smoothstep(.0,.16,y)*(1.-smoothstep(.72,.98,y))*(1.-smoothstep(.44,.93,Age));
float2 ember=float2((x-.29*sin(phase*.68))*1.9,(y-.62)*.96);
float e=(1.-smoothstep(.023,.068,length(ember)))*smoothstep(.42,.68,Age)*(1.-smoothstep(.89,1.,Age));
return float4(lerp(col,float3(7.,2.3,.11),e),max(alpha,e));
""")
# Avoid hard horizontal cuts where billboard edges intersect the floor.
if not any(isinstance(n,u.MaterialExpressionDepthFade) for n in L.subobjects(mat)):
    weight=next(n for n in L.subobjects(mat) if isinstance(n,u.MaterialExpressionSubstrateWeight))
    old=next(line for line in L.describe_object(weight).splitlines() if line.startswith('Weight='))
    fade=M.create_material_expression(mat,u.MaterialExpressionDepthFade)
    fade.set_editor_property('fade_distance_default',24.)
    set_field(fade,'InOpacity',old.split('=',1)[1])
    set_field(weight,'Weight',f"(Expression=MaterialExpressionDepthFade'{fade.get_path_name()}')")
M.recompile_material(mat)
assert A.save_loaded_asset(mat,False)
fx=duplicate('NS_FlameStream','NS_GroundFire')
for o in L.subobjects(fx):
    k=o.get_class().get_name()
    if k=='NiagaraStatelessEmitter':
        set_field(o,'SpawnInfos','((Type=Rate,Rate=(Min=36,Max=36,ChannelConstantsAndRanges=(36))))')
        set_field(o,'FixedBounds','(Min=(X=-155,Y=-155,Z=-70),Max=(X=155,Y=155,Z=260),IsValid=True)')
    elif k.endswith('_InitializeParticle'):
        set_field(o,'SpriteRotationDistribution',scalar(-11,11))
        set_field(o,'LifetimeDistribution',scalar(.48,.92))
        set_field(o,'SpriteSizeDistribution','(Min=(X=50,Y=50),Max=(X=103,Y=103),Mode=UniformRange,ChannelConstantsAndRanges=(50,103))')
    elif k.endswith('_ShapeLocation'):
        set_field(o,'ShapePrimitive','Cylinder')
        set_field(o,'CylinderHeight',scalar(2,3))
        set_field(o,'CylinderRadius',scalar(44,54))
        set_field(o,'bModuleEnabled','True')
    elif k.endswith('_AddVelocity'):
        set_field(o,'ConeAngle','13')
        set_field(o,'ConeVelocityDistribution',scalar(75,150))
    elif k.endswith('_SpriteRotationRate'):
        set_field(o,'bModuleEnabled','False')
assert L.set_sprite_material(fx,mat)>0
assert A.save_loaded_asset(fx,False)
u.log('GROUND FIRE saved')
