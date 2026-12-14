#!/usr/bin/env python3
"""Extract original BAM group45 ASS1 kind14 for the threshold28 fixture.
Usage: fixture_ass1_threshold_extract.py XISO BAM_XDB OUTPUT_FILE
Offsets follow the existing BAM component extractor and outputs are disposable.
"""
import pathlib,struct,sys

def expand(data):
 i=5;out=bytearray()
 while True:
  c=data[i];i+=1;lit=dist=rep=0
  if c<128:
   v=data[i];i+=1;lit=c&3;dist=((c&96)<<3)+v+1;rep=((c>>2)&7)+3
  elif c<192:
   v,w=data[i:i+2];i+=2;lit=v>>6;dist=((v&63)<<8)+w+1;rep=(c&63)+4
  elif c<224:
   v,w,z=data[i:i+3];i+=3;lit=c&3;dist=((c&16)<<12)+(v<<8)+w+1;rep=((c&12)<<6)+z+5
  else:lit=((c&31)<<2)+4 if c<252 else c&3
  out.extend(data[i:i+lit]);i+=lit
  if c>=252:return out
  for _ in range(rep):out.append(out[-dist])
iso,xdb,dest=map(pathlib.Path,sys.argv[1:]);w=xdb.read_bytes();sections,nodes,groups=struct.unpack_from('<III',w,8)
assert groups>45 and sections>11 and w[0x50+11*0x58:0x50+11*0x58+5]==b'ASS1\0'
assert struct.unpack_from('<i',w,0x50+11*0x58+24)[0]==45
table=((0x50+sections*0x58+15)&~15)+nodes*0x60
records,_,offset=struct.unpack_from('<HHi',w,table+45*0x44);data=bytearray()
with iso.open('rb') as f:
 while True:
  f.seek(1998811136+0x8680+offset);block=f.read(32768);assert block[:4] in (b'CBXS',b'CEND')
  data.extend(expand(block[8:]));offset+=32768
  if block[:4]==b'CEND':break
at=0;found=[]
for record in range(records):
 word,selector=struct.unpack_from('<II',data,at);at+=8;kind,size=word&255,word>>8
 if at+size>len(data):raise ValueError('truncated original BAM record')
 if kind==14 and selector==11 and size:found.append(bytes(data[at:at+size]))
 at+=size
if len(found)!=1:raise ValueError('ASS1 AIPaths record absent or ambiguous')
dest.parent.mkdir(parents=True,exist_ok=True);dest.write_bytes(found[0])
