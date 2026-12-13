#!/usr/bin/env bash
# build.sh - cross-build of QtWebKit 5.212 (Qt 5.15 qtbase, offscreen) for QNX 6.5 ARMv7 (NBT Evo), the stronger
# engine behind apps/browser. Upstream sources are fetched by sha256 (stage fetch); this repository holds only our port.
#
#   ./build.sh [STAGE...]     run the given stages, default: all that are not done yet
#   ./build.sh --status       what is done, what is next
#   ./build.sh --redo STAGE   forget that STAGE is done and run it again
#
# Stages (each one leaves state/<stage>.done; a failed stage leaves its log in logs/<stage>.log):
#   tools     cmake + ninja from nixpkgs (GC roots in tools/), like sdk/nbte/c/.toolchain
#   fetch     source tarballs with sha256 check into dl/, unpacked into src/
#   sysroot   sysroot/: the C headers of the NetSurf port (netsurf-qnx/include) + crt0 + stub firmware libs
#   libcxx    static libc++ / libc++abi / libunwind (LLVM 21) for armv7 QNX 6.5 against sysroot/ (the firmware has
#             only a GCC 4.4-era libstdc++.so.6 without a C++11 runtime, so the C++ runtime is linked in statically)
#   cxxprobe  a C++17 test program (threads, exceptions, iostream) linked against it, run in the emulator guest
#   icu       ICU 74 static (the firmware's ICU 46 is too old for WebKit), cross-built with a host ICU for tools
#   qtbase    Qt 5.15 qtbase: -xplatform for QNX 6.5 via a mkspec in qt-mkspec/, -static, offscreen/minimal QPA,
#             no OpenGL, no dbus; QtCore/QtGui/QtNetwork/QtWidgets
#   qtwebkit  QtWebKit 5.212 with CMake: PORT=Qt, ENABLE_JIT=OFF (CLoop), no video, no WebKit2, static
#   shell     shell/: our engine program: QWebPage rendered into a QImage and written to the
#             same shm frame / input files as NetSurf (br_core.h contract), so apps/browser runs it unchanged
# Stages after the first failing one are not run; fix, then run the script again: it resumes there.
#
# Where it stands (2026-12-11, evening): everything up to icu is done. ICU 74.2 static (libsicu*.a) passes
# probe/icuprobe.cpp and probe/fpprobe.cpp in the guest (uk case mapping, word breaks, collation, Europe/Kyiv offsets;
# getRawOffset() follows the guest clock). out/bin/qnx-cc, qnx-c++ are the cross compilers for configure/qmake.
# probe/cxxprobe.cpp (threads, mutex/condvar/timed_mutex, exceptions incl. rethrow, thread_local, static init,
# string/map/function/shared_ptr, steady_clock) passes in the emulator guest: probe/run.sh out/cxxprobe/cxxprobe.
# What it took: qnx-include/ (C99/POSIX headers over the NetSurf set, ABI measured in the guest: probe/abi.txt,
# probe/errs.txt), extern "C" around every C header, the unwrapped clang, -femulated-tls (no ELF TLS on QNX 6.5),
# libc++ without localization (no locale_t), and qrt_dl_iterate_phdr (the firmware reports a wrong dlpi_addr for
# the executable, so libunwind could not find .ARM.exidx). Next: icu, then qtbase (Qt 5.15 still has Q_OS_QNX code).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
# LLVM 21 from nix: nix build --out-link toolchain/clang nixpkgs#llvmPackages_21.clang (same for lld, llvm)
TC="${NBTE_TOOLCHAIN:-$HERE/toolchain}"
# the nix cc-wrapper adds macOS flags and libSystem headers (-idirafter): use the clang it wraps
CLANG_REAL="$(cat "$TC/clang/nix-support/orig-cc")/bin"
CLANG="$CLANG_REAL/clang"
CLANGXX="$CLANG_REAL/clang++"
LLVM_BIN="$TC/llvm/bin"
LLD="$TC/lld/bin/ld.lld"
NIX=/nix/var/nix/profiles/default/bin/nix
TARGET=armv7-unknown-nto-qnx6.5.0eabi
ARCH_FLAGS="--target=armv7-none-eabi -mcpu=cortex-a15 -mfloat-abi=softfp -mfpu=neon -mno-unaligned-access -fPIC -femulated-tls"
# -femulated-tls: QNX 6.5 has no ELF TLS (no __tls_get_addr); thread_local goes through __emutls_get_address (qnxrt)
STAGES=(tools fetch sysroot headers libcxx builtins qnxrt cxxprobe icu openssl libxml2 qtbase qtwebkit shell)
mkdir -p "$HERE"/{dl,src,state,logs,tools,sysroot,out}

