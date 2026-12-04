#!/usr/bin/env python3
"""Relocate a Z62APP module for the qemu-expeed RAM loader."""
import argparse
import binascii
import hashlib
import json
import struct
from pathlib import Path

TARGET = 0x01700062


def convert(data, load_address):
    if len(data)<64 or data[:4]!=b'Z62M':
        raise ValueError('Not a Z62APP module')
    header=struct.unpack_from('<4s15I',data)
    _,version,target,file_size,image_size,bss_size,entry,relocations=header[:8]
    if version!=1 or target!=TARGET or file_size!=len(data):
        raise ValueError('Wrong module version, target or size')
    if not 0<image_size<=file_size-64 or image_size%4 or entry>=image_size:
        raise ValueError('Invalid module image layout')
    if relocations>(len(data)-64-image_size)//4:
        raise ValueError('Relocation table exceeds module')
    expected=bytearray(data)
    expected[32:36]=bytes(4)
    if binascii.crc32(expected)&0xffffffff!=header[8]:
        raise ValueError('Module CRC mismatch')
    image=bytearray(data[64:64+image_size])+bytearray(bss_size)
    for index in range(relocations):
        offset=struct.unpack_from('<I',data,64+image_size+4*index)[0]
        if offset%4 or offset+4>image_size:
            raise ValueError('Invalid relocation offset')
        value=struct.unpack_from('<I',image,offset)[0]
        if value>=image_size+bss_size:
            raise ValueError('Relocation outside module memory')
        struct.pack_into('<I',image,offset,load_address+value)
    return bytes(image),load_address+entry+1


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('module',type=Path)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--load-address',type=lambda value:int(value,0),default=0xd1000000)
    parser.add_argument('--api-address',type=lambda value:int(value,0),default=0xd0000f00)
    args=parser.parse_args()
    data=args.module.read_bytes()
    image,entry=convert(data,args.load_address)
    args.output.mkdir(parents=True,exist_ok=False)
    (args.output/'module.ram').write_bytes(image)
    (args.output/'api.ram').write_bytes(struct.pack('<3I',1,12,TARGET))
    manifest={'source':str(args.module),'source_sha256':hashlib.sha256(data).hexdigest(),
              'load_address':args.load_address,'api_address':args.api_address,
              'entry':entry,'memory_bytes':len(image),
              'load_before':[f'{args.load_address:#x}:{args.output / "module.ram"}',
                             f'{args.api_address:#x}:{args.output / "api.ram"}'],
              'late_call':f'{entry:#x},{args.api_address:#x}'}
    (args.output/'loader.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(json.dumps(manifest,indent=2))


if __name__=='__main__':
    main()
