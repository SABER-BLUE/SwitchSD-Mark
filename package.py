from pathlib import Path
from hashlib import sha256
from zipfile import ZipFile, ZIP_DEFLATED
import re,struct

release=Path('release')
release.mkdir(exist_ok=True)
archives=[]
def pack(stem,files):
    path=release/(stem+'.zip')
    with ZipFile(path,'w',ZIP_DEFLATED,compresslevel=9) as z:
        for dest,src in sorted(files.items()):
            z.write(src,dest)
    with ZipFile(path) as z:
        assert not z.testzip() and set(z.namelist())==set(files)
        for dest,src in files.items():
            assert z.read(dest)==src.read_bytes()
    archives.append(path)
    print('PASS',path.name)

def verify(path,title,version):
    data=path.read_bytes()
    end=struct.unpack_from('<I',data,24)[0]
    assert data[16:20]==b'NRO0' and data[end:end+4]==b'ASET'
    off,size=struct.unpack_from('<QQ',data,end+24)
    nacp=data[end+off:end+off+size]
    assert size==len(nacp)==16384
    assert nacp.startswith(title.encode()+b'\0') and nacp[0x3060:].startswith(version.encode()+b'\0')
    assert b'BoostGuard' not in data
    return data[:end]

mark=Path('mark')
chars=sorted(set(c for c in (mark/'lite_utf8.h').read_text(encoding='utf8') if ord(c)>127))
assert len(chars)<=128
for lang in ('zh-CN','en'):
    zh=lang=='zh-CN'
    suffix=' ('+lang+')'
    doc='README.md' if zh else 'README-en.md'
    tool={'Mark.md':mark/doc,'OFL.txt':mark/'OFL.txt'}
    for lite in [False,True]:
        name='SwitchSD-Mark'+('-Lite' if lite else '')
        nro=mark/'build'/lang/(name+'.nro')
        data=verify(nro,name.replace('-',' ')+suffix,'1.4.1')
        assert b'/screenshots' in data and b'.png' in data
        assert b'/S166.INI' in data and b'history-v1.bin' in data and b'/S166.REQ' not in data
        assert b'history-emmc-v1.bin' in data and b'/SSBM%016llX.tmp' in data
        if zh and lite:
            for label in ['测速历史','仅读取仍需写入一次临时文件','取消全选','显示正常']:
                assert bytes(128+chars.index(c) for c in label) in data,label
        tool[f'switch/{name}/{name}.nro']=nro
    pack('SwitchSD-Mark-1.4.1-'+lang,tool)
source={k:Path(k) for k in ['README.md','language.h','package.py']}
for root in [mark]:
    for p in root.rglob('*'):
        if p.is_file() and 'build' not in p.parts and '__pycache__' not in p.parts:
            source[p.as_posix()]=p
pack('SwitchSD-Mark-1.4.1-Source',source)
(release/'SHA256SUMS').write_bytes(''.join(sha256(p.read_bytes()).hexdigest()+'  '+p.name+'\n' for p in archives).encode())
