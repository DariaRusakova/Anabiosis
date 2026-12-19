"""UE 5.7: update elemental Niagara systems and their ground decals.
Re-run after setup_visual_polish and clip_polish_flame. No external assets.
"""
import unreal as u

ROOT = '/Game/VisualPolish/'
A = u.get_editor_subsystem(u.EditorAssetSubsystem)
L = u.VisualPolishEditorLibrary
M = u.MaterialEditingLibrary

# The common shape carves tongues out of a soft, widening particle.
FIRE = """
float2 p = UV*2-1;
float phase = Age*9 - T*3;
float growth = lerp(.38,1.,smoothstep(0.,.43,Age));
p /= growth;
float f = sin(6*p.y+phase) + .46*sin(11*p.y-2*phase);
p.x += .13*f + .08*sin(p.y*18+T*10+Age*15);
float r = length(p*float2(1.06,.97));
float curl = sin(p.x*9+sin(7*p.y+phase)*2+phase)*sin(p.y*7-phase);
float d = 1.-r+.13*curl+.05*sin(p.x*19+p.y*22-phase*3);
float heat = saturate(d*.82+.45-Age*.83);
float3 c = lerp(float3(.64,.025,.008),float3(1.9,.122,.007),smoothstep(.03,.53,heat));
c = lerp(c,float3(3.2,.88,.042),smoothstep(.5,.85,heat));
c = lerp(c,float3(5.,2.3,.33),smoothstep(.84,1.,heat));
float alpha = (.09*saturate(1.-r)+.48*smoothstep(.11,.25,d)+.25*smoothstep(.49,.55,d));
alpha *= 1.-smoothstep(.62,1.,Age);
return float4(c,alpha);
"""
SPRAY = """
float2 p = (UV*2-1)*float2(1.25,1.);
p.x *= 1.-.25*p.y;
float r=length(p);
float glint=1.-smoothstep(.09,.32,length(p-float2(-.25,-.32)));
float edge=smoothstep(.43,.76,r);
float3 c=lerp(float3(.04,.52,1.15),float3(.66,2.2,3.4),edge);
return float4(c+glint*4.,(1.-smoothstep(.74,.92,r))*(.58+.38*edge)*(1.-smoothstep(.55,1.,Age)));
"""
POOL = """
float2 p=UV*2-1;
float a=atan2(p.y,p.x+.00001);
float radius=length(SurfacePos-PoolCenter.xyz)/82.;
float border=.78+.07*sin(3*a+.5)+.047*sin(7*a)+.026*cos(13*a+1);
float inside=border-radius;
float ring=frac(radius*2.4-T*1.35+.018*sin(a*6+T*3));
float wave=(1.-smoothstep(.015,.083,abs(ring-.5)))*saturate(1.-radius);
float rim=1.-smoothstep(.008,.044,inside);
float shine=saturate(.35+.6*sin(a*4.+T*.92)+.26*sin(11*a));
float3 c=lerp(float3(.012,.082,.135),float3(.045,.32,.45),radius);
c+=float3(.41,.78,.91)*(rim*(.28+.72*shine)+wave*.8);
// Clip perpendicular receivers and feather across changes of slope.
float3 dp=cross(ddx(SurfacePos),ddy(SurfacePos));
float alignment=abs(dot(dp,Projection.xyz))*rsqrt(max(dot(dp,dp),1.e-16));
float coverage=smoothstep(.035,.31,alignment);
return float4(c,smoothstep(.0,.024,inside)*(.71+.21*rim)*coverage);
"""

def field(obj, key, value):
    assert L.set_property_text(obj, key, value), key

def link(obj, key, src):
    field(obj, key, f"(Expression={src.get_class().get_name()}'{src.get_path_name()}')")

def find(mat, kind, contains=''):
    return next(x for x in L.subobjects(mat)
                if x.get_class().get_name()=='MaterialExpression'+kind and contains in L.describe_object(x))

def pool_inputs(mat,expr):
    pins=list(expr.get_editor_property('inputs'))
    if len(pins)==5:return
    assert len(pins) in (2,4)
    fresh=len(pins)==2
    for name in ['SurfacePos','Projection','PoolCenter'][len(pins)-2:]:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    expr.set_editor_property('inputs',pins)
    center=M.create_material_expression(mat,u.MaterialExpressionVectorParameter,-900,840)
    center.set_editor_property('parameter_name','WaterCenter')
    assert M.connect_material_expressions(center,'',expr,'PoolCenter')
    if not fresh:return
    pos=M.create_material_expression(mat,u.MaterialExpressionWorldPosition,-900,380)
    direction=M.create_material_expression(mat,u.MaterialExpressionVectorParameter,-900,600)
    direction.set_editor_property('parameter_name','WaterNormal')
    direction.set_editor_property('default_value',u.LinearColor(0,0,1,0))
    assert M.connect_material_expressions(pos,'',expr,'SurfacePos')
    assert M.connect_material_expressions(direction,'',expr,'Projection')

