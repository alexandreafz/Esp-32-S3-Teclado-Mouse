#!/usr/bin/env bash
# Esp-32-S3-Teclado-Mouse — app para Linux
# Copyright (c) 2026 Alexandre Ferreira
# https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
# Licença MIT (veja o arquivo LICENSE) · SPDX-License-Identifier: MIT
#
# build-deb.sh - gera o pacote Debian do Teclado e Mouse ESP32 (app para Linux)
#
# Instala em /usr (binário, entrada .desktop e ícone).
# Não mexe nas configurações do usuário (~/.config/esp32-teclado-mouse/).
#
# Uso:  packaging/build-deb.sh            -> dist/esp32-teclado-mouse_<versão>-<revisão>_<arq>.deb
#       REVISION=2 packaging/build-deb.sh
#
# Instalar:    sudo apt install ./dist/esp32-teclado-mouse_<versão>-<revisão>_<arq>.deb
# Desinstalar: sudo apt remove esp32-teclado-mouse

set -euo pipefail
umask 022   # o dpkg-deb exige 0755 nas pastas do pacote

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${ROOT}/build-deb"
STAGE="${BUILD}/stage"
DIST="${ROOT}/dist"
PKG="esp32-teclado-mouse"
VERSION="$(sed -n 's/^project(esp32-teclado-mouse VERSION \([^ ]*\) .*/\1/p' "${ROOT}/CMakeLists.txt")"
REVISION="${REVISION:-1}"
ARCH="$(dpkg --print-architecture)"
DEBVERSION="${VERSION}-${REVISION}"
DEBFILE="${DIST}/${PKG}_${DEBVERSION}_${ARCH}.deb"

echo "-- Compilando ${PKG} ${DEBVERSION} (${ARCH})"
cmake -S "${ROOT}" -B "${BUILD}" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr > /dev/null
cmake --build "${BUILD}" -j "$(nproc)"

echo "-- Montando"
rm -rf "${STAGE}"
DESTDIR="${STAGE}" cmake --install "${BUILD}" > /dev/null
strip --strip-unneeded "${STAGE}/usr/bin/${PKG}"

DOC="${STAGE}/usr/share/doc/${PKG}"
mkdir -p "${DOC}"
cp "${ROOT}/README.md" "${DOC}/"
cat > "${DOC}/copyright" << EOF2
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: Esp-32-S3-Teclado-Mouse
Source: https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse

Files: *
Copyright: $(date +%Y) Alexandre Ferreira <alexandreafz@users.noreply.github.com>
License: MIT

License: MIT
 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:
 .
 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.
 .
 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
EOF2
gzip -9n -c > "${DOC}/changelog.gz" << EOF2
${PKG} (${DEBVERSION}) unstable; urgency=low

  * Pacote gerado por packaging/build-deb.sh.

 -- Alexandre Ferreira <alexandreafz@users.noreply.github.com>  $(date -R)
EOF2

# dependências das bibliotecas compartilhadas
SHLIBDIR="$(mktemp -d)"
mkdir -p "${SHLIBDIR}/debian"
printf "Source: %s\n\nPackage: %s\nArchitecture: any\n" "${PKG}" "${PKG}" > "${SHLIBDIR}/debian/control"
DEPENDS="$(cd "${SHLIBDIR}" && dpkg-shlibdeps -O "${STAGE}/usr/bin/${PKG}" 2>/dev/null | \
             sed -n 's/^shlibs:Depends=//p')"
rm -rf "${SHLIBDIR}"
[[ -n "${DEPENDS}" ]] || { echo "erro: dpkg-shlibdeps não achou as dependências"; exit 1; }

INSTALLED_SIZE="$(du -sk --exclude=DEBIAN "${STAGE}" | cut -f1)"
mkdir -p "${STAGE}/DEBIAN"
cat > "${STAGE}/DEBIAN/control" << EOF2
Package: ${PKG}
Version: ${DEBVERSION}
Architecture: ${ARCH}
Maintainer: Alexandre Ferreira <alexandreafz@users.noreply.github.com>
Section: utils
Priority: optional
Installed-Size: ${INSTALLED_SIZE}
Depends: ${DEPENDS}, bluez
Homepage: https://github.com/alexandreafz/Esp-32-S3-Teclado-Mouse
Description: Control a computer through an ESP32-S3 USB keyboard and mouse
 Pairs over Bluetooth with the ESP32-S3 board of the Esp-32-S3-Teclado-Mouse
 project, which is plugged into the USB port of another computer, phone or TV
 and acts as its keyboard and mouse. This computer's mouse and keyboard are
 locked into the window (Wayland) and drive the other device; text can also be
 typed or pasted from the clipboard.
EOF2

mkdir -p "${DIST}"
dpkg-deb --root-owner-group -Zxz --build "${STAGE}" "${DEBFILE}" > /dev/null
echo "-- Pacote: ${DEBFILE}"
dpkg-deb --info "${DEBFILE}" | sed -n '/Package:/,/Description:/p'
echo
echo "Instalar:    sudo apt install ${DEBFILE}"
echo "Desinstalar: sudo apt remove ${PKG}"
