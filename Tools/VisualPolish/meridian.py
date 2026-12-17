"""Meridian kit: centimetres, Z up, +X forward. Write OBJ intermediates outside Content."""
from eclipse import Shape, add, scale, radial, tau, sin, cos, pi
from pathlib import Path
import eclipse, random
eclipse.out=Path(__file__).resolve().parents[2]/'Saved'/'Meridian'
eclipse.out.mkdir(exist_ok=True)
dark, gold, ivory, light, red, ember, blue, copper, sea, ink, sun, stone, face, shade, edge, vein=range(16)

class Mesh(Shape):
    def quad(self,a,b,c,d,m):
        self.tri(a,b,c,m)
        self.tri(a,c,d,m)

    def skin(self,rows,colors,caps=True):
        for k,(lo,hi) in enumerate(zip(rows,rows[1:])):
            for i in range(len(lo)):
                m=colors[k] if isinstance(colors,list) else colors
                if callable(m):m=m(i,k)
                self.quad(lo[i-1],lo[i],hi[i],hi[i-1],m)
        if caps:
            for row,reverse,m in [(rows[0],True,colors[0] if isinstance(colors,list) else colors),
                                  (rows[-1],False,colors[-1] if isinstance(colors,list) else colors)]:
                v=row[::-1] if reverse else row
                for j in range(1,len(v)-1):self.tri(v[0],v[j],v[j+1],m if isinstance(m,int) else stone)

    def turned(self,p,rings,m,n=12,offset=0):
        rows=[]
        for h,x,y in rings:
            rows.append([add(p,(x*cos(tau*i/n+offset),y*sin(tau*i/n+offset),h)) for i in range(n)])
        self.skin(rows,m)

    def block(self,p,size,m,b=.08,trim=None):
        x,y,z=scale(size,.5)
        r=min(x,y)*b
        h=min(r*.45,z*.32)
        rows=[]
        for t,e in [(-z,h),(-z+h,0),(z-h,0),(z,h)]:
            a,c=x-e,y-e
            rows.append([add(p,(u,v,t)) for u,v in [(a,c-r),(a-r,c),(-a+r,c),(-a,c-r),(-a,-c+r),(-a+r,-c),(a-r,-c),(a,-c+r)]])
        self.skin(rows,[m,m,trim if trim is not None else m])

    def blade(self,a,b,width,depth,m,bend=0):
        # Ridged lance or feather, with a curved spine and tapered point.
        x,y,z=add(b,scale(a,-1))
        d=max(.001,(y*y+z*z)**.5)
        across=(0,z/d,-y/d)
        rows=[]
        for t,r in [(0,.19),(.28,.93),(.57,1),(.82,.62),(1,.012)]:
            p=add(add(a,scale((x,y,z),t)),scale(across,bend*sin(pi*t)))
            rows.append([add(p,scale(v,r)) for v in [(depth,0,0),scale(across,width),(-depth,0,0),scale(across,-width)]])
        self.skin(rows,m)

