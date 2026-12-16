"""Run via Unreal Python before dress_ruins.py. Dedicated assets for L_VisualPolish."""
import unreal as u
A=u.get_editor_subsystem(u.EditorAssetSubsystem)
T=u.AssetToolsHelpers.get_asset_tools()
M=u.MaterialEditingLibrary
L=u.VisualPolishEditorLibrary
ROOT='/Game/VisualPolish'
tones={'Base':((.27,.25,.245),(1.,.47,.085)), 'Angel':((.59,.56,.49),(.45,.86,1.)), 'Demon':((.134,.105,.12),(1.,.074,.016))}
def asset(name,cls,factory):
    path=ROOT+'/'+name
    return A.load_asset(path) if A.does_asset_exist(path) else T.create_asset(name,ROOT,cls,factory())
def link(o,p,src):
    assert L.set_property_text(o,p,f"(Expression={src.get_class().get_name()}'{src.get_path_name()}')")
def create(key,code):
    stone=key=='Masonry'
    mat=asset('M_'+key,u.Material,u.MaterialFactoryNew)
    def node(cls,x,y,**props):
        obj=M.create_material_expression(mat,cls,x,y)
        for k,v in props.items():obj.set_editor_property(k,v)
        return obj
    custom=next((o for o in L.subobjects(mat) if isinstance(o,u.MaterialExpressionCustom)),None)
    if not custom:
        mat.set_editor_property('used_with_static_lighting',True)
        if not stone:
            mat.set_editor_property('two_sided',True)
            mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
            mat.set_editor_property('blend_mode',u.BlendMode.BLEND_ADDITIVE)
        values={'Tint':node(u.MaterialExpressionVectorParameter,-1000,0,parameter_name='Tint',default_value=u.LinearColor(1,1,1,1))}
        if stone:
            rock=A.load_asset('/Game/Models/cliff-rock/textures/rock2_BC')
            assert rock
            values.update(P=node(u.MaterialExpressionWorldPosition,-1000,210),
                          N=node(u.MaterialExpressionVertexNormalWS,-1000,360),
                          Rock=node(u.MaterialExpressionTextureObject,-1000,480,texture=rock),
                          Metal=node(u.MaterialExpressionVectorParameter,-1000,730,parameter_name='Metal',default_value=u.LinearColor(.6,.32,.1,1)))
        else:
            values.update(UV=node(u.MaterialExpressionTextureCoordinate,-1000,200),Clock=node(u.MaterialExpressionTime,-1000,345))
        inputs=[]
        for k in values:
            i=u.CustomInput();i.set_editor_property('input_name',k);inputs.append(i)
        custom=node(u.MaterialExpressionCustom,-600,0,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3,inputs=inputs,code=code)
        for k,v in values.items():assert M.connect_material_expressions(v,'',custom,k),k
        bsdf=node(u.MaterialExpressionSubstrateSlabBSDF if stone else u.MaterialExpressionSubstrateUnlitBSDF,-280,0)
        if stone:
            link(bsdf,'DiffuseAlbedo',custom)
            link(bsdf,'Roughness',node(u.MaterialExpressionConstant,-530,280,r=.88))
        else:link(bsdf,'EmissiveColor',custom)
        data=next(x for x in L.subobjects(mat) if x.get_class().get_name()=='MaterialEditorOnlyData')
        link(data,'FrontMaterial',bsdf)
    if stone:assert L.set_property_text(mat,'bUsedWithNanite','True')
    custom.set_editor_property('code',code)
    M.recompile_material(mat)
    assert A.save_loaded_asset(mat,False)
    for theme,(color,glow) in tones.items():
        mi=asset('MI_'+key+'_'+theme,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew)
        M.set_material_instance_parent(mi,mat)
        params=[]
        def parameter(k,rgb):
            p=u.VectorParameterValue()
            info=u.MaterialParameterInfo()
            info.set_editor_property('name',k)
            p.set_editor_property('parameter_info',info)
            p.set_editor_property('parameter_value',u.LinearColor(*rgb,1))
            params.append(p)
        parameter('Tint',color if stone else glow)
        if stone:parameter('Metal',(.22,.075,.04) if theme=='Demon' else (.56,.33,.103))
        mi.set_editor_property('vector_parameter_values',params)
        M.update_material_instance(mi)
        assert A.save_loaded_asset(mi,False)
    u.log('RUINS saved '+key)
