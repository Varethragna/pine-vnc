# Contributing to Pine VNC

## Report compatibility

Open a [compatibility report](https://github.com/Varethragna/pine-vnc/issues/new?template=compatibility.md). Include the distribution, desktop environment, X11 or Wayland session, server version, authentication mode and steps to reproduce. Describe the expected and observed behavior. Redact hostnames, usernames and network addresses.

For security concerns, follow [SECURITY.md](SECURITY.md). Keep credentials, private keys and session recordings out of public issues.

## Submit a change

1. Build a clean checkout using [BUILD.md](BUILD.md).
2. Keep changes focused. For TigerVNC changes, update the patch script and preserve the original source archive.
3. Run `bash rebuild.sh` in a fresh checkout with your changes. The script runs the package verifier. For interactive changes, test the affected flow on an authorized desktop and record the session type.
4. In your pull request, explain the user-visible change, checks performed and any limitations. For UI changes, include a screenshot with sample data.
