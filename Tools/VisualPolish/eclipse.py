"""Original, faceted eclipse ornaments. OBJ in Unreal units, one UV palette per mesh."""
from math import cos, sin, tau, pi, sqrt
from pathlib import Path
out=Path(__file__).resolve().parents[2]/'Saved'/'Eclipse'
out.mkdir(exist_ok=True)
iron,gold,bone,ice,ruby,ember,blue,brass,sea,ink,sun=range(11)
def add(a,b):return tuple(x+y for x,y in zip(a,b))
def scale(a,n):return tuple(x*n for x in a)
def cross(a,b):
    x,y,z=a;u,v,w=b
    return y*w-z*v,z*u-x*w,x*v-y*u
def unit(a):return scale(a,1/sqrt(sum(v*v for v in a)))
def radial(a):return (0,cos(a),sin(a))

class Shape:
    def __init__(self): self.lines=[];self.count=0
    def tri(self,a,b,c,m):
        # Unique flat normals. U selects a swatch, V keeps each island nondegenerate.
        for (x,y,z),(u,v) in zip((a,b,c),((.3,.2),(.7,.2),(.5,.8))):
            self.lines.extend([f'v {x:.5f} {-y:.5f} {z:.5f}',f'vt {(m+u)/16:.6f} {v}'])
        self.lines.append('f '+' '.join(f'{k}/{k}' for k in range(self.count+1,self.count+4)))
        self.count+=3
    def rod(self,a,b,r,s,m,n=8):
        d=unit(add(b,scale(a,-1)))
        y=unit(cross((0,0,1) if abs(d[2])<.95 else (1,0,0),d))
        z=cross(d,y)
        def ray(i):return add(scale(y,cos(tau*i/n)),scale(z,sin(tau*i/n)))
        for i in range(n):
            l,h=ray(i),ray(i+1)
            p,q=add(a,scale(l,r)),add(a,scale(h,r))
            u,v=add(b,scale(l,s)),add(b,scale(h,s))
            if r:self.tri(p,q,u,m);self.tri(a,q,p,m)
            if s:self.tri(q,v,u,m);self.tri(b,u,v,m)
    def gem(self,p,size,m,n=6):
        x,y,z=size
        for j in range(n):
            a,b=[add(p,(0,y*cos(tau*k/n),z*sin(tau*k/n))) for k in (j,j+1)]
            self.tri(add(p,(x,0,0)),a,b,m)
            self.tri(add(p,(-x,0,0)),b,a,m)
    def arc(self,p,r,w,m,start=0,end=tau,n=32):
        for j in range(n):
            a,b=[add(p,scale(radial(start+(end-start)*k/n),r)) for k in (j,j+1)]
            self.rod(a,b,w,w,m,5)
    def save(self,name):
        (out/('SM_'+name+'.obj')).write_text('\n'.join(self.lines)+'\n')

def seraph():
    s=Shape()
    # Double solar aureole and long cardinal rays.
    p=(-18,0,12)
    s.arc(p,31,1.25,gold)
    s.arc(p,28,.52,ice)
    for j in range(16):
        v=radial(tau*j/16)
        length=17 if j%4==0 else 8 if j%2==0 else 4
        s.rod(add(p,scale(v,31)),add(p,scale(v,31+length)),2.2,0,gold,4)
        s.gem(add(p,scale(v,31)),(2.6,1.5,1.5),ice)
    for d in [-1,1]:
        s.rod((0,d*8,1),(-10,d*22,24),4,0,gold,5)
        s.rod((6,d*7,1),(0,d*12,19),2,0,bone,5)
        s.rod((10,0,0),(9,d*9,3),1.4,1,blue)
        s.rod((11,0,0),(10,d*8,3),.6,.25,ice)
    s.gem((10,0,7),(4,4,9),gold,4)
    s.gem((13,0,7),(2,2.3,5),ice,4)
    s.save('Seraph')
    s=Shape()
    for d in [-1,1]:
        s.rod((10,0,0),(1,d*23,7),3.7,2,gold)
        s.gem((1,d*22,9),(10,12,7),bone)
        s.rod((2,d*23,9),(-12,d*36,18),5,0,gold,5)
    s.gem((12,0,0),(5,10,15),blue,4)
    s.gem((16,0,0),(3,6,11),gold,4)
    s.gem((19,0,0),(2,3,7),ice,4)
    s.save('Aegis')

