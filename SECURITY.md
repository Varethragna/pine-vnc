# Security and privacy

Pine VNC is a preview release. It has not had an independent security audit. Evaluate it with a test account on an authorized, isolated network first.

- Compare a new server fingerprint with the operator using a trusted channel. Investigate unexpected changes before reconnecting.
- Use only a dedicated VNC password with legacy VncAuth. A domain password belongs in an encrypted account session or the appropriate official viewer.
- Select the intended address and restrict the port to authorized clients. Share the desktop only for as long as needed. The connecting operator has the rights of the person whose desktop is shared.
- Protect your private key in the Pine configuration directory. Never attach credentials, key files, internal network details or unredacted logs to an issue.
- The build embeds TigerVNC code. System updates to a separate TigerVNC package do not update this copy. Maintainers should review upstream releases and rebuild the project when relevant fixes are available.

## Reporting a security issue

Use the repository's private vulnerability reporting option if enabled. If a private channel is unavailable, open an issue requesting one. Please keep sensitive technical details and identifying information out of public issues.
