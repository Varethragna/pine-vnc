# Pine VNC 1.0.0 for Kali Linux

Two independent applications for a current x86-64 Kali desktop. The viewer connects to a computer that already runs a VNC server. Install the server on Kali only when you want to let someone see or control **your current Kali desktop**. Both applications use native GTK 3 and include their own TigerVNC 1.16.2 protocol components. Neither needs a separate TigerVNC application, a Pine account or a cloud connection.

## Connect to your Windows PCs

Find out which sign-in method that PC uses. The viewer starts in encrypted account mode. Enter a DNS name or IP address in **Computer**, with the TCP port in **Port**. The usual port is 5900.

| What the server asks for | Select in Pine VNC Viewer | What to enter |
| --- | --- | --- |
| Windows RealVNC System Authentication | **RealVNC · installed app** | Confirm that the registered app is the official RealVNC Viewer. Sign in there with `DOMAIN\username` and your domain password. |
| Same, if no RealVNC link handler is installed | **RealVNC Classic v7 · choose executable** | Choose the official installed Linux v7 viewer binary. Pine passes the host, port and `-Scaling=AspectFit`. Enter your login in RealVNC. |
| Compatible encrypted RA2-256 or RA2 account login, including Pine Server | **Domain / system · encrypted** | Enter `EXAMPLE` in Domain and `alex` in Account to send `EXAMPLE\alex`. For `alex@example.com`, enter the whole name in Account and leave Domain empty. |
| Dedicated VNC password with encrypted RA2 | **VNC password · encrypted** | Enter only the dedicated VNC password when prompted. |
| Classic VNC password, including a PC that already works with Remmina VNC password mode | **VNC password · legacy** | Use only on a trusted, isolated network or protected tunnel. The desktop traffic is unencrypted and classic VNC uses only the first eight password bytes. Never enter a domain password here. |

**Windows compatibility matters.** RealVNC documents VncAuth as its only authentication scheme for direct third-party viewers. A Windows PC configured for RealVNC SystemAuth may therefore require the official viewer. Pine can launch it, and its sign-in, security and display settings apply in that window. RealVNC software and licenses are separate and are not in this bundle. The company installation must already allow direct connections and be licensed for offline use as applicable. Neither the Kali server package nor a Kali domain join will add an authentication method to an existing Windows server.

The native viewer sends an account name and password over RA2-256 or RA2. It does not do integrated Windows single sign-on, smart cards, MFA prompts or other proprietary methods. An unsupported security mode stops the connection. Do not weaken the Windows server security policy to work around this.

For a first native encrypted connection, independently compare the displayed server fingerprint with the server operator before trusting the key. Pine saves the key fingerprint after login. It has no password vault. If a server key changes, check with the administrator first. See the key notes below.

## Install offline

On the Kali system, open a terminal in the directory with the downloaded files. For the ZIP, extract it first, enter the top-level Pine VNC folder and run the optional transfer check.

```sh
dpkg --print-architecture
sha256sum -c SHA256SUMS
```

The architecture must be `amd64`. The checksum list is in the ZIP. It checks for damaged or changed transfers. These local packages have no distribution signature.

Choose the package you need. The first command installs the viewer. The second installs the server. Run either or both.

```sh
sudo apt install ./pine-vnc-viewer_1.0.0_amd64.deb
sudo apt install ./pine-vnc-server_1.0.0_amd64.deb
```

APT can use locally installed dependencies and the package cache. To see missing dependencies before an offline install, run `apt-get -s install ./pine-vnc-viewer_1.0.0_amd64.deb` or substitute the server filename. If packages are missing, use your company's matching Kali mirror or bring those dependencies from a trusted installation source for the same Kali release and architecture. Avoid mixing Debian and Kali repositories. The ZIP includes the two apps and source, not a full Kali package mirror. Run `dpkg-deb -f ./pine-vnc-server_1.0.0_amd64.deb Depends` for the exact dependency list.

Start either app from the desktop menu or run one of these commands **as your normal desktop account**.

```sh
pine-vnc-viewer
pine-vnc-viewer pc01.example.com 5900
pine-vnc-server
```

## Fit the picture

