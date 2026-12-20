#!/usr/bin/env bash
#
# Copyright (c) 2026 by Thomas Neder (https://github.com/tomneda)
#
# DABstar is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License
# as published by the Free Software Foundation; either version 2 of the License, or any later version.
#
# DABstar is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with DABstar. If not, write to the Free Software
# Foundation, Inc. 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
#
# ==============================================================================
# create-dmg-macos.sh
#
# Creates a self-contained DABstar-<version>-macos-<arch>.dmg from a built DABstar.app (Homebrew based build).
#
# What this script does:
#   1. Copies Qt and all other needed (Homebrew) libraries into the app bundle (macdeployqt)
#   2. Copies the SDR device libraries (and their dependencies like libusb) into the app bundle.
#      They are loaded at runtime with QLibrary, so macdeployqt does not see them.
#      They are taken from /usr/local/lib (manual installation) or else from Homebrew.
#   3. Checks that no library outside the app bundle and the system is referenced anymore
#   4. Signs the app ad-hoc (needed on Apple Silicon, as the changes above invalidate the signature)
#   5. Creates the .dmg file (with a link to /Applications for installing via drag and drop)
#
# The app is not signed with an Apple Developer ID, so macOS asks the user once to confirm the start
# (System Settings -> Privacy & Security -> Open Anyway).
#
# Requirements:
#   macOS with Homebrew, the DABstar build dependencies installed and DABstar built (see docs/building.md)
#
# Usage:
#   bash scripts/create-dmg-macos.sh [<path to DABstar.app> [<output folder>]]
#   (defaults: build/DABstar.app, the folder containing the app)
# ==============================================================================

set -euo pipefail

APP_PATH="${1:-build/DABstar.app}"
APP_PATH="${APP_PATH%/}"
OUT_DIR="${2:-$(dirname "${APP_PATH}")}"

# loaded at runtime by DABstar (see locate_library()), a missing one is skipped with a warning
DEVICE_LIBS=(librtlsdr libhackrf libairspy)

RED='\033[0;31m'; GREEN='\033[0;32m'; YELLOW='\033[1;33m'; NC='\033[0m'
info()  { echo -e "${GREEN}[INFO]${NC}  $*"; }
warn()  { echo -e "${YELLOW}[WARN]${NC}  $*"; }
error() { echo -e "${RED}[ERROR]${NC} $*" >&2; exit 1; }

[[ "$(uname -s)" == "Darwin" ]] || error "This script runs on macOS only."
[[ -d "${APP_PATH}" ]]          || error "App bundle not found: ${APP_PATH}"
command -v brew > /dev/null      || error "Homebrew not found."

BREW_PREFIX="$(brew --prefix)"
# folders searched for the device libraries, first match wins: a manual installation (e.g. the RTL-SDR library
# from https://github.com/old-dab/rtlsdr) in /usr/local/lib is preferred over the Homebrew package
DEVICE_LIB_DIRS=(/usr/local/lib "${BREW_PREFIX}/lib")
MACDEPLOYQT="${MACDEPLOYQT:-$(brew --prefix qt)/bin/macdeployqt}"
[[ -x "${MACDEPLOYQT}" ]] || error "macdeployqt not found: ${MACDEPLOYQT} (set MACDEPLOYQT to its path)"

FRAMEWORKS_DIR="${APP_PATH}/Contents/Frameworks"
VERSION="$(/usr/libexec/PlistBuddy -c "Print CFBundleShortVersionString" "${APP_PATH}/Contents/Info.plist")"
ARCH="$(uname -m)"
DMG_PATH="${OUT_DIR}/DABstar-${VERSION}-macos-${ARCH}.dmg"

# Lists all Mach-O files (executable, libraries, plugins) inside the app bundle
list_macho_files() {
    find "${APP_PATH}" -type f -print0 | while IFS= read -r -d '' f; do
        if file -b "${f}" | grep -q "Mach-O"; then
            echo "${f}"
        fi
    done
}

