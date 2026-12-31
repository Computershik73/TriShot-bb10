# TriShot's part that runs as root, for the Python 3.2 that every BlackBerry 10 has.
#
# PathTrust, a guard of BlackBerry 10's, lets root run programs of the system's own alone, unless AutoRoot's use.berrycore is on:
# a program of ours is refused there. Python lies in /base, which is trusted, and this file is to it what a text is.
#
# It looks at Screen's history of touches, /dev/screen/input, tells a tap of three fingers at once from everything else, reads the
# display as the third finger lands -- before the app under the fingers has answered -- and saves it as the last one leaves.
# Where a finger was is compared and forgotten; nothing of it is written down.
#
# It says on its output, a line each: READY <w> <h>; TAKEN; SAVED <file>; LOST <why>; FAILED <what does not work here>.
# It hears on its input: S, a picture now. The input closed, it ends.
import os, select, sys, threading, time, zlib

CAMERA = '/accounts/1000/shared/camera'
RECORD, HISTORY = 16, 8192
DOWN, MOVE, UP = 100, 101, 102                       # Screen's numbers
LOOK, FIRE, DROP = 1, 2, 3
FINGERS, LAND, ALL = 3, .25, .8                      # seconds from the first finger's landing to the third's, and to the last one's leaving


class Tap:
    """LOOK as the third finger lands; FIRE as the last leaves and it was a tap; DROP where it became something else."""

    def __init__(self, slop):
        self.slop, self.down, self.seen, self.looked, self.failed, self.first = slop * slop, {}, 0, False, False, 0

    def fail(self):
        had = self.looked and not self.failed
        self.failed = True
        return DROP if had else 0

    def lost(self):
        """Touches were missed: what is on the screen now is no tap, and the next begins with nothing."""
        r = self.fail()
        self.down = {}
        return r

    def touch(self, kind, finger, x, y, now):
        if kind == DOWN:
            if not self.down:
                self.seen, self.looked, self.failed, self.first = 0, False, False, now
            self.down[finger] = (x, y)
            self.seen += 1
            if self.failed: return 0
            n = len(self.down)
            if n < self.seen or n > FINGERS or not 0 <= now - self.first <= LAND: return self.fail()     # one left before the others came, or a fourth
            if n == FINGERS:
                self.looked = True
                return LOOK
            return 0
        if finger not in self.down: return 0         # it landed before we looked
        a = self.down[finger]
        far = (x - a[0]) ** 2 + (y - a[1]) ** 2 > self.slop
        if kind == MOVE: return self.fail() if far and not self.failed else 0
        if kind != UP: return 0
        del self.down[finger]
        if self.failed: return 0
        if far or not 0 <= now - self.first <= ALL: return self.fail()
        if self.down or not self.looked: return 0
        self.looked = False
        return FIRE


def touches(fd):
    """
    Kind, finger, x, y of each touch since the last look; None where more came than a look can miss.

    The history, once read to its end, goes on for whoever keeps it open: a read gives the next touch, or nothing. (Sought back in,
    it gives one touch only: it is not a file.) A record: kind, device, two bytes of no meaning, finger, 0, x, y of 16 bits, the
    finger's size, zeros.
    """
    b, out = b'', []
    while len(b) <= HISTORY:
        more = os.read(fd, HISTORY)
        if not more: break
        b += more
    if len(b) >= HISTORY // 2: return None
    for i in range(0, len(b) - RECORD + 1, RECORD):
        r = b[i:i + RECORD]
        out.append((r[0], r[4], r[6] | r[7] << 8, r[8] | r[9] << 8))
    return out


