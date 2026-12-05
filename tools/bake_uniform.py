"""Bind the MakeHuman CC0 garment helper to the game's animated skeleton."""
import math
import struct
import sys
from pathlib import Path
from collections import defaultdict

vertices, faces, groups = [], [], defaultdict(set)
group = ""
for line in Path(sys.argv[1]).read_text().splitlines():
    part = line.split()
    if not part:
        continue
    if part[0] == "v":
        vertices.append(tuple(map(float, part[1:4])))
    if part[0] == "g":
        group = part[1]
    if part[0] == "f":
        ids = [int(s.split("/")[0])-1 for s in part[1:]]
        groups[group].update(ids)
        if group == "helper-tights":
            faces.extend((ids[0], ids[i], ids[i+1]) for i in range(1, len(ids)-1))

def sub(a, b):
    return tuple(x-y for x,y in zip(a,b))
def dot(a, b):
    return sum(x*y for x,y in zip(a,b))
def cross(a,b):
    return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def center(name):
    pts=[vertices[i] for i in groups["joint-"+name]]
    return tuple(sum(a)/len(a) for a in zip(*pts))
pelvis=center("pelvis")
bones=[(pelvis,(0,5.64,.12))]
for s in ("r-","l-"):
    shoulder,elbow,hand,thigh,knee,ankle = [center(s+k) for k in ("shoulder","elbow","hand","upper-leg","knee","ankle")]
    bones.extend(((shoulder,elbow),(elbow,hand),(thigh,knee),(knee,ankle)))
def distance(point, bone):
    a,b=bone
    d=sub(b,a)
    t=max(0,min(1,dot(sub(point,a),d)/dot(d,d)))
    return math.dist(point,tuple(x+t*y for x,y in zip(a,d)))
scale=.103
normals=defaultdict(lambda:[0.,0.,0.])
selected=[]
for face in faces:
    xyz=[vertices[i] for i in face]
    x,y,z=[sum(a)/3 for a in zip(*xyz)]
    # Open the collar, cuffs and ankles. Head, hands and shoes attach at these joins.
    if y>5.73 or y<-7.36 or (abs(x)>3.75 and y>0):
        continue
    selected.append(face)
    n=cross(sub(xyz[1],xyz[0]),sub(xyz[2],xyz[0]))
    for i in face:
        for j in range(3):
            normals[i][j]+=n[j]
indices=sorted(normals)
lookup={idx:n for n,idx in enumerate(indices)}
with open(sys.argv[2],"wb") as out:
    out.write(struct.pack("<II",len(indices),3*len(selected)))
    for a,b in bones:
        out.write(struct.pack("<6f",*(v*scale for v in (*a,*b))))
    for idx in indices:
        point=vertices[idx]; x,y,z=point
        side=1 if x<0 else 5
        if y<.2:
            options=[0,side+2,side+3]
        elif y<1.7 and abs(x)<2.3:
            options=[0,side+2]
        elif abs(x)>1.16 and y>1.2:
            options=[0,side,side+1]
        else:
            options=[0]
        def score(i):
            if i:
                return distance(point,bones[i])
            return math.hypot(max(0,abs(x)-1.25), max(0,.68-y,y-5.29),z*.30)
        options.sort(key=score)
        first,second=options[0],options[min(1,len(options)-1)]
        blend=max(0.,min(.5,.5-(score(second)-score(first))/.95)) if first!=second else 0.
        n=normals[idx]; norm=math.hypot(*n) or 1
        n=[v/norm for v in n]
        trousers=y<1.02 and not(abs(x)>2 and y>0)
        # A loose shell and shallow woven folds give each garment its own silhouette.
        fold=(.5+.5*math.sin(14*y+2.7*x+1.8*z))**4
        ease=(.042 if trousers else .062)+.044*fold
        pos=tuple(a*scale+b*ease*scale for a,b in zip(point,n))
        tone=1.-.07*fold
        out.write(struct.pack("<9fII",*pos,*n,blend,float(trousers),tone,first,second))
    for face in selected:
        out.write(struct.pack("<III",*(lookup[i] for i in face)))
print(f"Bound {len(indices)} garment vertices and {len(selected)} triangles.")