def advisor():
    m=Mesh()
    # Bell-shaped mantle, folded indigo habit and a gilt double hem.
    m.turned((0,0,0),[(11,31,42),(13,34,44),(17,34,44),(21,31,42),(27,30,41),(91,16,21),(110,16,19),(135,20,28),(151,14,29),(163,11,13)],
             [copper,gold,blue,gold,lambda i,k:blue if i%3 else ink,blue,blue,ivory,ivory],20)
    for i in range(16):
        a=tau*i/16
        def robe(t,h):return (t*cos(a),t*1.32*sin(a),h)
        p=robe(17,105); q=robe(31.8,26)
        m.rod(p,q,.65,1.12,copper if i%2 else gold,4)
        if i%2==0:m.gem(robe(30,32),(1.8,1.8,4),sun,4)
    # Central embroidered tabard.
    rows=[]
    for h,x,w in [(16,35,1),(37,31,13),(92,17,9),(116,18,11),(150,21,14)]:
        rows.append([(x-2,-w,h),(x+1,0,h),(x-2,w,h)])
    for a,b in zip(rows,rows[1:]):
        for i in (0,1):m.quad(a[i],a[i+1],b[i+1],b[i],ivory)
        for i in (0,2):m.rod(a[i],b[i],1,1,gold,5)
    m.gem((29,0,54),(4,7,16),gold,4)
    m.gem((32,0,54),(2,4,11),sea,4)
    for z,r in [(103,20),(108,19),(155,26),(161,20)]:
        m.turned((0,0,z),[(-2,r*.82,r),(0,r*.89,r+1),(2,r*.82,r)],gold,16)
    # Hood surrounds a recessed mask with two illuminated eyes.
    m.turned((-3,0,0),[(157,11,15),(165,18,19),(183,20,20),(196,14,16),(207,5,6),(210,1,1)],
             [ivory,ivory,ivory,ivory,gold],12)
    m.gem((15,0,179),(8,16,19),gold,8)
    m.gem((17,0,179),(8,14.6,17),ink,8)
    for d in (-1,1):
        m.rod((25,2*d,179),(22.6,9*d,181),.86,.45,light,5)
        m.blade((5,d*14,160),(4,d*23,203),4,3,gold,-2*d)
        m.gem((13,d*16,172),(3,2.8,8),light,4)
        m.rod((22,0,189),(15,14*d,185),1.5,.55,gold)
        # Sleeves, cuffs and open hands framing the floating book.
        m.gem((0,d*28,145),(14,14,13),gold,8)
        m.rod((0,d*27,145),(7,d*39,112),10,15,ivory,9)
        m.rod((7,d*39,112),(29,d*28,116),13,8,blue,9)
        m.rod((25,d*30,115),(31,d*27,116),10,9,gold,9)
        m.rod((31,d*27,116),(41,d*20,119),5,3,copper)
        for j in range(4):
            m.rod((40+j,d*(22-j),119),(46+j,d*(19-j),122),1.18,.7,ivory,5)
        m.rod((7,d*31,144),(15,0,134),1.3,1.3,gold)
    m.gem((21,0,145),(4,7,10),gold,4)
    m.gem((24,0,145),(2,4,7),light,4)
    m.gem((21,0,194),(2.4,5,10),gold,4)
    m.gem((23,0,194),(1.6,3,6),sun,4)
    m.save('Oracle')
    m=Mesh()
    for j in range(10):
        # Layered quills, high outer flight feathers and pendant inner blades.
        a=(-5,-7-2*j,4+j)
        b=(-22-1.4*j,-50-55*sin((j+1)*.178),-86+j*17)
        m.blade(a,b,8.6,3.7,ivory,(-7 if j<5 else 7))
        m.blade(add(a,(2,0,0)),add(b,(2,0,0)),1.1,2.4,gold,(-7 if j<5 else 7))
    for j in range(7):
        m.blade((1,-3,0),(0,-34-j*5,-43+14*j),6.2,4,gold if j%2==0 else sea,-3)
    m.blade((0,0,0),(-9,-66,70),10,6,gold,9)
    m.blade((3,-3,3),(-5,-64,64),6.8,5,ivory,8)
    m.gem((5,-23,16),(6,8,13),gold)
    m.gem((10,-23,16),(3,5,8),light)
    m.save('QuillWing')
    m=Mesh()
    for r,w,col in [(36,1.7,gold),(40,.6,sun),(30,.65,copper)]:m.arc((0,0,0),r,w,col,n=40)
    for j in range(12):
        v=radial(tau*j/12)
        m.rod(scale(v,36),scale(v,54 if j%3==0 else 46),3.5,.12,gold,4)
        m.gem(scale(v,36),(2.6,2.6,2.6),light if j%3==0 else sun,4)
    m.save('Ring')
    m=Mesh()
    for d in [-1,1]:
        def page(x,y,h):return (x,d*y,h+y*.32-x*.46)
        for h,col in [(-2,blue),(0,gold),(1,ivory),(2,ivory),(3,ivory)]:
            m.quad(page(-12,0,h),page(12,0,h),page(12,21,h),page(-12,21,h),col)
        for x in (-12,12):m.rod(page(x,0,0),page(x,21,0),1.6,1.6,gold,5)
        m.rod(page(-12,21,1),page(12,21,1),1.7,1.7,gold,5)
        for j in range(6):m.rod(page(-8+3*j,3,3.5),page(-8+3*j,16-j%3,3.5),.32,.32,copper,4)
    m.rod((-12,0,5),(12,0,-6),2,2,gold)
    m.gem((0,0,17),(3,4,8),light,4)
    m.save('Codex')

