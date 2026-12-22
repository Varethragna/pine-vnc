# Building Pine VNC for amd64

Start in this source directory. The original packages were built with GCC 14 on Debian 13. Build as an ordinary user. The prepared tree includes the original TigerVNC 1.16.2+dfsg archive from Debian, its notices, all Pine source code, the patch script and packaging files.

For a matching build host, provide these build dependencies from your approved repositories or installation media.

```sh
sudo apt install build-essential dpkg-dev desktop-file-utils python3 xz-utils \
  libgtk-3-dev libjpeg62-turbo-dev libpixman-1-dev zlib1g-dev nettle-dev \
  libgmp-dev libssl-dev libpam0g-dev libx11-dev libxext-dev libxtst-dev \
  libxdamage-dev libxfixes-dev libxrandr-dev libwayland-dev libwayland-bin \
  libpipewire-0.3-dev libspa-0.2-dev libxkbcommon-dev uuid-dev
bash rebuild.sh
```

No network access is used by the build scripts. `JOBS=2 bash rebuild.sh` reduces parallel compilation. The build requires a compatible GTK 3, Nettle 3 and OpenSSL 3 development environment. The optional SYSROOT setting selects an extra header and Wayland scanner tree, with runtime libraries still linked on the host. Leave SYSROOT unset for a standard native build.

The script checks the upstream archive digest, unpacks it under vendor, applies tweak.py, compiles the components, builds two .deb files under out, and runs verify.sh. For a clean rebuild start from a fresh copy of this directory. `make clean` removes the local build directory. The supplied verifier tests the scaling transform and verifies archive contents, launchers, package metadata and linked symbols. It does not open any listener.

## Components

- `viewer.cxx` implements the GTK viewer and its login and key-verification dialogs. `fit.hpp` defines the shared display and input transform. `fit-test.cxx` covers aspect preservation, coordinate mapping, drag clamping and borders.
- `server.cxx` implements the visible per-session server controller. It uses OpenSSL 3 for local key generation and reads the public key to display the RFB SHA-256 fingerprint. The server engines implement the protocol. `pine-vnc.pam` is installed only by the server.
- `ui.hpp` contains common widgets and application styling. `package.sh` installs the appropriate files into each package staging directory.
- The build takes TigerVNC's common protocol core, X11 desktop engine and Wayland desktop engine from the upstream archive. `tweak.py` adds full fingerprint reporting for pinning, a decoder flush hook, standard PAM account cleanup and null password protection, clears selected credential buffers and ignores unsupported Wayland button codes. The build excludes TLS and H.264. Native encrypted sessions use standard RA2 or RA2-256.

## Distribution

Pine source and patches are provided under GPL-2.0-or-later. See LICENSE for GPL version 2 and vendor/debian/copyright for upstream components. Keep corresponding source and notices available when redistributing the compiled packages. The RealVNC programs are external. This project is not affiliated with RealVNC, TigerVNC or Kali Linux.

Upstream archive source is [Debian's TigerVNC pool](https://deb.debian.org/debian/pool/main/t/tigervnc/). The included file is `tigervnc_1.16.2+dfsg.orig.tar.xz`. Its SHA-256 is checked in rebuild.sh.
