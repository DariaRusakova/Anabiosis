from eclipse import *

def archon():
    s=Shape()
    s.gem((4,0,2),(12,13,16),bone,6)
    for d in (-1,1):
        s.rod((14,0,1),(10,11*d,4),2,1,blue)
        s.rod((16,0,1),(12,10*d,4),.85,.4,ice)
        s.rod((1,8*d,3),(-6,22*d,25),4,0,gold,5)
    s.gem((15,0,9),(3,4,9),gold,4)
    s.gem((18,0,10),(1,2,5),ice,4)
    s.save('Archon')
    s=Shape()
    for d in (-1,1):
        for i in range(7):
            root=(-10,d*15,10-i*2)
            tip=(-28,d*(69+6*sin(i*.7)),78-i*14)
            mid=(-22,d*(49+i*2),43-i*9)
            s.rod(root,mid,5,7,bone,5)
            s.rod(mid,tip,7,0,bone if i%2 else gold,5)
            s.rod((0,d*15,10-i*2),tip,1.6,0,ice if i%2 else brass,4)
        s.gem((3,d*22,10),(13,15,12),bone)
        s.rod((18,0,0),(13,d*29,13),2,2,gold)
    s.arc((17,0,0),13,1.7,gold)
    s.gem((17,0,0),(6,8,14),sea,4)
    s.gem((23,0,0),(3,4,10),ice,4)
    s.save('ArchonWings')

def maw():
    s=Shape()
    s.gem((8,0,6),(17,24,16),iron,8)
    for d in (-1,1):
        s.rod((1,d*15,11),(-10,d*26,26),7,4,brass)
        s.rod((-10,d*26,26),(-23,d*23,36),4,0,bone)
        s.rod((17,0,5),(14,d*21,12),4,2,ruby)
        s.rod((23,d*3,6),(18,d*16,10),1.5,1,ember)
        s.rod((14,d*15,0),(23,d*15,-9),5,3,gold)
        s.rod((23,d*15,-9),(25,d*9,-28),3,0,bone)
        for i in range(3):
            s.rod((22,d*(3+i*3),0),(26,d*(3+i*3),-8-i*2),1.7,0,bone,5)
    s.gem((22,0,12),(4,6,10),gold,4)
    s.gem((26,0,12),(2,3,7),ember,4)
    s.save('Maw')
    s=Shape()
    for d in (-1,1):
        for i in range(3):
            s.gem((-11*i,d*19,9),(10,10,16),brass if i==0 else iron)
            s.rod((-11*i,d*18,18),(-15-11*i,d*32,34),5,0,ember if i==0 else ruby,5)
    s.save('Scutes')
archon()
maw()
