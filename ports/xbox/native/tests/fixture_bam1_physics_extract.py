#!/usr/bin/env python3
"""Extract the complete unmodified BAM category-1 patch set from group 2.

Usage: fixture_bam1_physics_extract.py XISO BAM_XDB OUTPUT_DIRECTORY
The output is disposable build data, never an input directory.
"""
import pathlib
import struct
import sys

def expand(data):
    i = 5
    out = bytearray()
    while True:
        command = data[i]; i += 1
        literals = distance = repeat = 0
        if command < 128:
            v = data[i]; i += 1
            literals = command & 3; distance = ((command & 96) << 3) + v + 1; repeat = ((command >> 2) & 7) + 3
        elif command < 192:
            v, w = data[i:i+2]; i += 2
            literals = v >> 6; distance = ((v & 63) << 8) + w + 1; repeat = (command & 63) + 4
        elif command < 224:
            v, w, z = data[i:i+3]; i += 3
            literals = command & 3; distance = ((command & 16) << 12) + (v << 8) + w + 1; repeat = ((command & 12) << 6) + z + 5
        else:
            literals = ((command & 31) << 2) + 4 if command < 252 else command & 3
        out.extend(data[i:i+literals]); i += literals
        if command >= 252:
            return out
        for _ in range(repeat):
            out.append(out[-distance])


iso,xdb,dest=map(pathlib.Path,sys.argv[1:])
wire=xdb.read_bytes()
sections,nodes,count=struct.unpack_from('<III',wire,8)
table=((0x50+sections*0x58+15)&~15)+nodes*0x60
if sections<=1 or count<=2:
    raise ValueError('BAM descriptor lacks the required section/group')
expected=struct.unpack_from('<h',wire,0x50+0x58+0x22)[0]
records,_,offset=struct.unpack_from('<HHi',wire,table+2*0x44)
if expected!=291 or offset<0 or not records:
    raise ValueError('unexpected BAM category-1/group-2 descriptor')
data=bytearray()
with iso.open('rb') as f:
    while True:
        f.seek(1998811136+0x8680+offset)
        block=f.read(32768)
        if block[:4] not in (b'CBXS',b'CEND'):
            raise ValueError('unexpected BAM block')
        data.extend(expand(block[8:]))
        offset+=32768
        if block[:4]==b'CEND':
            break
patches={};at=0
for _ in range(records):
    if at+8>len(data): raise ValueError('truncated record header')
    word,selector=struct.unpack_from('<II',data,at);at+=8
    kind,size=word&255,word>>8
    body=bytes(data[at:at+size]);at+=size
    if len(body)!=size: raise ValueError('truncated BAM record')
    if kind==1 and (selector&255)==1:
        if selector in patches or size<0x1ba: raise ValueError('invalid patch record')
        patches[selector]=body
if set(patches)!={(i<<8)|1 for i in range(expected)}:
    raise ValueError('category-1 patch set is incomplete')
dest.mkdir(parents=True,exist_ok=True)
for selector,body in patches.items():
    (dest/f'1-{selector:08x}.bin').write_bytes(body)
print(f'extracted {len(patches)} original BAM category-1 patches')
