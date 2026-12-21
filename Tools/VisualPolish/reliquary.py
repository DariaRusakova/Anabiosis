"""Original modular character sculpts in cm. X forward, Z up."""
from eclipse import *

def ell(s,p,d,m,n=10):
    x,y,z=d
    def pt(i,t):
        a=tau*i/n
        return add(p,(x*cos(a)*cos(t),y*sin(a)*cos(t),z*sin(t)))
    for i in range(n):
        for a,b in zip([-pi/2,-.77,-.19,.42,.98],[-.77,-.19,.42,.98,pi/2]):
            if a>-pi/2:s.tri(pt(i,a),pt(i+1,a),pt(i,b),m)
            if b<pi/2:s.tri(pt(i+1,a),pt(i+1,b),pt(i,b),m)

def blade(s,a,b,w,m,axis=(0,1,0)):
    c=add(scale(a,.6),scale(b,.4))
    r=scale(unit(cross(add(b,scale(a,-1)),axis)),w*.36)
    t=scale(axis,w)
    for d in [-1,1]:
        l,h=add(c,scale(t,d)),add(c,scale(t,-d))
        k=add(c,scale(r,d))
        for p,q in [(a,l),(l,b),(b,h),(h,a)]:s.tri(p,q,k,m)

def crown(s,p,r,m,lit):
    s.arc(p,r,1.25,m,n=24)
    s.arc(p,r-3,.46,lit,n=24)
    for j in range(12):
        v=radial(j*tau/12)
        s.rod(add(p,scale(v,r)),add(p,scale(v,r+(12 if j%3==0 else 4))),2,0,m,4)
        s.gem(add(p,scale(v,r)),(2,2,2),lit,4)

