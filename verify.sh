#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
g++ -Wall -Wextra -std=c++17 -O2 -o "$tmp/test" fit-test.cxx
"$tmp/test"
for role in viewer server;do
 pkg="out/pine-vnc-${role}_1.0.0_amd64.deb"
 [ "$(dpkg-deb --field "$pkg" Package)" = "pine-vnc-$role" ]
 [ "$(dpkg-deb --field "$pkg" Architecture)" = amd64 ]
 dpkg-deb --raw-extract "$pkg" "$tmp/$role"
 (cd "$tmp/$role"
  md5sum --quiet -c DEBIAN/md5sums
  "usr/bin/pine-vnc-$role" --version
  if command -v desktop-file-validate >/dev/null;then desktop-file-validate usr/share/applications/*desktop; fi
  for bin in usr/lib/pine-vnc/*;do
   ldd -r "$bin" >"$tmp/link.log" 2>&1
   if grep -qE 'not found|undefined symbol' "$tmp/link.log";then cat "$tmp/link.log";exit 1;fi
   readelf -d "$bin" |grep 'BIND_NOW' >/dev/null
   readelf -l "$bin" |grep 'GNU_RELRO' >/dev/null
  done
 )
done
cmp pine-vnc.pam "$tmp/server/etc/pam.d/pine-vnc"
[ ! -e "$tmp/viewer/etc/pam.d/pine-vnc" ]
echo "Package contents, executables and library links passed."
