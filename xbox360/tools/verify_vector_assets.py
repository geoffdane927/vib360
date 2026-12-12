#!/usr/bin/env python3
"""Structural checks for generated TMD/ANM prototype files."""
import os, struct, sys

def check_tmd(path):
 data=open(path,"rb").read()
 if len(data)<12: raise ValueError(path+": truncated TMD header")
 ident,flags,nobj=struct.unpack_from("<III",data,0)
 if ident!=0x41 or nobj>4096: raise ValueError(path+": invalid TMD header")
 if 12+28*nobj>len(data): raise ValueError(path+": truncated object table")
 for i in range(nobj):
  vt,nv,nt,nn,pt,np,scale=struct.unpack_from("<IIIIIII",data,12+i*28)
  if nv>65535 or np>65535: raise ValueError(path+": implausible geometry count")
  base=12
  if base+vt+nv*8>len(data): raise ValueError(path+": vertex array out of range")
  if base+pt>len(data): raise ValueError(path+": primitive array out of range")
  off=base+pt
  for _ in range(np):
   if off+12>len(data): raise ValueError(path+": truncated line primitive")
   olen,ilen,flag,mode=struct.unpack_from("<BBBB",data,off)
   if mode!=0x40: raise ValueError(path+": unexpected primitive mode")
   a,b=struct.unpack_from("<HH",data,off+8)
   if a>=nv or b>=nv: raise ValueError(path+": vertex index out of range")
   off+=12
 return nobj

def check_anm(path,nobj):
 data=open(path,"rb").read()
 if len(data)<8: raise ValueError(path+": truncated ANM")
 frames=struct.unpack_from("<H",data,4)[0]
 if frames==0: raise ValueError(path+": no frames")
 offsets=struct.unpack_from("<"+"H"*(frames+1),data,6)
 if any(offsets[i]>offsets[i+1] for i in range(frames)): raise ValueError(path+": non-monotonic offsets")
 if offsets[0]*2>len(data) or offsets[-1]*2>len(data): raise ValueError(path+": frame offset out of range")
 for frame in range(frames):
  pos=offsets[frame]*2; end=offsets[frame+1]*2; seen=set()
  while pos<end:
   if pos+20>end: raise ValueError(path+": partial transform record")
   oi,flags=struct.unpack_from("<BB",data,pos)
   if oi>=nobj: raise ValueError(path+": object index out of range")
   if oi in seen: raise ValueError(path+": duplicate object record in frame")
   seen.add(oi)
   # This generated clip writes all 9 transform components per object.
   if flags!=7: raise ValueError(path+": unexpected transform flags")
   pos+=20
  if pos!=end or len(seen)!=nobj: raise ValueError(path+": frame/object count mismatch")
 return frames

def main():
 root=sys.argv[1] if len(sys.argv)>1 else "xbox360/assets/generated"
 for name in ("rabbit","frog","worm","super"):
  n=check_tmd(os.path.join(root,name+".tmd"))
  frames=check_anm(os.path.join(root,name+".anm"),n)
  print(name+":",n,"objects,",frames,"animation frames - OK")
if __name__=="__main__": main()
