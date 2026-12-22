# Pine VNC 1.0.0 test results

## Verified locally

The test host was Debian 13 amd64. The GUI tests ran on isolated X11 displays using loopback connections. Only fictional credentials and a test PAM backend were used.

| Check | Result |
| --- | --- |
| Encrypted domain name | The server accepted the exact name `EXAMPLE\alex` using a PAM fixture over RA2-256 and delivered a desktop image. |
| Password-only mode | Connected to a separate Debian TigerVNC 1.15 X11 server in both classic VncAuth and encrypted RA2 modes. |
| First connection | The full SHA-256 fingerprint in the server window matched the viewer confirmation dialog. |
| Changed server identity | Connection stopped before the password prompt. |
| Incorrect password | Login failed. No pin was saved for the failed login. |
| Scaling | A 1600×900 desktop fit into a 1000×650 window. After resizing to 760×480, the remote display remained 1600×900 and the image center mapped to 800×450. |
| 1:1 | The toolbar showed 100% and the remote display stayed 1600×900. |
| X11 authorization | The desktop owner received a local approval prompt. Accepting it started the session. Pressing Stop sharing ended the server process. |
| Installed viewer handoff | A mock handler received only `com.realvnc.vncviewer.connect://win-pc.example.com:5901`. |
| Packaging | Both extracted launchers ran. GTK desktop files validated, package checksums matched and the linked libraries resolved. A second build in a separate directory produced identical package bytes with the same toolchain. |

## Before deploying to the company LAN

1. Use a test Kali amd64 desktop to check local package dependencies. Run the programs as an ordinary user.
2. For the Windows PC with classic VNC authentication, confirm the expected login mode and use the dedicated VNC password. For a Windows RealVNC SystemAuth PC, use an authorized installed RealVNC viewer and check its direct LAN licensing.
3. For incoming domain access to Kali, confirm the exact identity with `getent passwd` and test with a permitted account on your existing PAM domain configuration.
4. On the sharing computer, observe the local approval, mouse mapping and screen resolution, then click Stop sharing. Check that reconnecting is no longer possible.

## Outside the test environment

A real Kali installation, Active Directory, Windows, proprietary RealVNC Viewer and Server, and a live Wayland desktop were unavailable. The simulated account checks validate the protocol and PAM integration only. The official external viewer and its licensing must be checked on your network. No application or service was installed on a company machine.
