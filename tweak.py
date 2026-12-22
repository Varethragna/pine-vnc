# Pine changes for UI trust prompts and PAM lifecycle. No protocol changes.
from pathlib import Path
r=Path('vendor/tigervnc-1.16.2/common/rfb')
def edit(f,src,dst):
 p=r/f
 s=p.read_text()
 notice="// Modified by Pine VNC on 2026-12-22. See tweak.py for the changes."
 if dst not in s:
  if src not in s: raise RuntimeError(f"Unexpected upstream code in {f}")
  s=s.replace(src,dst,1)
 if notice not in s:
  s=notice+"\n"+s
 if s!=p.read_text(): p.write_text(s)
edit("UnixPasswordValidator.cxx","pam_authenticate(pamh, 0)","pam_authenticate(pamh, PAM_DISALLOW_NULL_AUTHTOK)")
edit("UnixPasswordValidator.cxx","  return true;\nerror:","  pam_end(pamh, PAM_SUCCESS);\n  return true;\nerror:")
edit("CSecurityRSAAES.cxx","  if (!cc->showMsgBox(",'''  // Pine VNC: retain the conventional short RFB fingerprint and pin all 256 bits.
  struct sha256_ctx strong;
  sha256_init(&strong);
  sha256_update(&strong, 4, lenServerKey);
  sha256_update(&strong, serverKey.size, serverKeyN);
  sha256_update(&strong, serverKey.size, serverKeyE);
  uint8_t digest[32];
  sha256_digest(&strong, sizeof(digest), digest);
  text += "\\nSHA256=";
  for (auto v : digest) text += core::format("%02x", v);
  if (!cc->showMsgBox(''')
edit("CSecurityRSAAES.cxx","  raos->writeBytes((const uint8_t*)password.data(), password.size());\n  raos->flush();\n}","  raos->writeBytes((const uint8_t*)password.data(), password.size());\n  raos->flush();\n  explicit_bzero(password.data(), password.size());\n}")
edit("CSecurityVncAuth.cxx","  // Return the response","  explicit_bzero(passwd.data(), passwd.size());\n  explicit_bzero(key, sizeof(key));\n  // Return the response")
edit("SSecurityRSAAES.cxx","  if (!valid->validate(sc, username, password, msg)) {","  bool allowed = valid->validate(sc, username, password, msg);\n  explicit_bzero(password, sizeof(password));\n  if (!allowed) {")
edit("CConnection.h", "    void refreshFramebuffer();", "    void refreshFramebuffer();\n    void flushForPaint() { decoder.flush(); }")
edit("../../unix/w0vncserver/portals/RemoteDesktop.cxx","  default:\n    assert(false);\n  }", "  default:\n    return -1;\n  }")
edit("../../unix/w0vncserver/portals/RemoteDesktop.cxx","  button = getInputCode(button);", "  button = getInputCode(button);\n  if (button < 0) return;")
