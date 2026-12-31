"""src/root.py tried on a PC: python tests/test_root.py (Pillow for the pictures)."""
import io, os, random, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src'))
sys.dont_write_bytecode = True
from root import *
from PIL import Image
bad = count = 0


def is_(what, got, want):
    global bad, count
    count += 1
    if got != want:
        bad += 1
        print('FAIL %s: %r, not %r' % (what, got, want))


def run(*events):
    """Events: (kind, finger, x, y, ms), or 'lost'."""
    g = Tap(90)
    return [r for r in (g.lost() if e == 'lost' else g.touch(e[0], e[1], e[2], e[3], e[4] / 1000) for e in events) if r]


def three(at): return [(DOWN, 0, 200, 600, at), (DOWN, 1, 350, 560, at + 30), (DOWN, 2, 500, 610, at + 60)]
def up(at, n=3): return [(UP, k, (200, 350, 500, 600)[k], (600, 560, 610, 600)[k], at) for k in range(n)]


is_('a tap', run(*three(0) + up(170)), [LOOK, FIRE])
is_('two taps', run(*three(0) + up(170) + three(1000) + up(1100)), [LOOK, FIRE] * 2)
is_('a finger trembles', run(*three(0) + [(MOVE, 1, 390, 590, 80)] + up(200)), [LOOK, FIRE])
is_('a swipe of three', run(*three(0) + [(MOVE, 1, 350, 700, 80)] + up(200)), [LOOK, DROP])
is_('held', run(*three(0) + up(2000)), [LOOK, DROP])
is_('four fingers', run(*three(0) + [(DOWN, 3, 600, 600, 90)] + up(200, 4)), [LOOK, DROP])
is_('two fingers', run(*three(0)[:2] + up(90, 2)), [])
is_('the third comes late', run(*three(0)[:2] + [(DOWN, 2, 500, 610, 900)] + up(950)), [])
is_('typing', run(*[(k, 0, 200 + 60 * n, 600, 80 * n + 40 * (k == UP)) for n in range(6) for k in (DOWN, UP)]), [])
is_('typing with overlaps', run((DOWN, 0, 200, 600, 0), (DOWN, 1, 300, 600, 40), (UP, 0, 200, 600, 60), (DOWN, 0, 400, 600, 80), (DOWN, 2, 500, 600, 100), (UP, 0, 400, 600, 150), (UP, 1, 300, 600, 150), (UP, 2, 500, 600, 150)), [])
is_('a tap after a failure', run(*three(0)[:2] + [(DOWN, 2, 500, 610, 900)] + up(950) + three(2000) + up(2100)), [LOOK, FIRE])
is_('touches lost', run(*three(0) + ['lost'] + up(100) + three(500) + up(600)), [LOOK, DROP, LOOK, FIRE])
is_('begun with fingers down', run(*[(UP, 1, 5, 5, 0), (MOVE, 2, 5, 5, 0)] + three(100) + up(200)), [LOOK, FIRE])
is_('the clock put back', run(*three(5000) + up(100)), [LOOK, DROP])

def record(kind, finger, x, y): return bytes([kind, 0x80, random.randrange(256), random.randrange(256), finger, 0, x & 255, x >> 8, y & 255, y >> 8]) + bytes(6)
class Stream:
    """os.read as the phone has it: the first read is the whole of before, then a touch each."""
    def __init__(self, *parts): self.parts = list(parts)
    def __call__(self, fd, n): return self.parts.pop(0) if self.parts else b''
real = os.read
for n in (0, 1, 3, 40, 255):
    os.read = Stream(*[record(MOVE, 1, k, k + 700) for k in range(n)])
    is_('%d new' % n, touches(0), [(MOVE, 1, k, k + 700) for k in range(n)])
os.read = Stream(b''.join(record(MOVE, 1, k, k) for k in range(40)), record(UP, 2, 700, 1200))
is_('several in one read', touches(0)[-2:], [(MOVE, 1, 39, 39), (UP, 2, 700, 1200)])
os.read = Stream(b''.join(record(DOWN, 1, 1, 1) for _ in range(512)))
is_('more than a look can miss', touches(0), None)
os.read = Stream(*[record(DOWN, 1, 1, 1) for _ in range(100000)])
is_('no end to them', touches(0), None)
os.read = real

random.seed(1)
g, r = Tap(90), []
for i in range(200000): r.append(g.touch(random.randrange(100, 103), random.randrange(5), random.randrange(200), random.randrange(200), i * .01))
r = [k for k in r if k]
is_('each look ends once, before the next', all(a == LOOK and b in (FIRE, DROP) for a, b in zip(r[::2], r[1::2])), True)
is_('some of them are taps', FIRE in r and DROP in r, True)

w, h, stride = 7, 11, 7 * 4 + 12
flat = bytearray(random.randrange(256) for _ in range(stride * h))
upright = Image.new('RGB', (w, h))
for y in range(h):
    for x in range(w):
        b, gr, rd = flat[y * stride + x * 4:y * stride + x * 4 + 3]
        upright.putpixel((x, y), (rd, gr, b))
for turn, how in ((0, None), (90, Image.Transpose.ROTATE_270), (180, Image.Transpose.ROTATE_180), (270, Image.Transpose.ROTATE_90)):      # (Pillow turns the other way round)
    p = Image.open(io.BytesIO(png(bytes(flat), w, h, stride, turn)))
    p.load()
    want = upright.transpose(how) if how is not None else upright
    is_('a picture turned %d' % turn, (p.size, p.mode, p.tobytes()), (want.size, 'RGB', want.tobytes()))
import root, tempfile, time as clock
class Fake:
    w, h, stride = w, h, stride
    def read(self): pass
    def pixels(self): return bytes(flat)
with tempfile.TemporaryDirectory() as folder:
    said, root.CAMERA, root.say = [], folder, lambda line: said.append(line.split()[0])
    p = root.Pictures(Fake())
    for k in range(3):
        is_('a picture while others are saved', p.take(), True)
        p.save()
    for k in range(100):
        if said.count('SAVED') == 3: break
        clock.sleep(.02)
    is_('three taps at once', (said.count('TAKEN'), said.count('SAVED'), len(os.listdir(folder)), all(f.endswith('.png') for f in os.listdir(folder))), (3, 3, 3, True))
is_('root.py is plain ASCII', all(b < 128 for b in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'root.py'), 'rb').read()), True)
print('%d of %d passed' % (count - bad, count))
sys.exit(bad != 0)
