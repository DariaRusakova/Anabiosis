from pathlib import Path
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_content_dir()))
source=(root/'Python/create_island_sky.py').read_text(encoding='utf-8-sig')
exec(source.split("make('M_IslandSky',")[0])
make('M_AngelSigil',r"""float2 p=UV*2.-1.;
float r=length(p),a=atan2(p.y,p.x+1e-5);
float rays=abs(r-.53-.13*cos(8.*a));
float d=min(min(abs(r-.92),abs(r-.74)),min(rays,abs(r-.24)));
float wing=smoothstep(.72,.92,cos(16.*a))*smoothstep(.74,.82,r)*(1.-smoothstep(.88,.92,r));
return 2600.*float3(.28,2.2,4.5)*Pulse*(1.-smoothstep(.005,.022,d)+wing+.33*exp(-32.*d));""",False)
for label,color in [('Dawn','float3(.34,2.35,4.)'),('Cinder','float3(4.,.36,.03)')]:
    make('M_Spell'+label,'return 4700.*'+color+'*Pulse*(.72+.28*cos(UV.x*19.));',False)