def figure(i,name):
    holy=i<4
    guard,seraph,archer,seer,brute,stalker,bat,judge=[i==j for j in range(8)]
    width=[24,19,14,19,34,20,19,26][i]
    col=[bone,blue,bone,sea,ruby,iron,ruby,ink][i]
    trim=[gold,gold,sea,gold,brass,ruby,brass,gold][i]
    light=[sun,ice,ice,sun,ember,ember,sun,ember][i]
    s=Shape()
    # Fitted breastplate, flared belt and articulated central keel.
    w=width
    ell(s,(0,0,24),(.68*w,w,24 if not bat else 18),col)
    ell(s,(0,0,7),(.54*w,.7*w,16),blue if holy else iron)
    for j in range(3):
        s.rod((0,0,3+j*4),(0,0,6+j*4),w*(.65+.03*j),w*(.7+.03*j),trim if j!=1 else ink,10)
    for d in [-1,1]:
        for j in range(3):
            p=(w*.62-1.5*j,0,18+j*6)
            tip=(2,d*(w+4),26+j*7)
            blade(s,p,tip,5,bone if holy and j==2 else trim if j==1 else col,(0,0,1))
        if not bat:
            blade(s,(0,d*.6*w,6),(-8,d*(w+6),-29 if not archer else -15),w*.35,col,(1,0,0))
    s.gem((.7*w,0,24),(5,9,14),trim,4)
    s.gem((.7*w+4,0,24),(3,5,10),light,4)
    if judge or seer or seraph or archer:
        for j in range(16):
            a=tau*j/16
            def skirt(r,z):return (cos(a)*r-abs(z)*(.34 if archer else .07),sin(a)*r,z)
            length=(67 if seer or judge else 42 if seraph else 14+43*max(0,-cos(a)))
            s.rod(skirt(w*.46,5),skirt(w*1.12,-length),.23*w,.285*w,col if j%2 else (blue if holy else ruby),5)
            s.rod(skirt(.73*w,5),skirt(1.39*w,-length),.5,1.3,trim,4)
            s.gem(skirt(1.37*w,-length+1),(2,2,4),light if j%4==0 else gold,4)
    if not holy:
        for j in range(5):s.rod((-w*.48,0,11+j*6),(-w*.9-10,0,18+j*8),5,0,brass,5)
    s.save(name+'Torso')
    s=Shape()
    if holy:
        # Face, crown, swept hair and split mask
        ell(s,(0,0,0),(10,10,13),bone if archer else ink)
        if archer:
            for j in range(9):
                y=(j-4)*2.55
                s.rod((-5,y*.66,7),(-13,y,-14),4,3.7,gold,6)
                s.rod((-13,y,-14),(-31,y*1.25,-42+abs(y)),3.7,.12,bone,5)
            ell(s,(-2,0,7),(10.8,11,8),gold)
            s.rod((9,-8,2),(9,8,2),2,2,sea)
        else:
            ell(s,(-3,0,3),(10,13,14),col)
            s.gem((7,0,0),(6,12,16),ink,6)
        for d in [-1,1]:
            s.rod((13,1*d,0),(10,8*d,2),1.15,.45,light)
            blade(s,(8,d*8,-7),(-2,d*(14 if guard else 23),23),3.5,trim)
            if guard or seer:s.rod((11,d*9,3),(12,d*4,-13),2,.7,bone,5)
        s.gem((12,0,9),(3,4,7),trim,4)
        s.gem((15,0,9),(1,2,4),light,4)
        if guard:
            blade(s,(0,0,11),(-32,0,30),10,blue,(0,0,1))
            s.rod((8,0,10),(-13,0,25),3,2,gold)
        elif archer:
            for d in [-1,1]:blade(s,(0,d*6,10),(-10,d*12,30),3,gold)
            crown(s,(-8,0,25),12,gold,ice)
        else:crown(s,(-16,0,3),32 if seer else 24,gold,light)
    else:
        # Chitin brow, bifurcated horns, recessed maw and gold-capped tusks.
        r=16 if brute or bat else 12
        ell(s,(1,0,1),(r,r,15),col)
        s.gem((r,0,-6),(7,r,13),ink,8)
        for d in (-1,1):
            path=[(-4,d*r*.62,9),(-7,d*r*1.46,16),(-6,d*r*1.95,26),(3,d*r*1.6,41)]
            if brute:path=[(0,d*13,6),(-4,d*30,17),(5,d*43,7),(12,d*41,-7),(20,d*29,-1)]
            if stalker:path=[(0,d*10,6),(-17,d*17,11),(-43,d*23,18)]
            if bat:path=[(0,d*10,7),(-11,d*24,22),(-13,d*22,39)]
            for j,(a,b) in enumerate(zip(path,path[1:])):
                s.rod(a,b,9-j*2,0 if b==path[-1] else 7-j*2,bone if b==path[-1] else trim,7)
            s.rod((r+2,d,3),(r*.5,d*r,10),4,5,trim,5)
            s.rod((r+5,2*d,2),(r,d*r,6),1.75,.6,ember,5)
            for j in range(4):
                s.rod((r+6-j,d*(1.6+3*j),-3),(r+8-j,d*(1.6+3*j),-7-(j%2)*3),1.6,0,bone,5)
            if bat or brute:
                s.rod((r,d*13,-1),(r+9,d*13,-11),5,3.2,brass)
                s.rod((r+9,d*13,-11),(r+10,d*7,-26),3.2,0,bone)
        s.gem((r+2,0,10),(4,5,9),trim,4)
        s.gem((r+5,0,10),(2,2,6),light,4)
        if judge:crown(s,(-14,0,3),32,brass,ember)
    s.save(name+'Mask')
    s=Shape()
    if seraph or seer or archer:
        # mirrored tiers of individually bevelled feathers
        for j in range(10):
            a=(-5,8,12-j*2)
            b=(-24,58+3*j,74-10*j) if seraph else (-20,97-j*4,44-j*9)
            if archer:b=(-29,65-j*3,49-j*9)
            mid=(-11,35,30-j*5)
            blade(s,a,b,7,bone if j%3 else gold,(0,.5,.866))
            blade(s,a,mid,5,sea if archer else blue,(0,.5,.866))
            s.rod(a,b,.91,.08,light,4)
    elif not holy:
        if bat or stalker:
            tips=[(-21,20,8),(-18,47,36),(-29,83,43),(-27,72,20),(-27,76,0),(-24,49,7),(-19,38,-16),(-12,15,-9)]
            if stalker:tips=[(x*1.8,y*.52,z*.88) for x,y,z in tips]
            for j,(a,b) in enumerate(zip(tips,tips[1:])):
                s.tri((-9,29,22),a,b,ruby if j%2 else ink)
                s.rod(a,b,2,1,iron)
                if j%2:s.rod((-9,29,22),b,2,.1,brass)
            s.rod((-9,29,20),(-8,29,38),4,0,bone)
        else:
            for j in range(5):
                s.rod((0,18,3-j*5),(-20,50+j*3,37-j*10),6,0,trim if j%2 else ruby,5)
    else:
        blade(s,(0,10,6),(-16,28,-71),19,blue)
        blade(s,(0,10,6),(-14,28,-60),14,brass)
    s.save(name+'Wing')
    for d in [-1,1]:
        s=Shape()
        elbow=(5,d*7,-23)
        hand=(23,d*4,-40)
        if seer or judge:hand=(34,-d*(w-8),-12)
        if bat:hand=(15,d*8,-21);elbow=(1,d*6,-12)
        if archer:hand=(38,d*6,-9);elbow=(18,d*8,-6)
        if guard and d==-1:hand=(31,2,-16)
        r=10 if brute else 6 if not archer else 4.5
        s.rod((0,0,0),elbow,r+1,r,col)
        s.rod(elbow,hand,r+2,r*.87,trim if holy else iron)
        ell(s,(0,0,0),(r*1.45,r*1.8,r*1.38),trim)
        if not archer:s.gem((0,d*4,6),(r*1.5,r*2,r),col,6)
        ell(s,hand,(r,r,r),blue if holy else ruby)
        for j in range(4):
            p=add(hand,(r*.55,(j-1.5)*r*.4,0))
            s.rod(p,add(p,(6,0,-11) if not holy else (3,0,-4)),r*.22,.2,bone if not holy else gold,5)
        if guard:
            if d==-1:
                for x,rad,m in [(1,35,brass),(4,32,blue),(6,27,iron)]:
                    s.rod(add(hand,(x,0,0)),add(hand,(x+3,0,0)),rad,rad-2,m,12)
                crown(s,add(hand,(11,0,0)),21,gold,sun)
                s.gem(add(hand,(14,0,0)),(7,11,17),sun,4)
            else:
                s.rod(add(hand,(-11,0,-4)),add(hand,(15,0,6)),2,2,iron)
                s.rod(add(hand,(12,0,-4)),add(hand,(6,0,14)),2,2,gold)
                blade(s,add(hand,(10,0,5)),add(hand,(79,0,51)),7,bone,(0,0,1))
        if archer and d==1:
            for k in [-1,1]:
                a=add(hand,(18,0,k*34));b=add(hand,(-3,0,k*57))
                s.rod(hand,a,2,3,gold)
                s.rod(a,b,3,0,bone)
                s.rod(b,add(hand,(-23,0,2)),.34,.34,ice,4)
            s.rod(add(hand,(-25,0,2)),add(hand,(45,0,2)),.84,.8,ice)
            s.gem(add(hand,(46,0,2)),(8,3,3),ice)
        if (seer or judge or seraph) and d==1:
            p=(40,-w,1)
            crown(s,p,14,trim,light)
            s.gem(p,(10,8,11),light,4)
        if stalker:blade(s,hand,add(hand,(47,0,-22)),6,ember,(0,0,1))
        s.save(name+('Left' if d<0 else 'Right'))
    s=Shape()
    knee=(7,3,-35)
    foot=(-1,6,-67)
    if bat:knee=(9,6,-14);foot=(-5,4,-25)
    r=11 if brute else 6 if archer else 8
    s.rod((0,0,0),knee,r*1.2,r,ink if holy else col)
    s.rod(knee,foot,r,r*.68,col)
    s.gem(add(knee,(6,0,0)),(6,r,r*1.45),trim)
    s.rod(add(foot,(0,0,7)),add(foot,(0,0,11)),r,r,trim)
    ell(s,add(foot,(4,0,-2)),(r*1.45,r,r*.69),ink)
    for j in range(3):
        p=add(foot,(6,j*4-4,-1))
        s.rod(p,add(p,(12,0,-4)),3,0,bone if not holy else trim)
    s.save(name+'Leg')

