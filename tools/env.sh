# BlackBerry's NDK 10.3.1; BBNDK_ROOT says where it is.
NDK="$(cygpath -m "${BBNDK_ROOT:-$HOME/bbndk-10.3.1}")"
export QNX_HOST="$NDK/host_10_3_1_12/win32/x86" QNX_TARGET="$NDK/target_10_3_1_995/qnx6" QNX_CONFIGURATION="$NDK/bbndk-config"
export PATH="$QNX_HOST/usr/bin:$PATH"
QCC="$QNX_HOST/usr/bin/qcc.exe -V4.8.3,gcc_ntoarmv7le"
STRIP="$QNX_HOST/usr/bin/ntoarm-strip.exe"
