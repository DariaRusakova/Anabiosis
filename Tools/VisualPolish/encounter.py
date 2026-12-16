"""Generate the faceted swept crest for Anabiosis with standard Python 3."""
import math
from math import sin, tau
from pathlib import Path

out = Path(__file__).resolve().parents[2] / 'Saved' / 'Encounter'
out.mkdir(exist_ok=True)

# OBJ is Y-up. Six swept, tapered prongs share a single draw call.
verts,faces=[],[]
for side in [-1,1]:
    for j in range(3):
        start=len(verts)+1
        for k in range(7):
            u=k/6
            r=(6-j*.7)*(1-u)**1.2+.12
            for f in range(6):
                a=tau*f/6
                x=side*(5+6*j+(21+7*j)*u-13*u*u)+r*math.cos(a)
                z=-4-j*3+(54-9*j)*u-9*sin(math.pi*u)
                back=3+36*u**1.4+3*j+r*sin(a)
                verts.append(f'v {x:.4f} {z:.4f} {back:.4f}')
                if k:
                    b=start+(k-1)*6
                    p,q=b+f,b+(f+1)%6
                    faces.extend([f'f {p} {p+6} {q}',f'f {q} {p+6} {q+6}'])
(out/'SM_CinderCrest.obj').write_text('\n'.join(verts+faces)+'\n')
