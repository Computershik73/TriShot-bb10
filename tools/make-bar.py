#!/usr/bin/env python3
"""The package, as BlackBerry 10's installer takes it on a rooted phone: unsigned, development mode; a window and a part without one.

    tools/make-bar.py <version> <out.bar> <file in native/>=<file here> ...

Written by hand, after Megler's tools/make-push-bar.py: the NDK's packager knows no program without a window.
"""
import base64, hashlib, sys, zipfile
version, out = sys.argv[1:3]
ID, NAME, AUTHOR, ABOUT = 'trishot.bb10', 'TriShot', 'Computershik', 'Screenshots by a tap with three fingers'
def b64(d): return base64.urlsafe_b64encode(d).decode().rstrip('=')
def test_id(t): return 'test' + b64(t.ljust(17).encode())
h = 0
for c in ID: h = (31 * h + ord(c)) & 0xffffffff
package = ('testDev_' + ID.replace('.', '_')[-11:] + '%x' % h).ljust(27, '_')
files = [('native/bar-descriptor.xml', ('<?xml version="1.0" encoding="utf-8"?>\n<qnx xmlns="http://www.qnx.com/schemas/application/1.0">\n  <id>%s</id>\n  <name>%s</name>\n  <versionNumber>%s</versionNumber>\n'
          '  <description>%s</description>\n  <author>%s</author>\n  <asset path="trishot-ui" entry="true" type="Qnx/Elf">trishot-ui</asset>\n  <asset path="trishot" type="Qnx/Elf">trishot</asset>\n'
          '  <asset path="icon.png">icon.png</asset>\n  <asset path="assets">assets</asset>\n</qnx>\n' % (ID, NAME, version, ABOUT, AUTHOR)).encode())]
for a in sys.argv[3:]:
    name, path = a.split('=', 1)
    files.append(('native/' + name, open(path, 'rb').read()))
def entry(key, command, system):
    return ('Entry-Point-Name: %s\nEntry-Point-Key: %s\nEntry-Point: %s\nEntry-Point-Type: Qnx/Elf\nEntry-Point-Orientation: auto\nEntry-Point-Icon: {144x144}native/icon.png\n'
            'Entry-Point-User-Actions: run_when_backgrounded\nEntry-Point-System-Actions: %s\n\n' % (NAME, key, command, system))
m = ('Archive-Manifest-Version: 1.5\nArchive-Created-By: TriShot %s\n\nPackage-Type: application\nPackage-Author: %s\nPackage-Author-Id: %s\nPackage-Name: %s\nPackage-Id: %s\nPackage-Version: %s\n'
     'Package-Version-Id: %s\nPackage-Architecture: armle-v7\n\nApplication-Name: %s\nApplication-Id: %s\nApplication-Description: %s\nApplication-Version: %s\nApplication-Version-Id: %s\n'
     'Application-Requires-System: BlackBerry 10/10.3.0.0\nApplication-Development-Mode: true\n\n'
     % (version, AUTHOR, test_id(AUTHOR), ID, package, version, test_id(version), NAME, package, ABOUT, version, test_id(version)))
m += entry('e1', 'LD_LIBRARY_PATH=/usr/lib/qt4/lib app/native/trishot-ui', 'run_native')
m += entry('e2', 'app/native/trishot --headless', 'run_native,_sys_run_headless,_sys_headless_nostop')
m += ('Invoke-Target-Key: %s.headless\nInvoke-Target-Entry-Point-Ref: e2\nInvoke-Target-Type: application.headless\n'
      'Invoke-Target-Filter: actions=bb.action.system.STARTED;types=application/vnd.blackberry.system.event.STARTED;uris=data://local;\n'
      'Invoke-Target-Filter: actions=bb.action.system.TIMER_FIRED;types=application/vnd.blackberry.system.event.TIMER_FIRED;uris=data://local;\n'
      'Invoke-Target-Filter: actions=bb.action.OPEN;types=application/x-trishot;\n\n' % ID)
m += '\n'.join('Archive-Asset-Name: %s\nArchive-Asset-SHA-512-Digest: %s\n%s' % (n, b64(hashlib.sha512(d).digest()), 'Archive-Asset-Type: Qnx/Elf\n' if d[:4] == b'\x7fELF' else '') for n, d in files)
with zipfile.ZipFile(out, 'w') as z:
    for n, d in [('META-INF/MANIFEST.MF', m.encode())] + files:
        e = zipfile.ZipInfo(n, (2026, 1, 1, 0, 0, 0)); e.compress_type, e.external_attr = zipfile.ZIP_DEFLATED, 0o644 << 16
        z.writestr(e, d)
print(out, ID + '.' + package)