def viper():
    s=Shape()
    for d in [-1,1]:
        for j in range(3):
            a=(4,d*(8+4*j),5-6*j)
            b=(-11,d*(16+7*j),25-6*j)
            c=(-49+4*j,d*(19+8*j),41-10*j)
            s.rod(a,b,6,4,ruby,6)
            s.rod(b,c,4.6,0,iron,6)
            s.rod(add(a,(4,0,0)),add(b,(4,0,0)),1.8,.8,ember,5)
            s.rod(b,add(b,scale(unit(add(c,scale(b,-1))),4)),5.2,4.8,brass)
        s.rod((15,0,-3),(6,d*13,3),3.2,4,ink,5)
        s.rod((18,0,-2),(10,d*13,4),1.1,.55,ember)
        s.rod((11,d*10,-2),(16,d*6,-15),2.5,0,bone)
    s.gem((12,0,5),(6,7,14),ruby,4)
    s.gem((18,0,6),(2,2.4,8),ember,4)
    s.save('Viper')
    s=Shape()
    for d in [-1,1]:
        for j in range(3):
            a=(7-j*5,d*(15+j*5),3)
            b=(-21-j*6,d*(36+j*7),13-j*3)
            s.rod(a,b,6,0,ruby,5)
            s.rod(add(a,(4,0,2)),b,1.4,0,ember)
    s.save('Barbs')


def sentinels():
    # Ground guard: a closed sun mask and a low fan instead of the high solar halo.
    s=Shape()
    s.gem((6,0,2),(10,12,14),blue,8)
    for d in [-1,1]:
        s.rod((14,0,3),(9,d*10,5),1.3,.7,sun)
        s.rod((11,d*8,-4),(13,d*4,-12),2.8,.4,gold,5)
        for j in range(3):
            s.rod((1,d*8,2-j*3),(-7,d*(14+j*3),22-j*4),3.2,0,bone if j==1 else gold,5)
    s.gem((15,0,4),(2,2.3,12),gold,4)
    s.arc((-12,0,3),23,1.4,brass,.1,pi-.1,16)
    s.gem((-12,0,27),(2.5,4,6),sun,4)
    s.save('Vigil')
    s=Shape()
    for d in [-1,1]:
        s.gem((1,d*22,3),(12,12,11),blue)
        for j in range(3):
            s.rod((10,d*(19+j*4),9-j*3),(6,d*(23+j*4),-4-j*3),5.2,1.5,gold if j==0 else bone,5)
        s.rod((14,0,-7),(9,d*20,6),2.3,3.1,gold,6)
    s.gem((13,0,-5),(6,10,14),brass,4)
    s.gem((18,0,-4),(3,5,8),sun,4)
    s.save('Gorget')
    s=Shape()
    s.rod((-4,0,0),(0,0,0),31,31,brass,10)
    s.rod((0,0,0),(4,0,0),30,27,blue,10)
    s.arc((4,0,0),25,1.15,gold,n=20)
    s.arc((5,0,0),13,1.65,gold,n=20)
    s.gem((6,0,0),(4,6,12),sun,4)
    for j in range(10):
        v=radial(tau*j/10)
        s.rod(add((5,0,0),scale(v,15)),add((5,0,0),scale(v,24)),2.6,0,bone,4)
        s.gem(add((2,0,0),scale(v,29)),(2,1.5,1.5),gold)
    s.save('Dawn')
    # Heavy demon: curled horns, riveted jaw guard and layered basalt shoulder scales.
    s=Shape()
    for d in [-1,1]:
        pts=[(1,10,6),(-8,25,14),(-7,37,7),(5,43,-5),(17,36,-14),(25,28,-9),(30,26,1)]
        radii=[10,10,8,7,5,3,0]
        for i in range(len(pts)-1):
            a,b=[(x,d*y,z) for x,y,z in pts[i:i+2]]
            s.rod(a,b,radii[i],radii[i+1],iron if i<4 else brass,8)
            if i<5:s.rod(a,add(a,scale(unit(add(b,scale(a,-1))),1.8)),radii[i]+.55,radii[i]+.55,brass if i!=2 else ember)
        s.rod((18,0,-1),(10,d*15,3),2,1,ember)
        s.rod((9,d*14,-7),(18,d*8,-19),5,2,brass,5)
        s.rod((19,d*9,-18),(25,d*9,-3),3,0,bone,5)
    s.gem((8,0,6),(11,17,14),iron)
    s.gem((18,0,7),(3,4,8),ember,4)
    s.save('Ram')
    s=Shape()
    for d in [-1,1]:
        for j in range(3):
            a=(-3,d*(24+7*j),6-5*j)
            s.gem(a,(19,18,14),iron if j!=1 else ruby)
            s.rod(a,(-16,d*(34+11*j),36-8*j),7,0,brass if j==1 else iron,6)
            s.rod(add(a,(16,-6*d,3)),add(a,(12,10*d,-1)),1.6,.5,ember)
    s.gem((15,0,-4),(8,16,17),iron)
    s.arc((23,0,-4),8,1.3,brass,n=12)
    s.gem((24,0,-4),(4,5,9),ember,4)
    s.save('Basalt')

if __name__=='__main__':
    seraph()
    viper()
    sentinels()
