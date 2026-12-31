#!/usr/bin/env bash
# Builds build/TriShot-<version>.bar. Needs BlackBerry's NDK 10.3.1 (BBNDK_ROOT) and Python with Pillow.
set -euo pipefail
cd "$(dirname "$0")/.."
. tools/env.sh
VERSION=${1:-$(cat VERSION)}
O=build/obj; mkdir -p $O build/lib
I="$QNX_TARGET/usr/include"; L="$QNX_TARGET/armle-v7/usr/lib"
python tools/make-root.py "$I/screen/screen.h" $O/root.py > /dev/null
$QCC -Wc,-std=gnu99 -D_QNX_SOURCE -DTRISHOT_VERSION="\"$VERSION\"" -O2 -Wall -Wextra -o $O/trishot src/trishot.c -lbps &
A=$!
python tools/make-strings.py $O/strings.inc
"$QNX_HOST/usr/bin/moc.exe" ui/TriShot.hpp -o $O/moc_TriShot.cpp
# (An NDK unpacked on Windows has no link libcpp.so to the C++ library that BlackBerry's Qt is built with.)
[ -f build/lib/libcpp.so ] || cp "$QNX_TARGET/armle-v7/lib/libcpp.so.4" build/lib/libcpp.so
$QCC -lang-c++ -O2 -Wall -D_QNX_SOURCE -DQT_NO_DEBUG -DQT_SHARED -DTRISHOT_VERSION="\"$VERSION\"" -I"$I" -I"$I/qt4" -I"$I/qt4/QtCore" -I"$I/qt4/QtGui" -I"$I/qt4/QtDeclarative" -I"$I/qt4/QtScript" -Iui -I$O \
  -o $O/trishot-ui ui/main.cpp ui/TriShot.cpp $O/moc_TriShot.cpp -Lbuild/lib -L"$L" -L"$L/qt4/lib" -lbbcascades -lbbsystem -lbb -lQtDeclarative -lQtScript -lQtSvg -lQtSql -lQtXmlPatterns -lQtXml -lQtGui -lQtNetwork -lQtCore -lm
wait $A
for f in trishot trishot-ui; do "$STRIP" -o $O/$f.stripped $O/$f; done
[ -f ui/icon.png ] || python tools/make-icon.py ui/icon.png
# Cascades knows its assets by this list, as the NDK's packager writes it.
printf '1\n2\nRow.qml\nmain.qml\n' > $O/assets.index
python tools/make-bar.py "$VERSION" "build/TriShot-$VERSION.bar" trishot=$O/trishot.stripped trishot-ui=$O/trishot-ui.stripped root.py=$O/root.py icon.png=ui/icon.png assets/main.qml=ui/assets/main.qml assets/Row.qml=ui/assets/Row.qml assets/.assets.index=$O/assets.index