# Copies all non-system dependencies of the library $1 into the Frameworks folder (recursively)
# and lets $1 reference them there.
bundle_dependencies() {
    local file="$1"
    local dep name

    # first line is the file name, for libraries the next line is the own install name (set by the caller already)
    while read -r dep; do
        case "${dep}" in
            /usr/lib/*|/System/*|@*) continue ;;  # system library or already relative
        esac
        name="$(basename "${dep}")"
        if [[ ! -f "${FRAMEWORKS_DIR}/${name}" ]]; then
            info "  + ${name} (needed by $(basename "${file}"))"
            cp -L "${dep}" "${FRAMEWORKS_DIR}/${name}"
            chmod u+w "${FRAMEWORKS_DIR}/${name}"
            install_name_tool -id "@executable_path/../Frameworks/${name}" "${FRAMEWORKS_DIR}/${name}"
            bundle_dependencies "${FRAMEWORKS_DIR}/${name}"
        fi
        install_name_tool -change "${dep}" "@executable_path/../Frameworks/${name}" "${file}"
    done < <(otool -L "${file}" | tail -n +2 | awk '{print $1}')
}

# ==============================================================================
# 1. Qt and linked libraries
# ==============================================================================
info "Deploying Qt and linked libraries with ${MACDEPLOYQT}..."
"${MACDEPLOYQT}" "${APP_PATH}" -verbose=1

# ==============================================================================
# 2. SDR device libraries
# ==============================================================================
info "Copying SDR device libraries..."
mkdir -p "${FRAMEWORKS_DIR}"
for lib in "${DEVICE_LIBS[@]}"; do
    src=""
    for dir in "${DEVICE_LIB_DIRS[@]}"; do
        if [[ -f "${dir}/${lib}.dylib" ]]; then
            src="${dir}/${lib}.dylib"
            break
        fi
    done
    if [[ -z "${src}" ]]; then
        warn "  ${lib}.dylib not found in ${DEVICE_LIB_DIRS[*]} - skipped"
        continue
    fi
    info "  + ${lib}.dylib (from ${src})"
    dst="${FRAMEWORKS_DIR}/${lib}.dylib"   # this name is searched by locate_library()
    cp -L "${src}" "${dst}"
    chmod u+w "${dst}"
    install_name_tool -id "@executable_path/../Frameworks/${lib}.dylib" "${dst}"
    bundle_dependencies "${dst}"
done

# ==============================================================================
# 3. Check for references to libraries outside the bundle
# ==============================================================================
info "Checking for references to libraries outside the app bundle..."
external_refs=0
min_macos="0"
while IFS= read -r f; do
    if otool -L "${f}" | tail -n +2 | awk '{print $1}' | grep -E "^(${BREW_PREFIX}|/usr/local|/opt/local)/"; then
        warn "  ^ referenced by ${f#"${APP_PATH}/"}"
        external_refs=1
    fi
    # minimum macOS version this file was built for
    minos="$(otool -l "${f}" | awk '/LC_BUILD_VERSION/ {b=1} b && $1 == "minos" {print $2; exit}')"
    if [[ -n "${minos}" ]]; then
        min_macos="$(printf '%s\n%s\n' "${min_macos}" "${minos}" | sort -V | tail -1)"
    fi
done < <(list_macho_files)
[[ "${external_refs}" -eq 0 ]] || error "The app bundle still references libraries outside the bundle (see above)."

# ==============================================================================
# 4. Ad-hoc signing
# ==============================================================================
info "Signing the app bundle (ad-hoc)..."
codesign --force --deep --sign - "${APP_PATH}"
codesign --verify --deep --strict "${APP_PATH}"

# ==============================================================================
# 5. Disk image
# ==============================================================================
info "Creating ${DMG_PATH}..."
staging_dir="$(mktemp -d)"
trap 'rm -rf "${staging_dir}"' EXIT
cp -R "${APP_PATH}" "${staging_dir}/"
ln -s /Applications "${staging_dir}/Applications"
rm -f "${DMG_PATH}"

# hdiutil fails sometimes with "Resource busy" on CI machines, so try it a few times
for attempt in 1 2 3; do
    if hdiutil create -volname "DABstar ${VERSION}" -srcfolder "${staging_dir}" -ov -format UDZO "${DMG_PATH}"; then
        break
    fi
    [[ "${attempt}" -lt 3 ]] || error "hdiutil failed to create the disk image."
    warn "hdiutil failed, retrying in 5 s..."
    sleep 5
done

info "Done: ${DMG_PATH} ($(du -h "${DMG_PATH}" | cut -f1))"
info "Minimum macOS version needed by the bundled files: ${min_macos}"
