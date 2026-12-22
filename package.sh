#!/bin/bash
# Pine VNC | GPL-2.0-or-later
set -euo pipefail
cd "$(dirname "$0")"
umask 022
version=1.0.0
arch=$(dpkg --print-architecture)
[ "$arch" = amd64 ] || { echo "This build targets amd64." >&2; exit 1; }
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-1797811200}
common='libc6 (>= 2.38), libstdc++6 (>= 12), libgcc-s1, libgtk-3-0t64 | libgtk-3-0 (>= 3.24), libglib2.0-0t64 | libglib2.0-0 (>= 2.66), libjpeg62-turbo, libpixman-1-0, libnettle8t64 | libnettle8, libhogweed6t64 | libhogweed6, libgmp10, zlib1g'
mkdir -p out
for role in viewer server; do
 name=pine-vnc-$role
 stage=build/pkg-$role
 rm -rf "$stage"
 doc=$stage/usr/share/doc/$name
 lib=$stage/usr/lib/pine-vnc
 mkdir -p "$stage"/{DEBIAN,usr/bin,usr/share/applications,usr/share/icons/hicolor/scalable/apps} "$doc" "$lib"
 if [ "$role" = viewer ];then
  description="Lightweight VNC viewer with local scaling and encrypted account login"
  comment="Connect to a remote desktop without changing its resolution"
  requires="libcairo2, libgdk-pixbuf-2.0-0"
  parts="viewer"
 else
  description="Interactive VNC desktop sharing with PAM account authentication"
  comment="Share this desktop with one authorized account"
  requires="libpam0g, libpam-runtime, libssl3t64 | libssl3, libx11-6, libxext6, libxtst6, libxdamage1, libxfixes3, libxrandr2, libpipewire-0.3-0t64 | libpipewire-0.3-0, libwayland-client0, libxkbcommon0, libuuid1"
  parts="server x11 wayland"
  install -Dm644 pine-vnc.pam "$stage/etc/pam.d/pine-vnc"
  echo '/etc/pam.d/pine-vnc' >"$stage/DEBIAN/conffiles"
 fi
 for part in $parts;do
  install -s -m755 "build/pine-$part" "$lib/"
 done
 ln -s "../lib/pine-vnc/pine-$role" "$stage/usr/bin/$name"
 install -m644 "$role.svg" "$stage/usr/share/icons/hicolor/scalable/apps/$name.svg"
 cat >"$stage/usr/share/applications/$name.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Version=1.0
Name=Pine VNC ${role^}
Comment=$comment
Exec=$name
TryExec=$name
Icon=$name
Terminal=false
Categories=Network;RemoteAccess;
Keywords=Desktop;VNC;Remote;PAM;
StartupWMClass=Pine-vnc-$role
DESKTOP
 if command -v desktop-file-validate >/dev/null; then desktop-file-validate "$stage/usr/share/applications/$name.desktop";fi
 install -m644 docs/GUIDE.md "$doc/README.md"
 {
  echo 'Pine VNC 1.0.0, 2026. Pine front ends, build files and patches are distributed under GPL-2.0-or-later.'
  echo 'A copy of the GPL is available in /usr/share/common-licenses/GPL-2.'
  echo 'Includes modified TigerVNC 1.16.2. Upstream and component notices follow.'
  echo
  cat vendor/debian/copyright
 } >"$doc/copyright"
 gzip -n -9 -c CHANGELOG >"$doc/changelog.gz"
 cat >"$stage/DEBIAN/control" <<META
Package: $name
Version: $version
Architecture: $arch
Section: net
Priority: optional
Maintainer: Pine VNC local build <build@pine-vnc.invalid>
Installed-Size: $(du -sk --exclude=DEBIAN "$stage"|cut -f1)
Depends: $common, $requires
Description: $description
 A desktop application for direct VNC connections on a private network.
 Includes TigerVNC protocol components. No always-on service is installed.
META
 (cd "$stage";find usr -type f -print0 | LC_ALL=C sort -z|xargs -0 md5sum >DEBIAN/md5sums)
 dpkg-deb --root-owner-group -Zxz -z9 --build "$stage" "out/${name}_${version}_${arch}.deb"
done