names=['Custodian','Herald','Sagitta','Sibyl','Siege','Razor','Gnasher','Notary']
for i,name in enumerate(names):figure(i,name)

def market():
    s=Shape()
    def pillar(x,y,z,h,r,q,m):s.rod((x,y,z),(x,y,h),r,q,m,8)
    def box(p,l,w,h,m):
        a=[add(p,(i*l*.5,j*w*.5,k*h*.5)) for i in [-1,1] for j in [-1,1] for k in [-1,1]]
        for i,j,k,t in [(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(1,5,7,3),(0,2,6,4)]:
            s.tri(a[i],a[j],a[k],m);s.tri(a[i],a[k],a[t],m)
    box((0,0,45),74,204,88,blue)
    for z in (7,81,95):box((0,0,z),88,216,6,gold if z==81 else brass)
    for d in [-1,1]:
        pillar(-24,d*91,0,220,7,5,iron)
        for z in [17,104,170,206]:pillar(-24,d*91,z,z+9,10,10,gold)
        s.gem((-24,d*91,233),(11,11,24),sun)
        box((39,d*93,45),7,7,78,brass)
        for j in range(3):
            s.gem((39,d*(31+j*20),44),(5,8,19),sea)
        s.rod((-24,d*91,170),(53,d*91,194),4,4,brass)
        s.rod((50,d*91,194),(50,d*91,161),.8,.8,gold)
        s.gem((50,d*91,149),(11,11,17),sun)
        for z in [136,162]:pillar(50,d*91,z,z+4,10,10,brass)
    for j in range(11):
        y=(j-5)*21
        m=sea if j%2 else blue
        for y1,y2 in [(y-10.6,y+10.6)]:
            a,b,c,d=(-54,y1,237),(-54,y2,237),(58,y2,194),(58,y1,194)
            s.tri(a,b,c,m);s.tri(c,d,a,m)
            s.tri(c,d,(58,y,172),m)
            s.rod((58,y,172),d,1.3,1.3,gold)
            s.rod((58,y,172),c,1.3,1.3,gold)
            s.rod(a,d,1,1,brass)
    for j in range(6):
        y=45+12*(j%3)
        x=11-22*(j//3)
        ell(s,(x,y,108),(6,6,9),ice if j%2 else ember)
        pillar(x,y,112,121,3,3,gold)
    for j in range(3):
        y=-61+17*j
        pillar(0,y,101,130,2,2,brass)
        box((0,y,124),4,19,4,gold)
        blade(s,(0,y,126),(-6,y,176-j*8),6,bone)
    # Two-pan balance
    pillar(14,0,98,151,3,2,gold)
    s.rod((14,-25,148),(14,25,148),2,2,gold)
    for y in [-22,22]:
        pillar(14,y,123,127,4,10,brass)
        for d in [-1,1]:s.rod((14,y+d*9,127),(14,y,148),.65,.65,sun)
    crown(s,(45,0,45),24,gold,sun)
    s.gem((46,0,45),(8,12,20),sun,4)
    s.save('SoulBazaar')
    # One rigid 34.5 degree voussoir. Its origin is on the pitch circle.
    s=Shape()
    def v(t,r,x):return (x,r*sin(t),r*cos(t)-208)
    def quad(a,b,c,d,m):
        s.tri(a,b,c,m)
        s.tri(a,c,d,m)
    for j in range(8):
        a,b=[(k-4)*34.35*pi/1440 for k in (j,j+1)]
        for ri,ro,m in [(188,194,brass),(194,197,gold),(197,219,iron),(219,222,brass),(222,227,gold)]:
            for face in [-30,30]:
                quad(v(a,ri,face),v(b,ri,face),v(b,ro,face),v(a,ro,face),m)
            if j in (0,7):
                t=a if j==0 else b
                quad(v(t,ri,-30),v(t,ro,-30),v(t,ro,30),v(t,ri,30),brass)
        for r in (188,227):
            quad(v(a,r,-30),v(b,r,-30),v(b,r,30),v(a,r,30),brass)
        for face in [-31,31]:
            s.rod(v(a,208,face),v(b,208,face),1,1,brass,5)
    for d in (-1,1):
        s.gem((30*d,0,0),(7,23,18),gold,4)
        s.gem((35*d,0,0),(6,16,12),sea,4)
        s.gem((39*d,0,0),(3,10,7),sun,4)
        for sign in (-1,1):
            s.gem(v(sign*.19,208,d*31),(3,6,6),gold,4)
            s.gem(v(sign*.19,208,d*34),(2,3,3),ice,4)
    s.save('Keystone')
market()

def sill():
    # Two halves of a fractured voussoir frame with exposed bronze ribs
    s=Shape()
    for d in [-1,1]:
        for j in range(6):
            a=pi*(.56+j*.061)
            b=a+.184
            def v(t,r,x):return (x,d*r*(-cos(t)),235-r*sin(t))
            for ra,rb,m in [(188,195,brass),(195,220,iron),(220,227,gold)]:
                q=[v(a,ra,30),v(b,ra,30),v(b,rb,30),v(a,rb,30)]
                s.tri(q[0],q[1],q[2],m);s.tri(q[0],q[2],q[3],m)
                back=[add(vertex,(-60,0,0)) for vertex in q]
                s.tri(back[0],back[2],back[1],m)
                s.tri(back[0],back[3],back[2],m)
                edges=[(1,2),(3,0)]
                if ra==188:edges.append((0,1))
                if rb==227:edges.append((2,3))
                for i,k in edges:
                    s.tri(q[i],back[i],q[k],m)
                    s.tri(q[k],back[i],back[k],m)
            s.gem(v(a+.09,208,35),(6,7,7),sun if j%2 else gold,4)
        for j in range(3):
            s.rod((0,d*(193+j*14),114),(9,d*(204+j*17),166+j*15),14,2,brass if j==1 else iron,5)
        for j in range(4):
            s.gem((26+j*7,d*(223+j*16),8),(30-j*4,17,13+j%2*9),iron,5)
    s.save('Fracture')
sill()
