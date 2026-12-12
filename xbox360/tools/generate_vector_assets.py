#!/usr/bin/env python3
"""Generate original Vib-Ribbon-inspired PS1 TMD/ANM wireframe prototypes.
Not extracted from the commercial game; geometry is hand-authored from public references.
"""
import argparse, math, os, struct

def O(name, p, e): return (name,p,e)
def rabbit():
 return [
 O("ears",[(-12,-2,0),(-22,-42,0),(-18,-62,0),(-7,-44,0),(8,-2,0),(20,-43,0),(27,-61,0),(16,-45,0)],[(0,1),(1,2),(2,3),(3,0),(4,5),(5,6),(6,7),(7,4)]),
 O("head",[(-18,-8,0),(-15,-25,0),(-4,-34,0),(12,-31,0),(22,-18,0),(18,-4,0),(2,3,0),(-13,1,0)],[(0,1),(1,2),(2,3),(3,4),(4,5),(5,6),(6,7),(7,0),(0,4)]),
 O("eyes",[(-12,-19,2),(-8,-22,2),(10,-20,2),(14,-17,2)],[(0,1),(2,3)]),
 O("torso",[(-7,0,0),(-13,13,0),(-8,31,0),(5,38,0),(14,20,0),(7,4,0)],[(0,1),(1,2),(2,3),(3,4),(4,5),(5,0),(0,4)]),
 O("arms",[(-5,7,0),(-22,14,0),(-35,10,0),(5,8,0),(21,13,0),(34,6,0)],[(0,1),(1,2),(3,4),(4,5)]),
 O("legs",[(-7,30,0),(-18,47,0),(-30,48,0),(6,31,0),(18,47,0),(30,44,0)],[(0,1),(1,2),(3,4),(4,5)]),
 O("feet",[(-30,48,0),(-38,47,0),(-30,44,0),(30,44,0),(39,42,0),(30,40,0)],[(0,1),(1,2),(3,4),(4,5)])]
def frog():
 return [
 O("head",[(-25,0,0),(-22,-19,0),(-9,-27,0),(10,-27,0),(24,-17,0),(27,0,0),(15,9,0),(-14,9,0)],[(0,1),(1,2),(2,3),(3,4),(4,5),(5,6),(6,7),(7,0)]),
 O("eyes",[(-20,-17,2),(-18,-29,2),(-7,-17,2),(-5,-29,2),(9,-17,2),(11,-29,2),(22,-17,2),(24,-29,2)],[(0,1),(2,3),(4,5),(6,7)]),
 O("body",[(-13,8,0),(-22,22,0),(-15,39,0),(14,39,0),(23,22,0),(13,8,0)],[(0,1),(1,2),(2,3),(3,4),(4,5),(5,0)]),
 O("limbs",[(-15,20,0),(-32,29,0),(-38,40,0),(15,20,0),(32,29,0),(38,40,0),(-10,36,0),(-22,49,0),(-34,48,0),(10,36,0),(22,49,0),(34,48,0)],[(0,1),(1,2),(3,4),(4,5),(6,7),(7,8),(9,10),(10,11)])]
def worm():
 return [O("body",[(-42,5,0),(-31,-4,0),(-19,2,0),(-7,-5,0),(6,1,0),(18,-5,0),(31,1,0),(42,-4,0)],[(i,i+1) for i in range(7)]),O("face",[(27,-4,2),(32,-9,2),(36,-4,2),(39,-1,2)],[(0,1),(2,3)])]
def super_form():
 m=rabbit()
 m += [O("crown",[(-16,-30,0),(-12,-46,0),(-4,-35,0),(2,-52,0),(9,-35,0),(17,-46,0),(18,-29,0)],[(0,1),(1,2),(2,3),(3,4),(4,5),(5,6)]),
 O("wings",[(-10,8,0),(-33,-1,0),(-25,18,0),(10,8,0),(33,-1,0),(25,18,0)],[(0,1),(1,2),(2,0),(3,4),(4,5),(5,3)])]
 return m
MODELS={"rabbit":rabbit(),"frog":frog(),"worm":worm(),"super":super_form()}
def pad4(b): return b+b"\0"*((-len(b))&3)
def write_tmd(path, objects):
 table_size=28*len(objects); payload=bytearray(); entries=[]
 for name,verts,edges in objects:
  payload=bytearray(pad4(payload)); prim=len(payload)
  for a,b in edges:
   if max(a,b)>=len(verts): raise ValueError("bad edge index")
   # TMD flat line primitive (LINE_F2): packet header, RGB, two vertex indices.
   payload += struct.pack("<BBBBBBBBHH",3,1,0,0x40,245,245,235,0,a,b)
  payload=bytearray(pad4(payload)); vert=len(payload)
  for x,y,z in verts: payload += struct.pack("<hhhh",x,y,z,0)
  entries.append((prim,len(edges),vert,len(verts)))
 table=bytearray()
 for prim,np,vert,nv in entries:
  # TMD pointers are relative to the byte immediately after the 12-byte header.
  table += struct.pack("<IIIIIII",table_size+vert,nv,0,0,table_size+prim,np,0)
 with open(path,"wb") as f:
  f.write(struct.pack("<III",0x41,0,len(objects))); f.write(table); f.write(payload)
def write_anm(path,nobj,frames=16):
 # Community importer layout: 4-byte prefix, frame count, halfword offsets,
 # then records [object index, flags, rotation[3], scale[3], position[3]].
 table_bytes=2+2*(frames+1); cursor=4+table_bytes; blobs=[]; offsets=[]
 for fr in range(frames):
  blob=bytearray()
  phase=2*math.pi*fr/frames
  for oi in range(nobj):
   rot=int(math.sin(phase+oi*.7)*90) if oi in (0,4,5,6) else 0
   px=int(math.sin(phase+oi*.7)*5) if oi in (4,5,6) else 0
   py=int(math.sin(phase)*14) if oi==0 else 0
   blob += struct.pack("<BBhhhHHHhhh",oi,7,rot,0,0,4096,4096,4096,px,py,0)
  if cursor&1: cursor+=1
  offsets.append(cursor//2); blobs.append(bytes(blob)); cursor+=len(blob)
 offsets.append((cursor+1)//2)
 with open(path,"wb") as f:
  f.write(b"ANM\0"); f.write(struct.pack("<H",frames)); f.write(struct.pack("<"+"H"*(frames+1),*offsets))
  for b in blobs:
   if f.tell()&1:f.write(b"\0")
   f.write(b)
def main():
 ap=argparse.ArgumentParser(); ap.add_argument("--out",default="xbox360/assets/generated"); a=ap.parse_args()
 os.makedirs(a.out,exist_ok=True)
 for n,m in MODELS.items():
  write_tmd(os.path.join(a.out,n+".tmd"),m); write_anm(os.path.join(a.out,n+".anm"),len(m))
 print("Generated 4 TMD models and 4 ANM clips:",a.out)
if __name__=="__main__": main()
