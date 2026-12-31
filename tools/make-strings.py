"""ui/strings.txt as a table for ui/TriShot.cpp: tools/make-strings.py <out.inc>. Refuses a language that lacks a line or has its %1 elsewhere than the English."""
import sys
KEYS = 'on off off_d starting starting_bad noroot noroot_d nosys nosys_d copylog last lastfail ready_d service settings tap vibrate sound try btn in note about dev telegram source licence'.split()
langs, now = {}, None
for line in open('ui/strings.txt', encoding='utf-8').read().splitlines():
    if line.startswith('#') or not line.strip(): continue
    if line.startswith('['):
        now = line.strip('[]')
        assert now not in langs, now
        langs[now] = []
    else: langs[now].append(line.strip())
for code, words in langs.items():
    if len(words) != len(KEYS): sys.exit('%s: %d lines, not %d' % (code, len(words), len(KEYS)))
    for k, w, e in zip(KEYS, words, langs['en']):
        if w.count('%1') != e.count('%1') or w.count('%') != e.count('%'): sys.exit('%s, %s: %%1 is not as in English' % (code, k))
def c(t): return '"' + ''.join('\\%03o' % b if b > 126 or b in b'"\\' else chr(b) for b in t.encode()) + '"'
with open(sys.argv[1], 'w', newline='\n') as f:
    f.write('static const char *const KEYS[] = { %s };\nstatic const struct { const char *code; const char *words[%d]; } LANGUAGES[] = {\n' % (', '.join(c(k) for k in KEYS), len(KEYS)))
    for code, words in langs.items(): f.write('    { %s, { %s } },\n' % (c(code), ', '.join(c(w) for w in words)))
    f.write('};\n')
print('%d languages: %s' % (len(langs), ' '.join(langs)))
