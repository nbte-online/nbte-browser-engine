# Third-party software in the engine binary

The files in this repository are our port and are under the MIT license (`LICENSE`). The engine binary published in
the releases links these libraries statically. Each keeps its own license:

| Library | Version | License | Source |
|---|---|---|---|
| Qt qtbase | 5.15.16 | LGPL-3.0 | download.qt.io (exact URL and sha256 in `build.sh`, stage fetch) |
| QtWebKit | 5.212 | LGPL-2.1, BSD | github.com/qtwebkit/qtwebkit |
| LLVM libc++, libc++abi, libunwind, compiler-rt | 21.1.8 | Apache-2.0 with LLVM exception | github.com/llvm/llvm-project |
| ICU | 74.2 | Unicode license | github.com/unicode-org/icu |
| OpenSSL | 1.1.1w | OpenSSL and SSLeay license | github.com/openssl/openssl |
| libxml2 | 2.9.14 | MIT | download.gnome.org |
| FreeType, libpng, libjpeg, PCRE2, SQLite (bundled in Qt / QtWebKit) | as bundled | FTL, libpng, IJG, BSD, public domain | inside the Qt and QtWebKit tarballs |

This product includes software developed by the OpenSSL Project for use in the OpenSSL Toolkit
(http://www.openssl.org/), and cryptographic software written by Eric Young (eay@cryptsoft.com).

**LGPL: the corresponding source** is the upstream tarballs named in `build.sh` (checked by sha256), the edits in
`patches/`, and the rest of this repository. `build.sh` plus `shell/` rebuild the same binary, so you can relink it
against a changed Qt or QtWebKit.

The firmware libraries of the head unit (libc, libm, libsocket and others) are not here and not in the release.
The build makes link stubs from copies you take from your own unit (`fwlibs/`); the real ones load on the unit.

`netsurf-qnx/include/` also carries the public headers of expat (MIT) and zlib (zlib license) with their notices.
