from pathlib import Path
import subprocess,struct,hashlib
for lang in ['zh-CN','en']:
 zh=lang=='zh-CN'
 b=Path('build')/lang
 for lite in (False,True):
    stem='lite' if lite else 'mark'
    name='SwitchSD-Mark-Lite' if lite else 'SwitchSD-Mark'
    p=(b/(name+'.nro')).read_bytes()
    size=struct.unpack_from('<I',p,24)[0]
    assert p[16:20]==b'NRO0' and p[size:size+4]==b'ASET'
    for i,asset in enumerate(['icon.jpg',str(b)+'/'+stem+'.nacp']):
        offset,length=struct.unpack_from('<QQ',p,size+8+16*i)
        payload=p[size+offset:size+offset+length]
        assert payload==Path(asset).read_bytes()
        if i:assert length==16384 and payload.startswith((name.replace('-',' ')+f' ({lang})').encode()+b'\0') and b'1.4.1\0' in payload
        else:assert payload.startswith(b'\xff\xd8') and payload.endswith(b'\xff\xd9')
    symbols=subprocess.check_output(['aarch64-none-elf-nm',str(b)+'/'+stem+'.elf'],text=True)
    def address(symbol):
        return int(next(line.split()[0] for line in symbols.splitlines() if line.endswith(' '+symbol)),16)
    assert struct.unpack_from('<I',p,address('__nx_fs_num_sessions'))[0]==3
    for symbol in ['fsFileRead','fsFileWrite','fsFileFlush','fsFsDeleteFile','fsFileOperateRange','worker','coordinator','fsOpenBisFileSystem','splGetConfig','fsOpenSdCardFileSystem']:
        assert 0<address(symbol)<size
    assert 'plGetSharedFontByType' not in symbols and 'stbtt_' not in symbols
    assert (b'SIL OPEN FONT LICENSE' in p[:size])==(not lite or zh)
    assert b'/screenshots' in p[:size] and b'.png' in p[:size]
    assert b'/S166.INI' in p[:size] and b'history-v1.bin' in p[:size]
    assert 0<address('hidGetTouchScreenStates')<size
    if zh:
        assert b'01 DISPLAY OK' not in p[:size]
        if not lite:
            for key in ['确认写入机身','机身 eMMC','01 显示正常','文件大小','队列','测试模式','IOPS','仅读取','测速历史']:
                assert key.encode() in p[:size],key
        else:
            assert 'hanTiles' in symbols and b'D-pad Move' not in p[:size]
    else:
        assert b'01 DISPLAY OK' in p[:size]
        for key in (['READ MB/s','D-pad Move'] if lite else ['Write to eMMC USER?','File size','Queue','IOPS','Read only','History']):
            assert key.encode() in p[:size],key
    for k in (b'/SDM%016llX.tmp',b'/SSBM%016llX.tmp',b'history-emmc-v1.bin',b'eMMC',b'emuMMC'):
        assert k in p[:size],k
    assert 'fsOpenBisStorage' not in symbols and 'fsStorageWrite' not in symbols
    for key in [b'BoostGuard',b'.kipm',b'/S166.REQ',b'/BOOST.INI',b'/DDRMON.INI',b'/SD64.INI']:
        assert key not in p[:size]
    print('PASS NRO, NACP, icon, labels, FS pool and benchmark operations')
    print(hashlib.sha256(p).hexdigest(),len(p))
