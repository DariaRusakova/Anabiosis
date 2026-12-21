"""Eclipse collection: the pact keeper and two kinetic weapons."""
from eclipse import *

def keeper():
    s=Shape()
    def zband(z,h,a,b,m):s.rod((0,0,z),(0,0,h),a,b,m,10)
    # Layered fluted mantle, dangling seals and embroidered hem
    zband(0,75,34,15,ink)
    for j in range(12):
        t=tau*j/12
        def at(r,h):return (cos(t)*r,sin(t)*r,h)
        s.rod(at(14,74),at(30,10+4*(j%2)),6,9,ruby if j%2 else iron,5)
        s.rod(at(18,74),at(39,6),.65,1.3,brass,5)
        s.gem(at(37,14),(2,2,6),gold,4)
    zband(64,102,16,26,ruby)
    for i in range(4):zband(62+4*i,65+4*i,20-i,20-i,brass if i%2 else gold)
    zband(97,114,24,30,iron)
    zband(112,116,30,32,gold)
    s.gem((5,0,121),(15,14,21),ink)
    s.gem((19,0,118),(5,8,14),brass,4)
    s.gem((24,0,114),(2,3,7),ember,4)
    for d in (-1,1):
        def path(points,rs,ms):
            for i,(p,q) in enumerate(zip(points,points[1:])):
                s.rod((p[0],d*p[1],p[2]),(q[0],d*q[1],q[2]),rs[i],rs[i+1],ms[i],7)
        path([(0,8,126),(-6,23,137),(-5,26,149),(2,22,158),(8,15,166)],[8,6,4,3,0],[brass,ruby,gold,iron])
        path([(19,2,123),(16,11,126)],[1.2,.45],[sun])
        path([(19,0,126),(14,14,131),(-2,18,137)],[2,3,0],[gold,brass])
        path([(0,23,101),(5,33,77),(29,22,89)],[11,8,7],[ruby,iron])
        path([(24,24,86),(30,22,90),(36,16,93)],[8,8,5],[gold,ink])
        s.gem((0,d*27,106),(17,17,14),brass)
        for j in range(3):
            s.rod((-j*5,d*(24+5*j),111),(-14,d*(31+8*j),128-j*4),5,0,gold if j==0 else iron,5)
        for j in range(6):
            a=j/6
            s.gem((26-14*a,d*(3+21*a),84+24*a),(3,3,3),gold)
        for i in range(4):
            path([(36,17,90+i*2),(40,11,92+i*2),(41,9,94+i*2)],[1.2,.9,0],[brass,bone])
    # Suspended infernal contract seal
    s.arc((38,0,104),13,1.3,gold)
    s.arc((38,0,104),10,.45,ember)
    s.gem((38,0,104),(6,6,9),ember,4)
    s.gem((44,0,104),(2,3,6),sun,4)
    for i in range(8):
        t=tau*i/8
        s.gem(add((38,0,104),scale(radial(t),13)),(2,2,2),sun,4)
    s.save('PactKeeper')

def gun(long):
    s=Shape()
    z,end,metal,body,glow=(2,61,brass,iron,ember) if long else (5,32,gold,blue,ice)
    def band(x,y,r,q,m,n=8):s.rod((x,0,z),(y,0,z),r,q,m,n)
    def box(x,y,h,l,w,t,m):
        p=[(x+l*a/2,y+w*b/2,h+t*c/2) for a in (-1,1) for b in (-1,1) for c in (-1,1)]
        for a,b,c,d in [(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(1,5,7,3),(0,2,6,4)]:
            s.tri(p[a],p[b],p[c],m);s.tri(p[a],p[c],p[d],m)
    s.rod((-6,0,-12),(-1,0,z),2.5,3,ink)
    for i in range(5):s.rod((-6+i,0,-12+2*i),(-5.8+i,0,-11+2*i),2.8,2.8,metal)
    box(6,0,z,24,6,7,body)
    box(6,0,z-3.5,25,6.3,1,metal)
    band(-7,-5,3,4,metal)
    band(-7.2,-7,1.9,1.9,ink)
    band(-7.4,-7.2,1,1,glow)
    band(14,end-4,3.1,1.8,ink)
    for d in [-1,1]:
        box(5,d*3.12,z+1,21,.45,1,metal)
        box(9,d*3.45,z+1,10,.3,.45,glow)
        for j in range(5):box(-4+j*1.5,d*3.23,z-1,.64,.46,2,brass)
        box(-4,d*2,z+4.3,2,1,1.6,metal)
        box(-5,d*2,z+4.3,.2,.6,.6,glow)
    if long:
        box(12,0,z-10,6,4,14,ink)
        for j in range(5):box(12,0,z-6-2*j,6.4,4.5,.65,brass)
        s.rod((21,-4,-12),(21,-4,1),2,2.6,iron)
        band(16,41,4,3.7,body)
        for j in range(8):
            band(18+3*j,19.4+3*j,4.3,4.3,brass if j%3==0 else iron)
            box(1+j*1.8,0,z+4,1.2,3,.8,iron)
        for d in [-1,1]:
            box(29,d*3.9,z,22,.8,.8,ember)
        band(41,44,4.4,3,brass)
        band(49,52,2.4,2.4,gold)
    else:
        band(15,24,4,3.6,bone)
        for j in range(6):
            v=radial(tau*j/6)
            s.rod(add((16,0,z),scale(v,4)),add((23,0,z),scale(v,4)),.6,.45,metal)
        band(24,26,3.8,3.3,gold)
    band(end-6,end-1,3,3,body)
    band(end-2,end-1,3.1,3.1,glow)
    band(end-1,end,3.2,3,metal)
    band(end,end+.1,2,2,ink)
    box(end-4,0,z+3.5,1,1,2,metal)
    s.save('Vesper' if long else 'Argent')


def flash(long):
    s=Shape()
    glow=ember if long else ice
    for i in range(9):
        v=radial(i*tau/9)
        length=(14 if long else 9)+(i%4)*3
        s.rod((1,0,0),add((length,0,0),scale(v,3+2*(i%3))),1.4,0,glow,4)
        s.rod(add((length+1,0,0),scale(v,8)),add((length+4,0,0),scale(v,10)),.32,0,sun if long else ice,4)
    s.rod((0,0,0),(5,0,0),1.4,3.2,glow)
    s.rod((3,0,0),(29 if long else 18,0,0),3.3,0,sun if long else ice)
    s.save('VesperFlash' if long else 'ArgentFlash')
    s=Shape()
    s.rod((-34,0,0),(0,0,0),0,.44,glow,5)
    s.rod((-12,0,0),(0,0,0),.3,.51,sun if long else ice,5)
    s.save('VesperTrail' if long else 'ArgentTrail')

if __name__=='__main__':
    keeper()
    gun(True)
    gun(False)
    flash(True)
    flash(False)
