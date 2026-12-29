#!/usr/bin/env bash
# Build wine.1.0-build-NNN_amd64.deb from a configured and compiled build tree.
# Bump VERSION (and the winebottle/winebottle-gui versions) for every new build.
# Usage: build-deb.sh BUILD_DIR OUTPUT_DIR
set -euo pipefail

BUILD_DIR="$(readlink -f "${1:?usage: build-deb.sh BUILD_DIR OUTPUT_DIR}")"
OUT_DIR="$(readlink -f "${2:?usage: build-deb.sh BUILD_DIR OUTPUT_DIR}")"
HERE="$(dirname "$(readlink -f "$0")")"
PREFIX=/opt/wine-1.0
PKG=wine-1.0
VERSION=1.0-build-027
STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT

make -C "$BUILD_DIR" install DESTDIR="$STAGE" >/dev/null

# Strip host (ELF) binaries; PE modules are left alone
find "$STAGE$PREFIX" -type f \( -name '*.so' -o -perm -u+x \) -print0 |
    xargs -0 file | awk -F: '/ELF/ {print $1}' | xargs -r strip --strip-unneeded 2>/dev/null || true

# Strip debug info from Windows (PE) modules too: wineboot copies them into
# every bottle, so this shrinks both the package and each bottle about 4x
for pair in i386-windows:i686-w64-mingw32-strip x86_64-windows:x86_64-w64-mingw32-strip; do
    dir="$STAGE$PREFIX/lib/wine/${pair%%:*}" tool="${pair#*:}"
    [ -d "$dir" ] && command -v "$tool" >/dev/null || continue
    find "$dir" -type f ! -name '*.a' -print0 |
        xargs -0 file | awk -F: '/PE32/ {print $1}' | xargs -r "$tool" --strip-debug
done

install -Dm755 "$HERE/winebottle" "$STAGE$PREFIX/bin/winebottle"
install -Dm755 "$HERE/winebottle-gui" "$STAGE$PREFIX/bin/winebottle-gui"

# In-window theme switcher (three-dot button in each window's top-right
# corner + palette) for Wine apps.
# Compiled at packaging time; skipped with a warning when MinGW is absent
# (winebottle tolerates a missing picker).
if command -v x86_64-w64-mingw32-gcc >/dev/null; then
    x86_64-w64-mingw32-gcc -O2 -mwindows -municode -DUNICODE -D_UNICODE \
        -o "$STAGE$PREFIX/bin/wine-theme-picker.exe" "$HERE/wine-theme-picker.c" \
        -luser32 -lgdi32 -ladvapi32
else
    echo "warning: x86_64-w64-mingw32-gcc not found; wine-theme-picker.exe skipped" >&2
fi
install -Dm644 "$HERE/winebottle-open.desktop" "$STAGE/usr/share/applications/winebottle-open.desktop"
install -Dm644 "$HERE/org.winebottle.Manager.desktop" "$STAGE/usr/share/applications/org.winebottle.Manager.desktop"
install -Dm644 "$HERE/icons/org.winebottle.Manager.svg" \
    "$STAGE/usr/share/icons/hicolor/scalable/apps/org.winebottle.Manager.svg"
# Load the ntsync kernel module at boot (Wine uses it automatically)
install -Dm644 "$HERE/ntsync.conf" "$STAGE/usr/lib/modules-load.d/wine-1.0-ntsync.conf"
install -Dm644 "$HERE/../../README.md" "$STAGE/usr/share/doc/$PKG/README.md"
install -Dm644 "$HERE/../../CHANGELOG.md" "$STAGE/usr/share/doc/$PKG/CHANGELOG.md"
install -Dm644 "$HERE/../../LICENSE" "$STAGE/usr/share/doc/$PKG/copyright"

# Commands on PATH with a suffix, so the distribution's wine is never replaced
mkdir -p "$STAGE/usr/bin"
ln -s "$PREFIX/bin/winebottle" "$STAGE/usr/bin/winebottle"
ln -s "$PREFIX/bin/winebottle-gui" "$STAGE/usr/bin/winebottle-gui"
for b in wine wineserver winecfg regedit msiexec winepath wineboot; do
    [ -e "$STAGE$PREFIX/bin/$b" ] && ln -s "$PREFIX/bin/$b" "$STAGE/usr/bin/$b-1.0"
done

SIZE=$(du -sk "$STAGE" | cut -f1)
mkdir -p "$STAGE/DEBIAN"
cat > "$STAGE/DEBIAN/control" <<CTRL
Package: $PKG
Version: $VERSION
Architecture: amd64
Maintainer: Borges Tecnologias <noreply@localhost>
Installed-Size: $SIZE
Depends: libc6, libfreetype6, libfontconfig1, libgnutls30t64 | libgnutls30, libx11-6, libxext6, libxrender1, libxrandr2, libxi6, libxcursor1, libxcomposite1, libxinerama1, libxfixes3, libvulkan1, libgl1, libegl1, libdbus-1-3, libwayland-client0, libxkbcommon0, python3 (>= 3.10), python3-gi, gir1.2-gtk-4.0, gir1.2-adw-1, pkexec | policykit-1, ca-certificates
Recommends: mesa-vulkan-drivers, vulkan-tools, libpulse0, libgstreamer1.0-0, libgstreamer-plugins-base1.0-0, gstreamer1.0-plugins-good, libsdl2-2.0-0, libusb-1.0-0, libcups2t64 | libcups2, libgphoto2-6t64 | libgphoto2-6, libsane1, libpcsclite1, libva2, libva-drm2, ocl-icd-libopencl1, libavcodec61 | libavcodec60 | libavcodec-extra, fonts-liberation
Suggests: winetricks
Section: otherosfs
Priority: optional
Homepage: https://www.winehq.org/
Description: Wine 1.0 build ${VERSION##*-} - Windows compatibility layer with bottle manager
 A ready-to-use build of Wine (WoW64: runs 64-bit and 32-bit Windows
 programs) installed in $PREFIX, alongside the distribution's wine.
 .
 Includes "Wine 1.0 Bottles", a GTK 4 / libadwaita application in an
 elegant black theme, and the winebottle command: isolated bottles,
 presets (gaming, office, legacy), a grid of installed programs, menu
 shortcuts, backup/restore and a system check. Performance defaults:
 Vulkan renderer, multithreaded command stream and ntsync.
CTRL

cat > "$STAGE/DEBIAN/postinst" <<'POST'
#!/bin/sh
set -e
command -v update-desktop-database >/dev/null && update-desktop-database -q /usr/share/applications || true
command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor || true
# Fast synchronization for Wine: load now (best effort; the
# modules-load.d entry loads it on boot). Silently skipped on kernels
# without the ntsync module.
command -v modprobe >/dev/null && modprobe ntsync 2>/dev/null || true
exit 0
POST
cat > "$STAGE/DEBIAN/postrm" <<'POST'
#!/bin/sh
set -e
command -v update-desktop-database >/dev/null && update-desktop-database -q /usr/share/applications || true
command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor || true
exit 0
POST
chmod 755 "$STAGE/DEBIAN/postinst" "$STAGE/DEBIAN/postrm"

mkdir -p "$OUT_DIR"
dpkg-deb --root-owner-group -Zxz --build "$STAGE" "$OUT_DIR/wine.$VERSION"_amd64.deb
