# Mark only the synthetic .pntshr section shared, using the public PE layout.
import pathlib
import struct
import sys

path = pathlib.Path(sys.argv[1])
data = bytearray(path.read_bytes())
pe = struct.unpack_from("<I", data, 0x3C)[0]
assert data[pe:pe+4] == b"PE\0\0"
assert struct.unpack_from("<H", data, pe+4)[0] == 0x14C
count = struct.unpack_from("<H", data, pe+6)[0]
size = struct.unpack_from("<H", data, pe+20)[0]
offset = pe + 24 + size
names = set()
for i in range(count):
    s = offset + i*40
    name = bytes(data[s:s+8]).rstrip(b"\0")
    flags = struct.unpack_from("<I", data, s+36)[0]
    if name in (b".pntrw", b".pntshr", b".pntro"):
        names.add(name)
        print(name.decode(), hex(flags))
        if name == b".pntshr":
            assert flags & 0x80000000 and not flags & 0x20000000
            struct.pack_into("<I", data, s+36, flags | 0x10000000)
assert names == {b".pntrw", b".pntshr", b".pntro"}, names
path.write_bytes(data)