# name|url|sha256 (sha256 filled on the first successful download: pinned in state/sha256.txt from then on)
QTWK_TAG=qtwebkit-5.212.0-alpha4
SOURCES=(
  "qtbase|https://download.qt.io/archive/qt/5.15/5.15.16/submodules/qtbase-everywhere-opensource-src-5.15.16.tar.xz"
  "qtwebkit|https://github.com/qtwebkit/qtwebkit/releases/download/$QTWK_TAG/$QTWK_TAG.tar.xz"
  "llvm|https://github.com/llvm/llvm-project/releases/download/llvmorg-21.1.8/llvm-project-21.1.8.src.tar.xz"
  "icu|https://github.com/unicode-org/icu/releases/download/release-74-2/icu4c-74_2-src.tgz"
  "openssl|https://github.com/openssl/openssl/releases/download/OpenSSL_1_1_1w/openssl-1.1.1w.tar.gz"
  "libxml2|https://download.gnome.org/sources/libxml2/2.9/libxml2-2.9.14.tar.xz"
)

log() { echo "[$(date +%H:%M:%S)] $*"; }
done_mark() { touch "$HERE/state/$1.done"; }
is_done() { [[ -f "$HERE/state/$1.done" ]]; }

stage_tools() {
    for p in cmake ninja; do
        [[ -x "$HERE/tools/$p/bin/$p" ]] || "$NIX" build --out-link "$HERE/tools/$p" "nixpkgs#$p"
    done
    "$HERE/tools/cmake/bin/cmake" --version | head -1
    "$HERE/tools/ninja/bin/ninja" --version
}