**Fit** starts on. Pine scales a large desktop down to fit, preserves its aspect ratio and maps the mouse to the original pixel coordinates. Empty margins are normal when the two screens have different proportions. Toggle **Fit** off for 1:1 with scrolling. **F11** toggles fullscreen. **View only** blocks keyboard and mouse input. The **Ctrl Alt Del** button sends the key combination if the server allows it. Pine never sends a remote resize request. Display settings for an external RealVNC window are controlled by that viewer.

## Allow access to Kali

1. Log in to the Kali desktop that you intend to share. Confirm that Kali can resolve the allowed account, for example with `getent passwd 'alex@example.com'`. A local account can be used for an initial test.
2. For Active Directory, Kali must already resolve the account and validate it through PAM using a working setup such as SSSD or Winbind. The domain controller, company DNS and time service normally need to be reachable on the LAN. Internet access is separate. Pine does not join a domain or configure SSSD. Name resolution alone does not prove that PAM will approve the login.
3. Open **Pine VNC Server**. The default address `127.0.0.1` allows connections only from the same computer. For another PC, choose the Kali LAN address in **Listen on**, for example `192.168.1.20`. Limit inbound TCP 5900 to approved clients with your existing firewall. Do not forward it to the internet.
4. Set **Allowed account** to one exact login as recognized by Kali. Keep the default only if the current user is the intended account. Wildcards, lists and root logins are blocked. Choose **View only** if appropriate. Click **Start sharing**. Share the server's fingerprint with the connecting operator over a trusted channel.
5. From the viewer use **Domain / system · encrypted** with exactly that account, including case and name format. On X11, the local user has 30 seconds to accept the connection after authentication. On Wayland, grant any desktop portal permissions requested. Starting sharing on Wayland authorizes the selected user while it runs, without the X11 per-connection approval dialog.
6. Choose **Stop sharing** or close the server window when finished. Installation does not open a listener. No autostart service, firewall change or permanent login is installed.

The server shares the logged-in user's existing session and access rights. It does not start a fresh desktop for the connecting user. It accepts a single client at a time with RA2-256 or RA2 and requires a username. The connection idle timeout is 15 minutes. The listener stays on until stopped. Clipboard transfer and remote resolution changes are unavailable. Wayland needs an appropriate compositor or a working screen-sharing portal and PipeWire. X11 is the tested backend.

The server installs `/etc/pam.d/pine-vnc` which includes the system authentication and account policies. It runs without root privileges. Local password authentication for a different local user may be restricted by PAM. A successful local login can still be denied if the service is excluded by a domain access policy or if it requires additional prompts.

## Server identity and removal

By default the server private key is stored in `~/.config/pine-vnc/server.pem` with mode 0600. Protect that file. The viewer stores one SHA-256 pin per exact endpoint. Both apps honor XDG_CONFIG_HOME. After a confirmed, authorized server key replacement, archive just that endpoint's old pin, then compare the new fingerprint independently. Replace the example hostname and port with the exact text used in Pine. Use `[IPv6]::port` for IPv6.

```sh
dir="${XDG_CONFIG_HOME:-$HOME/.config}/pine-vnc"
id=$(printf '%s' 'pc01.example.com::5900' | sha256sum | cut -d ' ' -f1)
mv -i "$dir/host-$id" "$dir/host-$id.previous"
```

Close the apps first. To uninstall both, use `sudo apt purge pine-vnc-viewer pine-vnc-server`. Omit the package you want to keep. Per-user keys and saved server fingerprints remain in the user's configuration directory.

## Test scope and references

Built on Debian 13 amd64 for modern Kali desktop systems. Tests used two virtual X11 displays, a simulated PAM account with a domain-qualified name and a separate classic VNC server. The installed-app launch was tested with a local URI handler. A live Windows RealVNC installation, real AD, the official viewer, a physical Kali desktop and a Wayland session were unavailable for end-to-end testing. Try a test workstation before wider deployment.

- [RealVNC Server authentication and supported viewers](https://help.realvnc.com/hc/en-us/articles/360002251297-RealVNC-Server-Parameter-Reference)
- [RealVNC direct connection links](https://help.realvnc.com/hc/en-us/articles/6449870411037-Can-I-launch-RealVNC-Viewer-from-a-link-on-a-web-page-or-program-using-URIs)
- [RealVNC Classic scaling](https://help.realvnc.com/hc/en-us/articles/360002254618-RealVNC-Viewer-Parameter-Reference-Classic-v7-x)
- [TigerVNC](https://tigervnc.org/)
