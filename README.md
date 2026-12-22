# Pine VNC · VNC viewer and server for Linux

Connect to a larger desktop without changing its resolution. Pine VNC pairs a lightweight GTK 3 VNC viewer with an optional server for sharing an existing Linux session over a local network. No cloud account is required.

**1.0.0 preview · Debian 13 amd64 · GPL-2.0-or-later**

[Download viewer (.deb)](https://raw.githubusercontent.com/Varethragna/pine-vnc/v1.0.0/downloads/1.0.0/pine-vnc-viewer_1.0.0_amd64.deb) · [Download server (.deb)](https://raw.githubusercontent.com/Varethragna/pine-vnc/v1.0.0/downloads/1.0.0/pine-vnc-server_1.0.0_amd64.deb) · [SHA-256 checksums](https://raw.githubusercontent.com/Varethragna/pine-vnc/v1.0.0/downloads/1.0.0/SHA256SUMS)

[Installation and account setup](docs/GUIDE.md) · [Build from source](BUILD.md) · [Test results](docs/TESTS.md) · [Security](SECURITY.md)

| Viewer | Server |
| --- | --- |
| ![Viewer with separate domain and account fields](docs/viewer.png) | ![Server waiting for a user to start sharing](docs/server.png) |

## What it does

- **Viewer** — Switch between Fit and 1:1, toggle fullscreen with F11, use view-only mode or send Ctrl Alt Del. Pine maps pointer input to the original screen coordinates.
- **Server** — Share an existing Linux desktop with a single allowed account. Choose the listening address, block input if needed and stop sharing by closing the app. It defaults to loopback and starts with sharing off.
- **Identity checks** — For encrypted native connections, compare the SHA-256 fingerprint on first use. Pine remembers the accepted server key after a successful login and blocks an unexpected change.

## Install on Debian 13

Download the package you need and the checksum file into the same directory. Open a terminal there and verify that each downloaded package reports `OK` before installing it.

```sh
sha256sum --check --ignore-missing SHA256SUMS
```

**On the computer you connect from**, install and launch the viewer.

```sh
sudo apt install ./pine-vnc-viewer_1.0.0_amd64.deb
pine-vnc-viewer
```

**On the computer you want to share**, install the server only if you need it.

```sh
sudo apt install ./pine-vnc-server_1.0.0_amd64.deb
pine-vnc-server
```

Start on a trusted network. Follow the [setup guide](docs/GUIDE.md) to select a listening address and an allowed account. Compare the fingerprint with the desktop owner before entering credentials. Avoid exposing the server directly to the internet.

X11 was tested on Debian 13 using virtual displays. The Wayland backend compiled but still needs a live desktop test. On X11 the desktop owner approves each connection. On Wayland, an allowed account can connect while sharing is enabled, subject to desktop portal permissions.

Kali Linux compatibility reports are welcome. To build both packages locally, follow the [offline build instructions](BUILD.md).

## Which logins work?

| Server setting | How Pine connects | Evidence |
| --- | --- | --- |
| Classic VNC password | Native VncAuth. Desktop traffic is unencrypted. Use a dedicated VNC password only. | Tested against a separate TigerVNC server |
| Encrypted VNC password | Native RA2 | Tested against a separate TigerVNC server |
| Encrypted username and password | Native RA2 or RA2-256. Enter `EXAMPLE` and `alex` to send `EXAMPLE\alex`, or enter `alex@example.org` with Domain empty. | RA2-256 tested with simulated PAM credentials |
| Domain account on Linux | The server checks its allowed account through the host's PAM configuration. Domain identity resolution and authentication must already work. | Real AD integration unverified |
| Windows RealVNC System Authentication | Launch a separately installed official viewer. Pine never receives the password in this mode. | Handoff tested with a mock URI handler only |

**Using a Windows RealVNC server?** [RealVNC's authentication reference](https://help.realvnc.com/hc/en-us/articles/360002251297-RealVNC-Server-Parameter-Reference) lists VncAuth as its only direct third-party viewer option. Pine does not provide a native replacement for RealVNC System Authentication, integrated Windows SSO or MFA. The official viewer has its own licensing and connection requirements.

## Help test compatibility

Reports from Kali desktops, domain-joined Linux hosts and Windows VNC servers are especially useful. Include the server product and version, sign-in mode and whether the native viewer or an external app connected. Please use the [compatibility report template](https://github.com/Varethragna/pine-vnc/issues/new?template=compatibility.md) and remove identifying information.

## License and credits

Pine code and patches are under [GPL-2.0-or-later](LICENSE). The build uses TigerVNC 1.16.2+dfsg with [documented changes](tweak.py). See [upstream notices](vendor/debian/copyright) and [build notes](BUILD.md). Pine is an independent project. RealVNC applications are not included.
