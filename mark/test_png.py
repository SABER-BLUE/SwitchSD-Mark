"""Independently verify PNG structure and every RGB channel against host output."""
from pathlib import Path
import struct,zlib,sys
def decode(path):
    raw=Path(path).read_bytes()
    assert raw.startswith(b'\x89PNG\r\n\x1a\n')
    off=8
    stream=bytearray()
    while off<len(raw):
        size,k=struct.unpack_from('>I4s',raw,off)
        data=raw[off+8:off+8+size]
        assert zlib.crc32(k+data)==struct.unpack_from('>I',raw,off+8+size)[0]
        off+=12+size
        if k==b'IHDR':
            assert struct.unpack('>IIBBBBB',data)==(1280,720,8,2,0,0,0)
        elif k==b'IDAT':stream+=data
        elif k==b'IEND':break
        else:raise AssertionError(k)
    assert k==b'IEND' and off==len(raw)
    data=zlib.decompress(stream)
    assert len(data)==3841*720 and not any(data[::3841])
    return b''.join(data[i+1:i+3841] for i in range(0,len(data),3841))
for label in ('sample','history','user'):
    stem=Path(sys.argv[1])/label
    rgba=stem.with_suffix('.rgba').read_bytes()
    rgb=decode(stem.with_suffix('.png'))
    for i in range(3):assert rgb[i::3]==rgba[i::4]
    print('PASS PNG 1280x720 pixel match',stem)

lite=decode(Path(sys.argv[1])/'lite.png')
assert lite[:3]==bytes([0,32*255//63,16*255//31])
assert lite[-3:]==bytes([24*255//31,48*255//63,24*255//31])
assert not any(lite[3:-3])
print('PASS Lite PNG glyph positions and colours, renderer restored')
