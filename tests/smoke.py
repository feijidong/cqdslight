"""Check packaged cqdslight on Windows. Only Python's standard library is needed."""
from pathlib import Path
import hashlib
import struct
import subprocess
import sys
import tempfile
import zlib

exe = Path(sys.argv[1]).resolve()
cases = Path(__file__).resolve().parent / 'fixtures'
for name in ['libheif.dll', 'libde265.dll', 'Licenses/NOTICE.txt', 'Usage.txt']:
    assert (exe.parent / name).is_file(), name


def run(*args, fail=False):
    result = subprocess.run([exe, *args], timeout=60)
    if fail:
        assert result.returncode in (1, 2, 3), result
    else:
        result.check_returncode()


def check_png(file, dims):
    data = file.read_bytes()
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    assert struct.unpack_from('>II', data, 16) == dims
    assert data[24:26] == bytes((8, 6))
    pos = 8
    compressed = bytearray()
    tags = []
    while pos + 12 <= len(data):
        length, tag = struct.unpack_from('>I4s', data, pos)
        tags.append(tag)
        raw = data[pos + 8:pos + 8 + length]
        assert zlib.crc32(tag + raw) == struct.unpack_from('>I', data, pos + 8 + length)[0]
        if tag == b'IDAT':
            compressed.extend(raw)
        pos += length + 12
    assert b'sRGB' in tags and b'IEND' in tags
    raw = zlib.decompress(compressed)
    assert len(raw) == dims[1] * (1 + 4 * dims[0])
    return raw[4]  # First pixel's alpha, independent of filter type on row 0.


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp) / '照片 副本'
    root.mkdir()
    for photo in cases.iterdir():
        if photo.name.startswith('.'):
            continue
        result = root / (photo.name + '.png')
        run('--convert', photo, result, 'A')
        dims = {'rotated.jpg': (240, 360), 'alpha.png': (440, 320)}.get(photo.name, (360, 240))
        assert check_png(result, dims) == (0 if photo.name == 'alpha.png' else 255)
        print(photo.name, 'passed')
    hashes = set()
    for preset in 'ABCD':
        jpg = root / (preset + '.jpg')
        run('--convert', cases / 'gain.jpg', jpg, preset)
        blob = jpg.read_bytes()
        assert blob[:2] == b'\xff\xd8' and b'ICC_PROFILE' in blob and blob[-2:] == b'\xff\xd9'
        hashes.add(hashlib.sha256(blob).hexdigest())
    assert len(hashes) == 4
    run('--convert', cases / 'gain.jpg', jpg, 'A', fail=True)
    assert jpg.read_bytes() == blob
    chart = root / '对照图.jpg'
    run('--chart', cases / 'normal.heic', chart)
    assert chart.stat().st_size > 10000
    bad = root / 'bad.jpg'
    bad.write_bytes(b'not a photograph')
    run('--convert', bad, root / 'broken.png', fail=True)
    assert not (root / 'broken.png').exists()
    print('Presets, chart, collision and invalid-file checks passed')
