"""Generate only the sky and demon sigil materials for the VisualPolish map."""
import unreal as u
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
M=u.MaterialEditingLibrary
L=u.VisualPolishEditorLibrary
def make(name,code,sky):
    folder='/Game/VisualPolish'
    path=folder+'/'+name
    mat=A.load_asset(path) if A.does_asset_exist(path) else u.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,u.Material,u.MaterialFactoryNew())

    mat.set_editor_property('two_sided',True)
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    if sky:
        mat.set_editor_property('is_sky',True)
        mat.set_editor_property('used_with_static_lighting',True)
    else: mat.set_editor_property('blend_mode',u.BlendMode.BLEND_ADDITIVE)
    def node(cls,x,y,**props):
        o=M.create_material_expression(mat,cls,x,y)
        for k,v in props.items():o.set_editor_property(k,v)
        return o
    def link(o,p,src):
        assert L.set_property_text(o,p,f"(Expression={src.get_class().get_name()}'{src.get_path_name()}')")
    existing=next((o for o in L.subobjects(mat) if isinstance(o,u.MaterialExpressionCustom)),None)
    if existing:
        existing.set_editor_property('code',code)
        bsdf=next(o for o in L.subobjects(mat) if o.get_class().get_name()=='MaterialExpressionSubstrateUnlitBSDF')
        link(bsdf,'EmissiveColor',existing)
        M.recompile_material(mat)
        assert A.save_loaded_asset(mat,False)
        u.log('ISLAND saved '+name)
        return
    custom=node(u.MaterialExpressionCustom,-770,0,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3,code=code)
    values={'ViewDir':node(u.MaterialExpressionCameraVectorWS,-1100,0),'Realm':node(u.MaterialExpressionScalarParameter,-1100,150,parameter_name='Realm'),'Clock':node(u.MaterialExpressionTime,-1100,310)} if sky else {'UV':node(u.MaterialExpressionTextureCoordinate,-1100,0),'Pulse':node(u.MaterialExpressionScalarParameter,-1100,170,parameter_name='Pulse',default_value=1.)}
    inputs=[]
    for key in values:
        i=u.CustomInput();i.set_editor_property('input_name',key);inputs.append(i)
    custom.set_editor_property('inputs',inputs)
    for key,v in values.items():assert M.connect_material_expressions(v,'',custom,key)
    bsdf=node(u.MaterialExpressionSubstrateUnlitBSDF,-260,0)
    link(bsdf,'EmissiveColor',custom)
    data=next(x for x in L.subobjects(mat) if x.get_class().get_name()=='MaterialEditorOnlyData')
    link(data,'FrontMaterial',bsdf)
    M.recompile_material(mat)
    assert A.save_loaded_asset(mat,False)
    u.log('ISLAND saved '+name)
make('M_IslandSky',r'''// Unit view direction. Sample a continuous 3D field to avoid a seam behind the camera.
float3 d = normalize(-ViewDir);
float angel = saturate(-Realm), demon = saturate(Realm);
float3 zenith = lerp(lerp(float3(.035,.016,.068),float3(.044,.155,.36),angel),float3(.037,.005,.017),demon);
float3 horizon = lerp(lerp(float3(.93,.24,.13),float3(1.4,.93,.5),angel),float3(1.15,.055,.009),demon);
float3 sun = normalize(float3(.36,.88,.46));
float r = length(d-sun);
float alt = max(d.z,0.);
float3 col = lerp(zenith,horizon,exp(-alt*4.6));
col += horizon*.24*exp(-r*2.5);
float3 q = floor(d*580.)/580.;
float3 p = q*float3(5.,5.,13.) + float3(Clock*.009,0,0);
float field=0., amp=.57;
[unroll] for(int i=0;i<4;i++){
    float3 f=frac(p); f=f*f*(3.-2.*f);
    float n=dot(floor(p),float3(1,57,113));
    float4 h=n+float4(0,1,57,58);
    float4 v=lerp(frac(sin(h)*4375.5453),frac(sin(h+113.)*4375.5453),f.z);
    field+=amp*lerp(lerp(v.x,v.y,f.x),lerp(v.z,v.w,f.x),f.y);
    p=p*2.07+13.17; amp*=.5;
}
float3 cloud=lerp(zenith*.7,horizon*.68,saturate(.75-alt+field*.35));
float density=smoothstep(.42,.73,field)*smoothstep(-.06,.14,d.z);
float2 st=float2(atan2(d.y,d.x),asin(clamp(d.z,-1.,1.)))*95.;
float seed=frac(sin(dot(floor(st),float2(13.13,78.23)))*4157.19);
float star=step(.993,seed)*(1.-smoothstep(.025,.16,length(frac(st)-.5)));
col+=star*smoothstep(.05,.42,alt)*float3(2,1.72,1.3);
float3 fire=lerp(lerp(float3(1,.4,.09),float3(1,.78,.39),angel),float3(1,.1,.012),demon);
float edge=abs(r-.155);
col+=fire*(.5+field)*exp(-edge*15.);
col=lerp(col,lerp(zenith*.32,float3(2.4,1.7,.72),angel*angel),1.-smoothstep(.148,.152,r));
col+=fire*(5.*exp(-edge*285.)+.27*exp(-abs(r-.202)*720.)+.15*exp(-abs(r-.217)*850.));
col=lerp(col,cloud,density*.78);
col+=fire*.22*exp(-abs(field-.58)*40.)*saturate(1.-alt)*smoothstep(0,.09,alt);
float3 abyss=lerp(zenith*.5,horizon*.55,exp(min(0.,d.z)*7.));
return 900.*lerp(abyss,col,smoothstep(-.08,.035,d.z));''',True)
make('M_DemonSigil',r'''float2 p=2.*UV-1.;
float r=length(p),a=atan2(p.y,p.x);
float2 spoke=float2(cos(a),sin(a));
float k=3.141593/3.;
float y=r*cos(fmod(a+7.*k,2.*k)-k);
float z=r*cos(fmod(a+8.*k,2.*k)-k);
float lines=min(min(abs(r-.94),abs(r-.73)),min(abs(y-.35),abs(z-.35)));
float runes=step(.77,r)*step(r,.90)*step(.68,cos(24.*a+sin(r*83.)));
float glyph=1.-smoothstep(.005,.017,lines);
float power=glyph+.75*runes+.3*exp(-lines*42.)+.3*exp(-r*4.);
return 1900.*float3(5.,.32,.035)*Pulse*power;''',False)
