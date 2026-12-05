"""Extract the dressed character's head from the MakeHuman hm08 CC0 base."""
import math
import struct
import sys
from pathlib import Path

positions, polys, group = [], [], ""
for line in Path(sys.argv[1]).read_text().splitlines():
    fields = line.split()
    if not fields:
        continue
    if fields[0] == "g":
        group = fields[1]
    elif fields[0] == "v":
        positions.append(tuple(map(float, fields[1:4])))
    elif fields[0] == "f" and group == "body":
        face = [int(token.split("/")[0])-1 for token in fields[1:]]
        if min(positions[i][1] for i in face) > 5.73:
            polys.extend((face[0], face[j], face[j+1]) for j in range(1, len(face)-1))

normals = [[0., 0., 0.] for _ in positions]
for tri in polys:
    a,b,c = (positions[i] for i in tri)
    u,v = ([q-p for p,q in zip(a,end)] for end in (b,c))
    n = [u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]]
    for i in tri:
        for k in range(3):
            normals[i][k] += n[k]
with open(sys.argv[2], "wb") as f:
    for tri in polys:
        for i in tri:
            x,y,z = positions[i]
            norm=math.hypot(*normals[i]) or 1
            n=[q/norm for q in normals[i]]
            # Spatial colour masks follow the actual cheekbones, lips, jaw and hairline.
            cheek=math.exp(-((abs(x)-.40)/.27)**2-((y-7.04)/.30)**2)*min(1,max(0,z))
            lip=math.exp(-(x/.24)**4-((y-6.72)/.095)**2)*min(1,max(0,z))
            beard=max(0,min(1,(6.92-y)*4))*max(0,min(1,(z-.36)*2))
            brow=math.exp(-((abs(x)-.32)/.23)**4-((y-7.46+.07*abs(x))/.065)**2)*min(1,max(0,z))
            hairline=7.03+.79*max(-.8,min(1,z))+.09*math.sin(x*5)
            hair=max(0,min(1,(y-hairline)*19))
            grain=.5+.5*math.sin(x*116+y*45+z*27)
            color=[.50+.06*cheek-.12*lip,.28-.045*cheek-.11*lip,.185-.02*cheek-.050*lip]
            shade=1-.21*beard-.70*brow
            color=[c*shade*(1-hair)+(.036+.020*grain)*hair for c in color]
            f.write(struct.pack("<9f",x*.103,(y-7.09)*.103,(z-.19)*.103,*n,*color))
print(f"Baked {len(polys)} head triangles.")
