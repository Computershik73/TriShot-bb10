#!/usr/bin/env bash
# Puts the newest build/TriShot-*.bar (or the one named) on the rooted phone, by its own installer.
# The installer does one package after the other: where another is before this one it takes minutes.
set -euo pipefail
cd "$(dirname "$0")/.."
BAR="${1:-$(ls -t build/TriShot-*.bar | head -1)}"; N=$(basename "$BAR")
tools/ssh.sh scp "$BAR" "/var/rootdata/$N"
tools/ssh.sh "JF=/pps/system/installer/upd/current/job.$N; rm -f \$JF; echo 'action::install' > \$JF; echo 'package_location::/var/rootdata/$N' >> \$JF; echo 'extras::' >> \$JF; chmod 666 \$JF
i=0; while [ \$i -lt 480 ]; do sleep 1; i=\$((i+1)); grep -q 'result::' \$JF && break; done
R=\$(grep -E 'result|error' \$JF); rm -f '/var/rootdata/$N'; [ -n \"\$R\" ] || { rm -f \$JF; echo 'the installer has not answered for 8 minutes'; exit 1; }
echo \"\$R\"; cat /pps/system/installer/registeredapps/applications | grep '^trishot.bb10\.'; echo \"\$R\" | grep -q 'result::success'"