create('Masonry',r'''
// Dominant projection keeps a consistent stone scale on walls and ground.
float3 n=abs(N);
float2 q=n.z>max(n.x,n.y)?P.xy:(n.x>n.y?P.yz:P.xz);
float wall=step(n.z,max(n.x,n.y));
float2 size=lerp(float2(160,120),float2(128,64),wall);
q+=float2(240,240);
q.x+=wall*64.*fmod(abs(floor(q.y/size.y)),2.);
float2 id=floor(q/size);
float h=frac(52.982*frac(dot(id,float2(.06711056,.00583715))));
float2 edge=(.5-abs(frac(q/size)-.5))*size;
float dist=min(edge.x,edge.y);
float d=max(.65,max(length(ddx(P)),length(ddy(P))));
float fade=1.-smoothstep(3.,14.,d);
float2 uv=q/335.;
float3 raw=Texture2DSampleGrad(Rock,RockSampler,uv,ddx(uv),ddy(uv)).rgb;
float grit=dot(raw,float3(.3,.6,.1));
float grain=clamp(.67+grit*2.2,.63,1.48);
float joint=1.-smoothstep(.45,1.05+d,dist);
float rim=smoothstep(.9,2.1,dist)*(1.-smoothstep(2.1,3.6+d,dist));
float bias=.86+.21*h+.055*sin(dot(q,float2(.012,.019)));
float3 albedo=Tint*grain*bias*(1.+fade*(.22*rim-.65*joint));
float border=min(abs(edge.x-9.),abs(edge.y-9.));
float inlay=step(7.,dist)*(1.-smoothstep(.45,1.+d,border));
float accent=step(.76,h)*inlay*fade;
return lerp(albedo,Metal,accent*.68);
''')
create('EclipseGate',r'''
float2 p=UV*2.-1.;
float r=length(p);
float a=atan2(p.y,p.x);
float t=Clock*.68;
float aa=clamp(fwidth(r),.002,.035);
float wobble=.009*sin(7.*a+t*3.)+.006*cos(13.*a-4.*t);
float ring=abs(r-.69-wobble);
float corona=.65*exp(-ring*15.)+2.7*exp(-ring*95.);
float orbit=abs(r-.81);
float arc=(1.-smoothstep(.004,.007+aa,orbit))*smoothstep(-.25,.2,cos(a*4.-t));
float2 v=float2(frac((a/6.283185)*32.+t*.25)-.5,(r-.755)*11.);
float marks=abs(abs(v.x)+abs(v.y)-.245);
float script=(1.-smoothstep(.025,.058+aa*6.,marks))*(1.-smoothstep(.009,.023,aa));
float spiral=sin(a*5.+r*20.-t*4.+sin(9.*a+t*2.+r*6.));
float mist=pow(saturate(r/.7),2.)*(.18+.14*spiral)*(1.-smoothstep(.58,.73,r));
float ray=pow(saturate(.5+.5*cos(4.*a)),65.)*exp(-abs(r-.72)*8.)*smoothstep(.18,.5,r);
float iris=abs(r-.21-.01*sin(t*3.));
float core=exp(-iris*90.)*.75+.15*exp(-iris*14.);
return 1250.*(Tint*(corona+arc+script+mist+ray+core)+float3(1.,.88,.65)*1.6*exp(-ring*230.))*(1.-smoothstep(.86,.998,r));
''')
create('DriftingAsh',r'''
float2 p=UV*2.-1.;
float2 q=UV*float2(11.,6.);
q.y+=Clock*.42;
q.x+=.18*sin(floor(q.y)*1.8+Clock);
float2 id=floor(q);
float h=frac(52.982*frac(dot(id,float2(.06711056,.00583715))));
float2 v=frac(q)-.25-.5*frac(h*float2(5.,27.));
float d=length(v*float2(1.,.72));
float alpha=(1.-smoothstep(.42,1.,abs(p.x)))*(1.-smoothstep(.38,.98,abs(p.y)));
float flicker=pow(.5+.5*sin(h*45.+Clock*1.7),2.);
return Tint*alpha*flicker*(4350.*exp(-d*32.)+265.*exp(-d*11.));
''')
