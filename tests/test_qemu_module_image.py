import binascii
import struct
import unittest
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from qemu_module_image import TARGET,convert


def module():
    header=struct.pack('<4s15I',b'Z62M',1,TARGET,72,4,4,0,1,0,*([0]*7))
    data=bytearray(header+bytes(4)+bytes(4))
    struct.pack_into('<I',data,32,binascii.crc32(data)&0xffffffff)
    return data


class QemuModuleImageTests(unittest.TestCase):
    def test_relocates_pointer_and_entry(self):
        image,entry=convert(module(),0xd1000000)
        self.assertEqual(entry,0xd1000001)
        self.assertEqual(image,struct.pack('<2I',0xd1000000,0))

    def test_rejects_crc_mismatch(self):
        data=module()
        data[64]=1
        with self.assertRaisesRegex(ValueError,'CRC'):
            convert(data,0xd1000000)

    def test_rejects_relocation_outside_memory(self):
        data=module()
        struct.pack_into('<I',data,64,8)
        struct.pack_into('<I',data,32,0)
        struct.pack_into('<I',data,32,binascii.crc32(data)&0xffffffff)
        with self.assertRaisesRegex(ValueError,'outside module'):
            convert(data,0xd1000000)


if __name__=='__main__':
    unittest.main()
