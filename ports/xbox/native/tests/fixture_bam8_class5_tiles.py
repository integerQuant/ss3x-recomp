#!/usr/bin/env python3
"""Extract original BAM8 tiles, visibility records and draw textures from their real groups.

Usage: fixture_bam8_class5_tiles.py XISO BAM_XDB EXISTING_BAM8_DIRECTORY
Writes only derived fixture records to the supplied work directory.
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
if not dest.is_dir(): raise ValueError('existing BAM8 extraction directory required')
wire=xdb.read_bytes();sections,nodes,groups=struct.unpack_from('<III',wire,8)
if groups<=33: raise ValueError('missing original group 33')
table=((0x50+sections*0x58+15)&~15)+nodes*0x60
needed={33:{(14,8),(20,8),(20,0x108),(7,8),(26,8),(23,0x108),(23,0x308),(24,0x208),(23,8),(24,8)},9:{(9,0xa5ff),(9,0xa6ff)},25:{(9,0x19ff),(9,0x45ff),(9,0x36ff)}}
needed[33].update((kind,(i<<8)|8) for kind in (4,5) for i in range(7))
# Manager actor qualification consumes the section's original CPU geometry
# backing, including models outside the older single-model component.
for kind in (23,24):
 count=struct.unpack_from('<h',wire,0x50+8*0x58+0x20+kind*2)[0]
 if count<0: raise ValueError('negative BAM8 tile capacity')
 needed[33].update((kind,(i<<8)|8) for i in range(count))
found={}
with iso.open('rb') as stream:
 for group, wanted in needed.items():
  records,_,offset=struct.unpack_from('<HHi',wire,table+group*0x44)
  if offset<0 or not records: raise ValueError(f'missing original group {group} data')
  archive=bytearray()
  while True:
   stream.seek(1998811136+0x8680+offset);block=stream.read(32768);offset+=32768
   if block[:4] not in (b'CBXS',b'CEND'): raise ValueError('unexpected BAM segment')
   archive.extend(expand(block[8:]))
   if block[:4]==b'CEND': break
  cursor=0
  for _ in range(records):
   word,selector=struct.unpack_from('<II',archive,cursor);cursor+=8
   kind,size=word&255,word>>8;body=bytes(archive[cursor:cursor+size]);cursor+=size
   if len(body)!=size: raise ValueError('truncated BAM record')
   if (kind,selector) in wanted: found[(kind,selector)]=body
if set(found)!=set().union(*needed.values()) or struct.unpack_from('<I',found[(23,0x108)],12)[0]!=8:
 raise ValueError('original BAM8 tile or texture dependencies changed')
for (kind,selector),body in found.items(): (dest/f'{kind}-{selector:08x}.bin').write_bytes(body)
