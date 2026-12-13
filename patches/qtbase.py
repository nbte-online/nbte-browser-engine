"""qtbase.py SRC - source edits for Qt 5.15 qtbase on QNX 6.5 with libc++ built without localization. Idempotent.
Run with python3 -I (the sources are downloaded data)."""
import sys, os
src = sys.argv[1]

def edit(rel, old, new):
    p = os.path.join(src, rel)
    s = open(p, encoding="utf-8").read()
    if new in s:
        return
    if old not in s:
        sys.exit("patch target not found in %s: %r" % (rel, old[:60]))
    open(p, "w", encoding="utf-8").write(s.replace(old, new, 1))
    print("patched", rel)

# libc++ here has no std::locale: ASCII tolower is what classic() gives anyway
edit("src/3rdparty/double-conversion/double-conversion.cc",
     """  static const std::ctype<char>& cType =
      std::use_facet<std::ctype<char> >(std::locale::classic());
  return cType.tolower(ch);""",
     """  return (ch >= 'A' && ch <= 'Z') ? (char)(ch - 'A' + 'a') : ch;   /* QNX 6.5 port: no std::locale */""")

# same libc++ limit: digits in the C locale
edit("src/network/ssl/qasn1element.cpp",
     """    const std::locale localeC;
    for (char v : asnString) {
        if (!std::isdigit(v, localeC))""",
     """    for (char v : asnString) {
        if (v < '0' || v > '9')   /* QNX 6.5 port: no std::locale */""")

# pixman/qdrawhelper NEON .S are GNU-as dialect that clang's assembler rejects, and the host as cannot do ARM:
# use the C/intrinsics NEON paths only
edit("src/gui/painting/painting.pri",
     """!macos:!android:!uikit:!win32:!integrity:!contains(QT_ARCH, "arm64") {
    NEON_ASM +=""",
     """!macos:!android:!uikit:!win32:!integrity:!qnx:!contains(QT_ARCH, "arm64") {
    NEON_ASM +=""")

# Qt's QNX QPA needs the QNX 6.6+ Screen headers; on 6.5 we bring our own platform plugin
edit("src/plugins/platforms/platforms.pro", "qnx {\n    SUBDIRS += qnx", "false:qnx {   # QNX 6.5 port: no Screen 6.6 headers, own QPA\n    SUBDIRS += qnx")