stage_fetch() {
    local pins="$HERE/state/sha256.txt"
    touch "$pins"
    for entry in "${SOURCES[@]}"; do
        local name=${entry%%|*} url=${entry#*|}
        local file="$HERE/dl/$(basename "$url")"
        if [[ ! -f "$file" ]]; then
            curl -fL --retry 3 -o "$file.part" "$url"
            mv "$file.part" "$file"
        fi
        local sum; sum=$(shasum -a 256 "$file" | cut -d' ' -f1)
        local pinned; pinned=$(awk -v n="$name" '$1==n{print $2}' "$pins")
        if [[ -z "$pinned" ]]; then echo "$name $sum" >> "$pins"
        elif [[ "$pinned" != "$sum" ]]; then echo "sha256 mismatch for $file" >&2; return 1; fi
        if [[ ! -d "$HERE/src/$name" ]]; then
            mkdir -p "$HERE/src/$name.tmp"
            tar -xf "$file" -C "$HERE/src/$name.tmp" --strip-components 1
            mv "$HERE/src/$name.tmp" "$HERE/src/$name"
        fi
        log "$name ready ($sum)"
    done
}

c_linkage() {      # wrap a plain C header in extern "C" for C++
    { printf '#ifdef __cplusplus\nextern "C" {\n#endif\n'; cat "$1"; printf '\n#ifdef __cplusplus\n}\n#endif\n'; } > "$1.tmp"
    mv "$1.tmp" "$1"
}

stage_headers() {   # qnx-include over the sysroot; safe to rerun: does not touch libc++/ICU/OpenSSL installs
    (cd "$HERE/qnx-include" && find . -name '*.h') | while read -r f; do
        mkdir -p "$(dirname "$HERE/sysroot/usr/include/$f")"
        cp "$HERE/qnx-include/$f" "$HERE/sysroot/usr/include/$f"
        c_linkage "$HERE/sysroot/usr/include/$f"
    done
}

stage_sysroot() {
    local inc="$HERE/netsurf-qnx/include"
    [[ -d "$inc" ]] || { echo "missing $inc (the NetSurf port's QNX headers)" >&2; return 1; }
    rm -rf "$HERE/sysroot/usr"
    mkdir -p "$HERE/sysroot/usr/include" "$HERE/sysroot/usr/lib"
    cp -R "$inc"/. "$HERE/sysroot/usr/include/"
    mkdir -p "$HERE/sysroot/usr/include/_ns"          # the NetSurf set, for the qnx-include files that extend it
    cp "$inc"/*.h "$HERE/sysroot/usr/include/_ns/"
    # the C headers are plain C: give every one of them C linkage for C++ (zlib/expat do it themselves)
    find "$HERE/sysroot/usr/include" -name '*.h' ! -name 'zlib.h' ! -name 'zconf.h' ! -name 'expat*.h' | while read -r h; do
        c_linkage "$h"
    done
    stage_headers
    cp "$HERE/netsurf-qnx/crt0.S" "$HERE/sysroot/usr/lib/"
    # the bare-metal driver (--target=armv7-none-eabi) looks in <sysroot>/include and <sysroot>/lib
    ln -sfn usr/include "$HERE/sysroot/include"
    ln -sfn usr/lib "$HERE/sysroot/lib"
    ls "$HERE/sysroot/usr/lib"
}

cmake_cross() {     # BUILD_DIR SRC_DIR ARGS...
    local build=$1 srcdir=$2; shift 2
    "$HERE/tools/cmake/bin/cmake" -G Ninja -S "$srcdir" -B "$build" \
        -DCMAKE_MAKE_PROGRAM="$HERE/tools/ninja/bin/ninja" \
        -DCMAKE_SYSTEM_NAME=QNX -DCMAKE_SYSTEM_PROCESSOR=armv7 \
        -DCMAKE_C_COMPILER="$CLANG" -DCMAKE_CXX_COMPILER="$CLANGXX" -DCMAKE_ASM_COMPILER="$CLANG" \
        -DCMAKE_C_COMPILER_TARGET=armv7-none-eabi -DCMAKE_CXX_COMPILER_TARGET=armv7-none-eabi -DCMAKE_ASM_COMPILER_TARGET=armv7-none-eabi \
        -DCMAKE_ASM_FLAGS="$ARCH_FLAGS" \
        -DCMAKE_AR="$LLVM_BIN/llvm-ar" -DCMAKE_RANLIB="$LLVM_BIN/llvm-ranlib" \
        -DCMAKE_SYSROOT="$HERE/sysroot" -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
        -DCMAKE_C_FLAGS="$ARCH_FLAGS -D__QNX__ -D__QNXNTO__ -D__ARMEL__" \
        -DCMAKE_CXX_FLAGS="$ARCH_FLAGS -D__QNX__ -D__QNXNTO__ -D__ARMEL__" \
        -DCMAKE_BUILD_TYPE=MinSizeRel "$@"
}

stage_libcxx() {
    local b="$HERE/out/build-runtimes"
    cmake_cross "$b" "$HERE/src/llvm/runtimes" \
        -DLLVM_ENABLE_RUNTIMES="libunwind;libcxxabi;libcxx" \
        -DCMAKE_INSTALL_PREFIX="$HERE/sysroot/usr" \
        -DLIBCXX_ENABLE_SHARED=OFF -DLIBCXXABI_ENABLE_SHARED=OFF -DLIBUNWIND_ENABLE_SHARED=OFF \
        -DLIBCXX_ENABLE_STATIC_ABI_LIBRARY=ON -DLIBCXXABI_USE_LLVM_UNWINDER=ON \
        -DLIBCXX_ENABLE_LOCALIZATION=OFF -DLIBCXX_ENABLE_WIDE_CHARACTERS=ON -DLIBCXX_ENABLE_FILESYSTEM=OFF \
        -DLIBCXX_HAS_PTHREAD_API=ON -DLIBCXXABI_HAS_PTHREAD_API=ON -DLIBCXX_INCLUDE_BENCHMARKS=OFF \
        -DLIBCXX_INCLUDE_TESTS=OFF -DLIBCXXABI_INCLUDE_TESTS=OFF -DLIBUNWIND_INCLUDE_TESTS=OFF \
        -DLIBUNWIND_ADDITIONAL_COMPILE_FLAGS=-Ddl_iterate_phdr=qrt_dl_iterate_phdr
    "$HERE/tools/ninja/bin/ninja" -C "$b" install
}

stage_builtins() {  # compiler-rt builtins: 64-bit int <-> float helpers etc. the firmware libc does not export
    local b="$HERE/out/build-builtins"
    cmake_cross "$b" "$HERE/src/llvm/compiler-rt/lib/builtins" \
        -DCOMPILER_RT_BAREMETAL_BUILD=ON -DCOMPILER_RT_DEFAULT_TARGET_ONLY=ON -DCOMPILER_RT_BUILD_BUILTINS=ON \
        -DCOMPILER_RT_OS_DIR=. -DCMAKE_INSTALL_PREFIX="$HERE/out/builtins" -DLLVM_CMAKE_DIR="$HERE/src/llvm/llvm/cmake/modules"
    "$HERE/tools/ninja/bin/ninja" -C "$b" install
    cp "$(find "$HERE/out/builtins" -name 'libclang_rt.builtins*.a' | head -1)" "$HERE/sysroot/usr/lib/libclang_rt.builtins.a"
}

QNXLIBS="${QNXLIBS:-$HERE/fwlibs}"      # firmware libraries copied from your own unit (never published)
CXXFLAGS_QNX=($ARCH_FLAGS --sysroot="$HERE/sysroot" -D__QNX__ -D__QNXNTO__ -D__ARMEL__ -nostdinc++
              -isystem "$HERE/sysroot/usr/include/c++/v1" -std=c++17 -O2)

stage_qnxrt() {     # crt0.o + libqnxrt.a (constructors, __dso_handle, emulated TLS) + link stubs of the firmware libs
    local o="$HERE/out/qnxrt"; mkdir -p "$o" "$HERE/sysroot/usr/lib/stubs"
    "$CLANG" $ARCH_FLAGS -c "$HERE/qnxrt/crt0.S" -o "$HERE/sysroot/usr/lib/crt0.o"
    "$CLANG" $ARCH_FLAGS --sysroot="$HERE/sysroot" -O2 -c "$HERE/qnxrt/rt.c" -o "$o/rt.o"
    "$CLANG" $ARCH_FLAGS --sysroot="$HERE/sysroot" -O2 -c "$HERE/src/llvm/compiler-rt/lib/builtins/emutls.c" -o "$o/emutls.o"
    rm -f "$HERE/sysroot/usr/lib/libqnxrt.a"
    "$LLVM_BIN/llvm-ar" rcs "$HERE/sysroot/usr/lib/libqnxrt.a" "$o/rt.o" "$o/emutls.o"
    qnxdns
    for lib in libc.so.3 libm.so.2 libsocket.so.3 libz.so.2; do
        python3 -I "$HERE/qnxrt/mkstubs.py" "$QNXLIBS/$lib" "$HERE/sysroot/usr/lib/stubs/$lib" "$CLANG" "$LLD"
    done
    # GPU: EGL + GLES2 + Screen from the emulator guest's /lib (fwlibs/, local only); Qt links -lEGL -lGLESv2
    for lib in libEGL.so.1 libGLESv2.so.1 libscreen.so.1; do
        [[ -f $HERE/fwlibs/$lib ]] && python3 -I "$HERE/qnxrt/mkstubs.py" "$HERE/fwlibs/$lib" "$HERE/sysroot/usr/lib/stubs/$lib" "$CLANG" "$LLD"
    done
    # -lNAME for configure tests and qmake: libNAME.so -> the stub (the real one is on the unit)
    for st in "$HERE/sysroot/usr/lib/stubs"/lib*.so.[0-9]; do
        ln -sf "stubs/$(basename "$st")" "$HERE/sysroot/usr/lib/$(basename "${st%.so.*}").so"
    done
    mkdir -p "$HERE/out/bin"
    for cxx in 0 1; do
        local name=qnx-cc; ((cxx)) && name=qnx-c++
        sed -e "s|@CXX@|$cxx|; s|@SYSROOT@|$HERE/sysroot|; s|@ARCH@|$ARCH_FLAGS|; s|@CLANG@|$CLANG|" \
            -e "s|@CLANGXX@|$CLANGXX|; s|@QB@|$HERE/out/bin|" "$HERE/qnxrt/qnx-cc.in" > "$HERE/out/bin/$name"
        chmod +x "$HERE/out/bin/$name"
    done
    printf '#!/bin/sh\nexec "%s" "$@" --target2=got-rel\n' "$LLD" > "$HERE/out/bin/qnx-ld"; chmod +x "$HERE/out/bin/qnx-ld"
    ln -sf "$LLVM_BIN/llvm-ar" "$HERE/out/bin/qnx-ar"; ln -sf "$LLVM_BIN/llvm-ranlib" "$HERE/out/bin/qnx-ranlib"
    ln -sf "$LLVM_BIN/llvm-strip" "$HERE/out/bin/qnx-strip"
}

qnx_cxx_link() {    # OUT OBJ... : a QNX executable with the static C++ runtime
    local out=$1; shift
    local L="$HERE/sysroot/usr/lib"
    "$LLD" -m armelf --dynamic-linker /usr/lib/ldqnx.so.2 --hash-style=sysv -z max-page-size=0x1000 \
        --image-base=0x100000 -e _start --gc-sections --as-needed --no-dependent-libraries -o "$out" "$L/crt0.o" "$@" \
        "$L/libc++.a" "$L/libc++abi.a" "$L/libunwind.a" "$L/libqnxrt.a" "$L/libclang_rt.builtins.a" \
        "$L/stubs/libm.so.2" "$L/stubs/libsocket.so.3" "$L/stubs/libc.so.3"
}

stage_cxxprobe() {  # C++17 test program, built here; run it in the emulator with probe/run.sh cxxprobe
    local o="$HERE/out/cxxprobe"; mkdir -p "$o"
    "$CLANGXX" "${CXXFLAGS_QNX[@]}" -c "$HERE/probe/cxxprobe.cpp" -o "$o/cxxprobe.o"
    qnx_cxx_link "$o/cxxprobe" "$o/cxxprobe.o"
    ls -l "$o/cxxprobe"
}

QB="$HERE/out/bin"
HOSTCC="$TC/clang/bin/clang"; HOSTCXX="$TC/clang/bin/clang++"
NPROC=$(sysctl -n hw.ncpu)

stage_icu() {       # host ICU (data tools) first, then the cross build: static libs + data in libicudata.a
    local src="$HERE/src/icu/source" h="$HERE/out/icu-host" c="$HERE/out/icu-qnx"
    if [[ ! -x $h/bin/icupkg ]]; then
        mkdir -p "$h"; (cd "$h" && CC="$HOSTCC" CXX="$HOSTCXX" "$src/configure" --disable-tests --disable-samples \
            --disable-extras --enable-static --disable-shared && make -j"$NPROC")
    fi
    sed -i '' 's/-E -Wp,-MM/-MM/' "$src/config/mh-qnx"    # mh-qnx is written for qcc (gcc 2.95 -Wp syntax)
    rm -rf "$c"; mkdir -p "$c"
    (cd "$c" && CC="$QB/qnx-cc" CXX="$QB/qnx-c++" AR="$QB/qnx-ar" RANLIB="$QB/qnx-ranlib" \
        CFLAGS="-O2 -ffunction-sections -fdata-sections" CXXFLAGS="-O2 -std=c++17 -ffunction-sections -fdata-sections" \
        CPPFLAGS="-DU_HAVE_STRTOD_L=0 -DU_HAVE_XLOCALE_H=0 -DU_TIMEZONE=timezone -DU_HAVE_TIMEZONE=1" \
        "$src/configure" --host=arm-unknown-nto-qnx6.5.0eabi --build="$("$src/config.guess")" --with-cross-build="$h" \
        --enable-static --disable-shared --disable-tools --disable-tests --disable-samples --disable-extras \
        --disable-icuio --disable-layoutex --with-data-packaging=static --prefix="$HERE/sysroot/usr" \
        && make -j"$NPROC" && make install)
}

qnxdns() {          # libqnxdns.a: own getaddrinfo (the unit has no resolver config); link it before libsocket
    local o="$HERE/out/qnxrt"; mkdir -p "$o"
    "$QB/qnx-cc" -O2 -Wall -ffunction-sections -c "$HERE/qnxrt/dns.c" -o "$o/dns.o" || return 1
    rm -f "$HERE/sysroot/usr/lib/libqnxdns.a"
    "$LLVM_BIN/llvm-ar" rcs "$HERE/sysroot/usr/lib/libqnxdns.a" "$o/dns.o"
}

stage_openssl() {   # OpenSSL 1.1.1 static: what Qt 5.15 QtNetwork speaks; the firmware's libssl is too old for TLS 1.2+
    local src="$HERE/src/openssl" b="$HERE/out/openssl"
    rm -rf "$b"; cp -R "$src" "$b"
    (cd "$b" && CC="$QB/qnx-cc" AR="$QB/qnx-ar" RANLIB="$QB/qnx-ranlib" ./Configure linux-generic32 no-shared no-asm \
        no-async no-dso no-engine no-tests no-afalgeng no-ui-console -O2 -ffunction-sections -fdata-sections \
        --prefix="$HERE/sysroot/usr" --openssldir=/etc/ssl && make -j"$NPROC" build_libs && make install_dev)
}

stage_libxml2() {   # libxml2 static: WebCore's XML parser (QtWebKit requires it); no iconv/zlib/network, UTF-8/16/latin1 only
    local src="$HERE/src/libxml2" b="$HERE/out/libxml2"
    rm -rf "$b"; mkdir -p "$b"
    (cd "$b" && CC="$QB/qnx-cc" AR="$QB/qnx-ar" RANLIB="$QB/qnx-ranlib" CFLAGS="-O2 -ffunction-sections -fdata-sections" \
        "$src/configure" --host=arm-unknown-nto-qnx6.5.0eabi --prefix="$HERE/sysroot/usr" --disable-shared --enable-static \
        --without-python --without-lzma --without-zlib --without-iconv --without-icu --without-http --without-ftp \
        --without-modules --without-debug --without-catalog --without-docbook --without-legacy --without-readline \
        --without-history --without-schematron --with-threads && make -j"$NPROC" libxml2.la && make install-libLTLIBRARIES \
        install-pkgconfigDATA && make -C include install)
}

stage_qtwebkit() {  # QtWebKit 5.212 (CMake, PORT=Qt) against out/qt: static Qt5WebKit + Qt5WebKitWidgets into out/qt
    local src="$HERE/src/qtwebkit" b="$HERE/out/qtwebkit-build" S="$HERE/sysroot/usr"
    python3 -I "$HERE/patches/qtwebkit.py" "$src" || return 1
    [[ -f "$b/build.ninja" ]] || PATH="/opt/homebrew/bin:$PATH" "$HERE/tools/cmake/bin/cmake" -G Ninja -S "$src" -B "$b" \
        -DCMAKE_MAKE_PROGRAM="$HERE/tools/ninja/bin/ninja" -DCMAKE_SYSTEM_NAME=QNX -DCMAKE_SYSTEM_PROCESSOR=armv7 \
        -DCMAKE_C_COMPILER="$QB/qnx-cc" -DCMAKE_CXX_COMPILER="$QB/qnx-c++" \
        -DCMAKE_AR="$LLVM_BIN/llvm-ar" -DCMAKE_RANLIB="$LLVM_BIN/llvm-ranlib" -DCMAKE_SYSROOT="$HERE/sysroot" \
        -DCMAKE_FIND_ROOT_PATH="$HERE/sysroot;$HERE/out/qt" -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
        -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
        -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY -DCMAKE_BUILD_TYPE=MinSizeRel \
        -DCMAKE_C_FLAGS="-ffunction-sections -fdata-sections" -DCMAKE_CXX_FLAGS="-ffunction-sections -fdata-sections" \
        -DCMAKE_INSTALL_PREFIX="$HERE/out/qt" -DQt5_DIR="$HERE/out/qt/lib/cmake/Qt5" -DCMAKE_PREFIX_PATH="$HERE/out/qt" \
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DPORT=Qt -DUSE_THIN_ARCHIVES=OFF -DUSE_LINKER_VERSION_SCRIPT=OFF -DUSE_LIBHYPHEN=OFF -DUSE_LIBJPEG=OFF \
        -DUSE_WOFF2=OFF -DUSE_SYSTEM_MALLOC=ON -DUSE_GSTREAMER=OFF -DUSE_QT_MULTIMEDIA=OFF -DUSE_MEDIA_FOUNDATION=OFF \
        -DENABLE_JIT=OFF -DENABLE_VIDEO=OFF -DENABLE_WEB_AUDIO=OFF -DENABLE_WEBKIT2=OFF -DENABLE_OPENGL=OFF \
        -DENABLE_XSLT=OFF -DENABLE_GEOLOCATION=OFF -DENABLE_PRINT_SUPPORT=OFF -DENABLE_API_TESTS=OFF \
        -DENABLE_INSPECTOR_UI=OFF -DENABLE_QT_WEBCHANNEL=OFF -DENABLE_DEVICE_ORIENTATION=OFF -DENABLE_X11_TARGET=OFF \
        -DENABLE_NETSCAPE_PLUGIN_API=OFF -DENABLE_DATABASE_PROCESS=OFF -DENABLE_INDEXED_DATABASE=OFF \
        -DENABLE_SPELLCHECK=OFF -DENABLE_SAMPLING_PROFILER=OFF -DENABLE_ALLINONE_BUILD=ON -DENABLE_TOOLS=OFF \
        -DENABLE_MEDIA_SOURCE=OFF -DENABLE_LEGACY_WEB_AUDIO=OFF -DENABLE_GAMEPAD_DEPRECATED=OFF \
        -DENABLE_ACCELERATED_2D_CANVAS=OFF -DENABLE_TEST_SUPPORT=OFF \
        -DSQLITE3_SOURCE_DIR="$HERE/src/qtbase/src/3rdparty/sqlite" \
        -DQT_BUNDLED_PNG=1 -DPNG_INCLUDE_DIRS="$HERE/src/qtbase/src/3rdparty/libpng" -DPNG_LIBRARIES="$HERE/out/qt/lib/libqtlibpng.a" \
        -DQT_BUNDLED_ZLIB=1 -DZLIB_INCLUDE_DIRS="$HERE/src/qtbase/src/3rdparty/zlib/src" \
        -DICU_INCLUDE_DIR="$S/include" -DICU_LIBRARY="$S/lib/libsicuuc.a;$S/lib/libsicudata.a" -DICU_I18N_LIBRARY="$S/lib/libsicui18n.a" \
        -DLIBXML2_INCLUDE_DIR="$S/include/libxml2" -DLIBXML2_LIBRARIES="$S/lib/libxml2.a" -DLIBXML2_LIBRARY="$S/lib/libxml2.a" \
        -DPERL_EXECUTABLE=/usr/bin/perl -DRUBY_EXECUTABLE=/opt/homebrew/bin/ruby || return 1
    PATH="/opt/homebrew/bin:$PATH" "$HERE/tools/ninja/bin/ninja" -C "$b" -k 0 && "$HERE/tools/ninja/bin/ninja" -C "$b" install || return 1
    # the generated QtWebKitWidgets module file forgets that the library is static
    sed -i '' 's/^QT.webkitwidgets.module_config = v2 *$/QT.webkitwidgets.module_config = v2 staticlib/' \
        "$HERE/out/qt/mkspecs/modules/qt_lib_webkitwidgets.pri"
}

stage_qtbase() {    # Qt 5.15 qtbase, static, for QNX 6.5 with qt-mkspec/qnx65-armv7-clang; installed into out/qt
    local src="$HERE/src/qtbase" b="$HERE/out/qtbase-build" inc="$HERE/sysroot/usr/include"
    python3 -I "$HERE/patches/qtbase.py" "$src" || return 1
    rm -rf "$src/mkspecs/qnx65-armv7-clang"; cp -R "$HERE/qt-mkspec/qnx65-armv7-clang" "$src/mkspecs/"
    # Khronos headers: qtbase's copies, with a QNX Screen eglplatform.h
    for d in EGL GLES2 GLES3 KHR; do rm -rf "${inc:?}/$d"; cp -R "$src/src/3rdparty/angle/include/$d" "$inc/"; done
    cp "$HERE/qt-mkspec/khronos/eglplatform.h" "$inc/EGL/eglplatform.h"
    rm -rf "$b"; mkdir -p "$b"
    (cd "$b" && QNX65_BIN="$QB" "$src/configure" -xplatform qnx65-armv7-clang -prefix "$HERE/out/qt" \
        -static -release -opensource -confirm-license -c++std c++17 -nomake examples -nomake tests \
        -opengl es2 -qpa offscreen -openssl-linked -I "$inc" -L "$HERE/sysroot/usr/lib" \
        -no-dbus -no-glib -no-icu -no-fontconfig -no-slog2 -no-pps -no-imf -no-lgmon \
        -no-xcb -no-eglfs -no-linuxfb -no-evdev -no-libinput -no-mtdev -no-tslib -no-gif -no-cups -no-sql-sqlite \
        -qt-zlib -qt-pcre -qt-harfbuzz -qt-freetype -qt-libpng -qt-libjpeg -no-feature-sharedmemory \
        -no-feature-systemsemaphore -no-feature-process -no-feature-dnslookup -no-feature-sctp \
        -no-feature-vnc \
        -verbose && QNX65_BIN="$QB" make -j"$NPROC" && make install)
}

stage_todo() {      # the stages after libcxx are designed (header) but not scripted yet
    echo "stage $1: not scripted yet; see the header of this file and README.md" >&2
    return 1
}

run_stage() {
    local s=$1
    log "stage $s"
    local fn="stage_$s"
    declare -F "$fn" >/dev/null || fn="stage_todo"
    if "$fn" "$s" > "$HERE/logs/$s.log" 2>&1; then
        done_mark "$s"
        log "stage $s done"
    else
        log "stage $s FAILED: tail of logs/$s.log:"
        tail -n 25 "$HERE/logs/$s.log"
        return 1
    fi
}

main() {
    if [[ ${1:-} == --status ]]; then
        for s in "${STAGES[@]}"; do is_done "$s" && echo "done  $s" || echo "todo  $s"; done
        return 0
    fi
    if [[ ${1:-} == --redo ]]; then rm -f "$HERE/state/$2.done"; shift 2; fi
    local want=("$@")
    ((${#want[@]})) || want=("${STAGES[@]}")
    for s in "${want[@]}"; do
        is_done "$s" && [[ $# -eq 0 ]] && continue
        run_stage "$s" || return 1
    done
}

main "$@"
