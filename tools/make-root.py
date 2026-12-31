"""src/root.py with the numbers of the NDK's <screen/screen.h> put in: tools/make-root.py <screen.h> <out.py>"""
import re, sys
head = open(sys.argv[1], encoding='latin-1').read()
def n(name):
    m = re.search(r'^\s*%s\s*=\s*(\(1 << \d+\)|0x[0-9A-Fa-f]+|\d+)' % name, head, re.M)
    return eval(m.group(1))
P = {k: n('SCREEN_PROPERTY_' + k) for k in 'DISPLAY_COUNT DISPLAYS TYPE ATTACHED SIZE FORMAT USAGE BUFFER_SIZE RENDER_BUFFERS STRIDE POINTER'.split()}
P.update(INTERNAL=n('SCREEN_DISPLAY_TYPE_INTERNAL'), RGBA8888=n('SCREEN_FORMAT_RGBA8888'), READ=n('SCREEN_USAGE_READ'), NATIVE=n('SCREEN_USAGE_NATIVE'))
s = open('src/root.py', encoding='utf-8').read()
line = re.search(r'^P = \{\} .*$', s, re.M).group(0)
open(sys.argv[2], 'w', encoding='utf-8', newline='\n').write(s.replace(line, 'P = %r' % P))
print(P)