def modules():
    # Worn flagstones. Build a solid substrate under separated bevels.
    for name,n in [('Course',3),('Flag',2),('Bridge',2)]:
        m=Mesh()
        m.block((0,0,40),(100,100,80),shade,.012)
        for i in range(n):
            for j in range(n):
                t=100/n
                m.block((-50+(i+.5)*t,-50+(j+.5)*t,89),(t-.22,t-.22,22),
                        stone if (i+2*j)%4 else face,.046)
        if name=='Flag':
            for d in (-1,1):
                for e in (-1,1):
                    m.block((d*43,e*39,101),(1.05,10,2),copper,.1)
                    m.block((d*39,e*43,101),(9,1,2),copper,.1)
        m.save(name)
    for name in ['Lintel','Block','Rail']:
        m=Mesh()
        m.block((0,0,50),(96,92,92),stone,.085)
        for h in (8,92):
            m.block((0,0,h),(100,100,16),shade,.13,edge)
            m.block((0,0,18 if h==8 else 82),(98,97,4),copper,.1)
        if name!='Block':
            for d in [-1,1]:
                for j in [-1,0,1]:
                    m.gem((j*32,46*d,50),(4,7,24),gold,4)
                    m.gem((j*32,49*d,50),(3,4,14),vein,4)
        m.save(name)
    for name,n in [('Flute',10),('Spire',8),('Obelisk',6)]:
        m=Mesh()
        for z,h,r,q,col in [(0,5,50,50,shade),(5,3,50,46,face),(8,2,45,45,copper),
                (10,6,43,34,stone),(16,2,36,36,gold),(18,58,32,29,stone),
                (76,2,35,35,copper),(78,8,30,44,face),(86,3,45,45,edge),(89,2,45,45,gold),
                (91,5,46,50,stone),(96,4,50,50,shade)]:
            m.turned((0,0,0),[(z,r,r),(z+h,q,q)],col,n,pi/n)
        for j in range(n):
            x,y=cos(tau*j/n),sin(tau*j/n)
            m.rod((29*x,29*y,19),(26*x,26*y,76),2,1.7,edge,5)
            if j%2==0:
                m.rod((31*x,31*y,57),(28*x,28*y,75),2,3,copper,4)
                m.rod((33*x,33*y,61),(30*x,30*y,74),.86,1.6,vein,4)
                if name!='Flute':m.rod((31*x,31*y,79),(45*x,45*y,95),5,1,gold,4)
        m.save(name)
    # Half of a pointed vault. Negative Y is the load-bearing outer pier.
    m=Mesh()
    for z,h,w,t,col in [(0,7,100,36,shade),(7,3,94,32,edge),(10,1.7,89,30,gold),
                         (11.7,42,76,25,stone),(53.7,4,91,29,edge),(57.7,1.8,96,30,copper),(59.5,4,100,33,shade)]:
        m.block((0,-32,z+h*.5),(w,t,h),col,.125)
    for d in (-1,1):
        m.block((d*38,-32,34),(5,7,36),shade,.1)
        m.gem((d*41,-32,42),(4,5,11),gold,4)
        m.gem((d*44,-32,42),(2.6,3,7.5),vein,4)
    def vault(t,f,x):
        return (x,-46+28*f+(96-28*f)*(1-cos(t)),63+(37-10*f)*sin(t))
    for j in range(9):
        t0,t1=(j+.002)*pi/18,(j+.998)*pi/18
        w=49 if j in (0,4,8) else 42
        m.skin([[vault(t,f,x) for f,x in [(0,-w),(0,w),(1,w),(1,-w)]] for t in (t0,t1)],
               [face if j%2 else stone])
        for d in [-1,1]:
            m.quad(vault(t0,.78,d*(w+.5)),vault(t1,.78,d*(w+.5)),vault(t1,.88,d*(w+.5)),vault(t0,.88,d*(w+.5)),gold)
    m.save('Vault')
    m=Mesh()
    for j in range(16):
        m.block((0,-50+(j+.5)*6.25,3.125+6.25*j),(100,6.25,6.25),stone if j%3 else face,.09)
        m.block((0,-50+(j+.08)*6.25,5.45+6.25*j),(97,1,1.4),edge,.12)
        for d in [-1,1]:m.block((46*d,-50+(j+.5)*6.25,6.25*(j+1)),(1.2,6,.15),gold,.05)
    m.save('Tread')
    m=Mesh()
    for i in (-1,0,1):
        for j in range(4 if i!=1 else 3):
            m.block((i*32,0,11+j*22),(22,92,21.7),stone,.15,edge)
        m.block((i*32,0,91 if i!=1 else 68),(28,100,9),copper,.16)
        m.block((i*32,0,97 if i!=1 else 74),(30,100,6),face,.15)
    m.save('Ruin')
    for seed,name in enumerate(['Cinder','Scree','Escarpment','SpireRock','Keel','Glass','Crag','Reef']):
        rng=random.Random(seed+123)
        m=Mesh()
        shard=name in ('Glass','Keel')
        n=7 if shard else 9
        def rock(cx,cy,z,h,r,main):
            rays=[rng.uniform(.76,1.12) for i in range(n)]
            rows=[]
            for level,radius in [(0,.6),(.2,1.),(.69,.91),(.88,.64),(1,.045 if shard else .42)]:
                coords=[]
                for i in range(n):
                    a=tau*i/n+.24*level
                    b=r*radius*rays[i]*rng.uniform(.91,1.09)
                    coords.append((cx+b*cos(a)+level*r*.14,cy+b*sin(a),z+h*(level+rng.uniform(-.047,.047))))
                rows.append(coords)
            def basalt(i,k):
                if shard:return [shade,stone,edge,vein][(i+k//3)%4]
                return rng.choice([shade,stone,stone,face] if k>0 else [dark,shade])
            m.skin(rows,basalt)
            for i in range(0,n,3):
                for j in (1,2):
                    a,b=rows[j][i],rows[j+1][i]
                    m.rod(a,b,r*.019,r*.011,vein if shard or name=='Cinder' else copper,4)
        rock(0,0,0,100,43,True)
        for j in range(4):
            a=j*pi/2+.32
            rock(32*cos(a),32*sin(a),0,rng.uniform(33,80),rng.uniform(13,24),False)
        m.save(name)

if __name__=='__main__':
    advisor()
    modules()