def png(pixels, w, h, stride, turn):
    """The display's memory (B, G, R, X) as a PNG, turned upright."""
    ow, oh = (h, w) if turn % 180 else (w, h)
    packer, out, row = zlib.compressobj(2), [], bytearray(1 + ow * 3)
    for y in range(oh):
        for c in range(3):                           # red, green, blue
            b = 2 - c
            if turn == 0: line = pixels[y * stride + b:y * stride + w * 4:4]
            elif turn == 180: line = pixels[(h - 1 - y) * stride + b:(h - 1 - y) * stride + w * 4:4][::-1]
            elif turn == 90: line = pixels[y * 4 + b:(h - 1) * stride + y * 4 + b + 1:stride][::-1]
            else: line = pixels[(w - 1 - y) * 4 + b:(h - 1) * stride + (w - 1 - y) * 4 + b + 1:stride]
            row[1 + c::3] = line
        out.append(packer.compress(bytes(row)))
    out.append(packer.flush())

    def chunk(name, data): return len(data).to_bytes(4, 'big') + name + data + (zlib.crc32(name + data) & 0xffffffff).to_bytes(4, 'big')
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', ow.to_bytes(4, 'big') + oh.to_bytes(4, 'big') + b'\x08\x02\x00\x00\x00') + chunk(b'IDAT', b''.join(out)) + chunk(b'IEND', b'')


def text(path):
    try:
        with open(path, 'rb') as f: return f.read(4096).decode('utf-8', 'replace')
    except (IOError, OSError): return ''


class Display:
    """The phone's own display, read as its manager may (root). The numbers are <screen/screen.h>'s."""

    def __init__(self):
        import ctypes
        self.c, self.s, v = ctypes, ctypes.CDLL('libscreen.so.1', use_errno=True), ctypes.c_void_p
        for name, args in (('create_context', (v, ctypes.c_int)), ('get_context_property_iv', (v, ctypes.c_int, v)), ('get_context_property_pv', (v, ctypes.c_int, v)),
                           ('get_display_property_iv', (v, ctypes.c_int, v)), ('create_pixmap', (v, v)), ('set_pixmap_property_iv', (v, ctypes.c_int, v)), ('create_pixmap_buffer', (v,)),
                           ('get_pixmap_property_pv', (v, ctypes.c_int, v)), ('get_buffer_property_iv', (v, ctypes.c_int, v)), ('get_buffer_property_pv', (v, ctypes.c_int, v)),
                           ('read_display', (v, v, ctypes.c_int, v, ctypes.c_int))):
            getattr(self.s, 'screen_' + name).argtypes = args
        number, some = ctypes.c_int, ctypes.c_void_p
        ctx, n = some(), number()
        self.do('create_context', ctypes.byref(ctx), 1 << 3)
        self.do('get_context_property_iv', ctx, P['DISPLAY_COUNT'], ctypes.byref(n))
        if not 1 <= n.value <= 8: raise OSError(0, '%d displays' % n.value)
        all_of = (some * n.value)()
        self.do('get_context_property_pv', ctx, P['DISPLAYS'], all_of)
        self.display = all_of[0]
        for d in all_of:                             # not a television's
            kind, there = number(-1), number(0)
            self.s.screen_get_display_property_iv(d, P['TYPE'], ctypes.byref(kind))
            self.s.screen_get_display_property_iv(d, P['ATTACHED'], ctypes.byref(there))
            if there.value and kind.value == P['INTERNAL']:
                self.display = d
                break
        size = (number * 2)()
        self.do('get_display_property_iv', self.display, P['SIZE'], size)
        self.w, self.h = size
        pix, self.buf, at, stride = some(), some(), some(), number()
        self.do('create_pixmap', ctypes.byref(pix), ctx)
        self.do('set_pixmap_property_iv', pix, P['FORMAT'], ctypes.byref(number(P['RGBA8888'])))
        self.do('set_pixmap_property_iv', pix, P['USAGE'], ctypes.byref(number(P['READ'] | P['NATIVE'])))
        self.do('set_pixmap_property_iv', pix, P['BUFFER_SIZE'], size)
        self.do('create_pixmap_buffer', pix)
        self.do('get_pixmap_property_pv', pix, P['RENDER_BUFFERS'], ctypes.byref(self.buf))
        self.do('get_buffer_property_iv', self.buf, P['STRIDE'], ctypes.byref(stride))
        self.do('get_buffer_property_pv', self.buf, P['POINTER'], ctypes.byref(at))
        self.stride, self.at = stride.value, at.value
        if not self.at: raise OSError(0, 'the picture has no memory')

    def do(self, name, *args):
        if getattr(self.s, 'screen_' + name)(*args) != 0: raise OSError(self.c.get_errno(), 'screen_%s: %s' % (name, os.strerror(self.c.get_errno())))

    def read(self):
        self.do('read_display', self.display, self.buf, 0, None, 0)

    def pixels(self): return self.c.string_at(self.at, self.stride * self.h)


