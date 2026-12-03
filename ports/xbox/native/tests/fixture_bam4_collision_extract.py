#!/usr/bin/env python3
"""Extract unchanged BAM category-4 object/property resources for collision Sound.

Usage: fixture_bam4_collision_extract.py XISO BAM_XDB OUTPUT_DIRECTORY
The caller supplies the existing original inputs; output is disposable work.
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



iso, xdb, dest = map(pathlib.Path, sys.argv[1:])
wire = xdb.read_bytes()
u32 = lambda data, at: struct.unpack_from('<I', data, at)[0]
sections, nodes, group_count = struct.unpack_from('<III', wire, 8)
table = ((0x50 + sections * 0x58 + 15) & ~15) + nodes * 0x60
groups = [struct.unpack_from('<HHi', wire, table + i * 0x44) for i in range(group_count)]
resources = {}
with iso.open('rb') as stream:
    for group_index, (records, _, offset) in enumerate(groups):
        if offset < 0 or not records:
            continue
        data = bytearray()
        while True:
            stream.seek(1998811136 + 0x8680 + offset)
            block = stream.read(32768)
            if block[:4] not in (b'CBXS', b'CEND'):
                raise ValueError('unexpected BAM segment')
            data.extend(expand(block[8:]))
            offset += 32768
            if block[:4] == b'CEND':
                break
        cursor = 0
        for _ in range(records):
            word, selector = struct.unpack_from('<II', data, cursor)
            cursor += 8
            kind, size = word & 255, word >> 8
            body = bytes(data[cursor:cursor + size])
            cursor += size
            if len(body) != size:
                raise ValueError('truncated BAM record')
            if kind in (0, 2, 3, 8, 12, 13, 16) and (kind != 13 or group_index == 8):
                resources.setdefault((kind, selector), body)

category=4
metadata=resources[(16,category)]
index=95
selector=(index<<8)|category
object_data=resources[(3,selector)]
node_index=struct.unpack_from('<H',metadata,u32(metadata,0x48)+index*2)[0]
node=u32(metadata,0x40)+u32(metadata,u32(metadata,0x50)+node_index*4)
if u32(metadata,node)!=1 or u32(metadata,node+12)!=0xe04:
    raise ValueError('authored target material changed')
model_selector=u32(object_data,0x80)
if model_selector!=0x1a04: raise ValueError('authored target model changed')
model=resources[(2,model_selector)]
part_table=u32(model,16)
objects=u32(metadata,0x44);paths=u32(metadata,0x54)
needed={(16,4),(13,4)}
needed.update((3,(i<<8)|category) for i in range(objects))
needed.update((8,(i<<8)|category) for i in range(paths))
models={u32(resources[key],0x80) for key in needed if key[0]==3}
needed.update((2,key) for key in models)
for key in models:
    model=resources[(2,key)];table=u32(model,16)
    needed.update((0,u32(model,table+4+i*4)) for i in range(u32(model,table)))
node_base,node_table=u32(metadata,0x40),u32(metadata,0x50)
for i in range(u32(metadata,0x4c)):
    node=node_base+u32(metadata,node_table+i*4)
    if u32(metadata,node) in (1,3):
        key=u32(metadata,node+12)
        if key!=0xffffffff: needed.add((12,key))
if any(key not in resources for key in needed): raise ValueError('unresolved authored category-4 dependency')
prop=resources[(13,4)];count=u32(prop,12)
rows=[16+i*24 for i in range(count)]
row=next((at for at in rows if u32(prop,at+12)==selector),None)
if row is None: raise ValueError('authored target property is absent')
offset=u32(prop,row+16)
if u32(prop,offset)<1 or u32(prop,offset+8)!=10: raise ValueError('authored target event changed')
dest.mkdir(parents=True,exist_ok=True)
for kind,key in needed: (dest/f'{kind}-{key:08x}.bin').write_bytes(resources[(kind,key)])
