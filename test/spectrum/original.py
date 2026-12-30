"""The original in a small 48K Spectrum. DAN_ROM is the ROM of a 48K Spectrum."""
import ctypes as C, os, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
TOP = HERE.parent.parent
BUILD = TOP / 'build' / 'test'
TAPE = TOP / 'original' / 'Disco Dan (Sinclair).tzx'
FIRST, OFFSET, LENGTH = 0xBB80, 3455, 16100
MENU, START, TUNNEL, REACTOR = 0xC559, 0xBC01, 0xD172, 0xBC65
KEYS = {}
for row, names in enumerate(['^ZXCV', 'ASDFG', 'QWERT', '12345', '09876', 'POIUY', '#LKJH', ' $MNB']):
    for bit, k in enumerate(names):             # ^ CAPS SHIFT, # ENTER, $ SYMBOL SHIFT
        KEYS[k] = (row, 1 << bit)
FRAME_T = 69888


def library(name, sources, *flags):
    BUILD.mkdir(parents=True, exist_ok=True)
    lib = BUILD / name
    newest = max(p.stat().st_mtime for p in [*sources, *(TOP / 'src' / 'rules').iterdir()])
    if not lib.exists() or lib.stat().st_mtime < newest:
        subprocess.run(['cc', '-O2', '-w', '-shared', '-fPIC', *flags, '-o', f'{lib}.{os.getpid()}', *(p for p in sources if p.suffix == '.c')], check=True)
        os.replace(f'{lib}.{os.getpid()}', lib)        # another test can run now
    return C.CDLL(str(lib))


class Original:
    def __init__(self):
        r = self.r = library('rig.so', [HERE / 'z80.c', HERE / 'rig.c', HERE / 'z80.h'])
        r.rig_mem.restype = C.POINTER(C.c_ubyte * 65536)
        r.rig_time.restype = C.c_longlong
        r.rig_run.argtypes = [C.c_int, C.c_longlong]
        rom = os.environ.get('DAN_ROM') or sys.exit('DAN_ROM is not set: see test/README.md')
        self.block = TAPE.read_bytes()[OFFSET:OFFSET + LENGTH]
        r.rig_reset(Path(rom).read_bytes())
        self.m = r.rig_mem().contents
        self.keys = (C.c_ubyte * 8).in_dll(r, 'rig_keys')
        self.kempston = C.c_ubyte.in_dll(r, 'rig_kempston')
        r.rig_run(-1, FRAME_T * 120)            # the ROM, to its copyright message
        self.m[FIRST:FIRST + LENGTH] = list(self.block)
        self.m[FIRST + 1:FIRST + 3] = [0x22, 0xCE]      # as the loader does
        self.m[0x5C6B] = 2                      # DF SZ, which it had set to 0
        r.rig_go(FIRST, 0xBB00)

    def press(self, names=''):
        for n in range(8):
            self.keys[n] = 0
        for k in names:
            row, bit = KEYS[k]
            self.keys[row] |= bit

    def run(self, frames, stop=-1):
        return self.r.rig_run(stop, int(frames * FRAME_T))

    def to_menu(self):
        self.press(' ')
        assert self.run(200, MENU), hex(self.r.rig_pc())
        self.press()

    def word(self, a):
        return self.m[a] | self.m[a + 1] << 8

    def image(self):
        from PIL import Image
        im = Image.new('RGB', (256, 192))
        px, m = im.load(), self.m
        for y in range(192):
            row = 0x4000 | (y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2
            for x in range(256):
                a = m[0x5800 + (y >> 3) * 32 + (x >> 3)]
                c = a & 7 if m[row + (x >> 3)] >> (7 - (x & 7)) & 1 else a >> 3 & 7
                v = 255 if a & 64 else 205
                px[x, y] = (v * (c >> 1 & 1), v * (c >> 2 & 1), v * (c & 1))
        return im
