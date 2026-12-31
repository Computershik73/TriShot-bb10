#!/usr/bin/env bash
# The rooted BlackBerry over SSH, as root; its OpenSSH 6.2 needs the old algorithms.
#   tools/ssh.sh <command>  |  tools/ssh.sh scp <local> <remote>
# TRISHOT_HOST: the phone (169.254.0.1, over USB). TRISHOT_KEY: root's key, copied once to build/key.
# Never make a folder in the phone's /tmp: it is a link, and a real folder in its place takes the phone's network. /var/tmp is for that.
set -u
cd "$(dirname "$0")/.."
KEY=build/key
if [ ! -f $KEY ]; then
  [ -f "${TRISHOT_KEY:-}" ] || { echo "TRISHOT_KEY: root's key of the phone (id_rsa4x)" >&2; exit 2; }
  mkdir -p build; cp "$TRISHOT_KEY" $KEY; chmod 600 $KEY
fi
O=(-i $KEY -o KexAlgorithms=diffie-hellman-group14-sha1 -o Ciphers=aes128-ctr -o MACs=hmac-sha1 -o HostKeyAlgorithms=+ssh-rsa -o PubkeyAcceptedAlgorithms=+ssh-rsa
   -o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=build/known_hosts -o ConnectTimeout=10)
H=root@${TRISHOT_HOST:-169.254.0.1}
if [ "${1:-}" = scp ]; then scp -q "${O[@]}" "$2" "$H:$3"; else ssh "${O[@]}" "$H" "$@"; fi