P = {}                                               # filled in as the package is made: tools/build.sh, of the NDK's header


def say(line): os.write(1, (line + '\n').encode('utf-8', 'replace'))


class Pictures:
    """Taken into the display's own piece of memory; saved from a copy of it, by a thread, so that no touch and no next tap is missed meanwhile."""

    def __init__(self, display):
        self.display, self.turn, self.waiting, self.more = display, 0, [], threading.Condition()
        t = threading.Thread(target=self.work)
        t.daemon = True
        t.start()

    def take(self):
        try: self.display.read()
        except OSError as e:
            say('LOST %s' % e)
            return False
        held = text('/pps/services/navigator/state')
        self.turn = 90 if 'orientation::left_up' in held else 270 if 'orientation::right_up' in held else 180 if 'orientation::bottom_up' in held else 0
        return True

    def save(self):
        with self.more:
            if len(self.waiting) >= 4: return say('LOST too many at once')      # (4 MB each)
            self.waiting.append((self.display.pixels(), self.turn, time.strftime('/IMG_%Y%m%d_%H%M%S')))
            self.more.notify()
        say('TAKEN')

    def work(self):
        while True:
            with self.more:
                while not self.waiting: self.more.wait()
                pixels, turn, name = self.waiting[0]
            self.write(pixels, turn, CAMERA + name)
            pixels = None
            with self.more: self.waiting.pop(0)

    def write(self, pixels, turn, name):
        part = CAMERA + '/.trishot.part'             # the phone's gallery is to find it whole
        try:
            d = self.display
            data = png(pixels, d.w, d.h, d.stride, turn)
            path, k = name + '.png', 0
            while os.path.exists(path):
                k += 1
                path = '%s_%d.png' % (name, k)
            with open(part, 'wb') as f: f.write(data)
            os.chmod(part, 0o664)
            os.rename(part, path)
            say('SAVED ' + path)
        except Exception as e:
            try: os.unlink(part)
            except OSError: pass
            say('LOST %s' % e)


def dark():
    t = text('/pps/services/backlight/display0/state')
    at = t.find('CurrentBrightness:n:')
    try: return at >= 0 and float(t[at + 20:].split()[0]) <= 0
    except (ValueError, IndexError): return False


def main():
    os.umask(0)
    try:
        pictures = Pictures(Display())
        fd = os.open('/dev/screen/input', os.O_RDONLY)
        for k in range(3): touches(fd)               # what was before is not looked at
    except Exception as e:
        say('FAILED %s: %s' % (type(e).__name__, e))
        return 1
    display = pictures.display
    tap = Tap(min(display.w, display.h) // 8)        # 90 of a Leap's pixels, 8 mm: a real tap of three moved by 48
    say('READY %d %d' % (display.w, display.h))
    begun = touched = time.time()
    checked, off, taken = 0, False, False
    while True:
        # 25 looks a second while fingers are about, 10 where nobody has touched it for a while, 3 with the screen dark.
        now = time.time()
        if select.select([0], [], [], .3 if off else .04 if 0 <= now - touched < 4 else .1)[0]:
            asked = os.read(0, 64)
            if not asked: return 0
            if b'S' in asked and pictures.take():
                taken = False
                pictures.save()
        now = time.time()
        if not 0 <= now - checked < 2: checked, off = now, dark()
        new = touches(fd)
        if new == [] or 0 <= now - begun < .5: continue
        touched = now
        if new is None:
            if tap.lost() == DROP: taken = False
            continue
        for kind, finger, x, y in new:
            what = tap.touch(kind, finger, x, y, now)
            if what == LOOK: taken = pictures.take()
            elif what == DROP: taken = False
            elif what == FIRE:
                if taken: pictures.save()
                taken = False


if __name__ == '__main__': sys.exit(main())