def shader(mat, code, particle):
    # Retain the original Substrate output, clip planes and particle alpha.
    # Update an existing generated graph in place when iterating on the shader.
    for expr in L.subobjects(mat):
        if (expr.get_class().get_name() == 'MaterialExpressionCustom'
                and 'return float4(' in expr.get_editor_property('code')):
            if code==POOL:pool_inputs(mat,expr)
            expr.set_editor_property('code',code)
            M.recompile_material(mat)
            assert A.save_loaded_asset(mat,False)
            return
    nodes = [find(mat,'TextureCoordinate'), find(mat,'Time')]
    if particle:
        nodes.append(M.create_material_expression(mat,u.MaterialExpressionParticleRelativeTime))
    custom = M.create_material_expression(mat,u.MaterialExpressionCustom)
    custom.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT4)
    inputs = []
    for name in ['UV','T','Age'][:len(nodes)]:
        pin = u.CustomInput()
        pin.set_editor_property('input_name',name)
        inputs.append(pin)
    custom.set_editor_property('inputs',inputs)
    custom.set_editor_property('code',code)
    for pin,src in zip(inputs,nodes):
        assert M.connect_material_expressions(src,'',custom,str(pin.get_editor_property('input_name')))
    if code==POOL:pool_inputs(mat,custom)
    def mask(rgb):
        m=M.create_material_expression(mat,u.MaterialExpressionComponentMask)
        for k in 'rgb':
            m.set_editor_property(k,rgb)
        m.set_editor_property('a',not rgb)
        link(m,'Input',custom)
        return m
    if particle:
        link(find(mat,'EyeAdaptationInverse'),'LightValueInput',mask(True))
        link(find(mat,'Multiply','ParticleColor'),'A',mask(False))
    else:
        link(find(mat,'SubstrateSlabBSDF'),'DiffuseAlbedo',mask(True))
        link(find(mat,'Multiply','ScalarParameter'),'A',mask(False))
    M.layout_material_expressions(mat)
    M.recompile_material(mat)
    assert A.save_loaded_asset(mat,False)

def scalar(lo,hi):
    return f'(Min={lo},Max={hi},Mode=UniformRange,ChannelConstantsAndRanges=({lo},{hi}))'

def particles(fire):
    name='M_SolarJet' if fire else 'M_Droplet'
    mat=A.load_asset(ROOT+name) if A.does_asset_exist(ROOT+name) else A.duplicate_asset(ROOT+'M_Flame',ROOT+name)
    shader(mat,FIRE if fire else SPRAY,True)
    system=A.load_asset(ROOT+('NS_FlameStream' if fire else 'NS_WaterSplash'))
    for obj in L.subobjects(system):
        kind=obj.get_class().get_name()
        if kind=='NiagaraStatelessEmitter':
            field(obj,'SpawnInfos','((Type=Rate,Rate=(Min=230,Max=230,ChannelConstantsAndRanges=(230))))' if fire else '((Amount=(Min=32,Max=32)))')
        elif kind.endswith('_InitializeParticle'):
            field(obj,'LifetimeDistribution',scalar(.36,.52) if fire else scalar(.18,.46))
            lo,hi=(23,51) if fire else (4,13)
            field(obj,'SpriteSizeDistribution',f'(Min=(X={lo},Y={lo}),Max=(X={hi},Y={hi}),Mode=UniformRange,ChannelConstantsAndRanges=({lo},{hi}))')
        elif kind.endswith('_AddVelocity'):
            field(obj,'ConeVelocityDistribution',scalar(950,1180) if fire else scalar(185,405))
            field(obj,'ConeAngle','35' if fire else '63')
        elif kind.endswith('_Drag') and not fire:
            field(obj,'bModuleEnabled','False')
        elif kind.endswith('_ShapeLocation') and fire:
            field(obj,'bModuleEnabled','False')
    assert L.set_sprite_material(system,mat)>0
    assert A.save_loaded_asset(system,False)

def water_stream():
    mat=A.load_asset(ROOT+'M_Splash')
    field(mat,'bUsedWithInstancedStaticMeshes','True')
    node=find(mat,'Custom')
    node.set_editor_property('code',"""
float h=sin(UV.x*31.416+UV.y*5.+T*4.);
float crest=pow(saturate(h),6.);
return .54+.36*crest+.08*sin(UV.y*18.-T*16.);
""")
    tint=find(mat,'VectorParameter','Color')
    tint.set_editor_property('default_value',u.LinearColor(.08,.91,2.4,1))
    link(find(mat,'SubstrateWeight'),'Weight',node)
    link(find(mat,'EyeAdaptationInverse'),'LightValueInput',tint)
    M.recompile_material(mat)
    assert A.save_loaded_asset(mat,False)

water_stream()

particles(True)
particles(False)
pool=A.load_asset(ROOT+'M_WaterPuddle')
shader(pool,POOL,False)
# Use UE's native deferred-decal conversion for DBuffers.
def decal_inputs(mat,color,alpha):
    data=next(x for x in L.subobjects(mat) if x.get_class().get_name()=='MaterialEditorOnlyData')
    field(data,'FrontMaterial','(Expression=None)')
    mat.set_editor_property('material_domain',u.MaterialDomain.MD_DEFERRED_DECAL)
    link(data,'BaseColor',color)
    link(data,'Opacity',alpha)
    M.recompile_material(mat)
    assert A.save_loaded_asset(mat,False)

decal_inputs(pool,find(pool,'ComponentMask','R=True'),find(pool,'Multiply','ScalarParameter'))
burn=A.load_asset('/Game/FirstPersonFire/M_FloorDecalFire')
edge=find(burn,'Custom')
edge.set_editor_property('code',"""
float2 p=UV*2-1;
float a=atan2(p.y,p.x+.0001);
float d=length(p)+.065*sin(a*5)+.035*sin(a*13);
float glow=1.-smoothstep(.01,.10,abs(d-.63));
return (1.-smoothstep(.65,.88,d))*(.06+glow*.22);
""")
color=find(burn,'Constant3Vector')
color.set_editor_property('constant',u.LinearColor(.56,.068,.009,1))
decal_inputs(burn,color,edge)
u.log('ELEMENTAL_VFX saved')
