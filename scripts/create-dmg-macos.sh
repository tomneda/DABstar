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
#   1. Copies Qt and all other needed (Homebrew) libraries into the app bundle (macdeployqt),
#      removes the not needed SQL driver plugins (only SQLite is used) and reduces universal (fat) files to the
#      architecture of the build machine (the Homebrew libraries exist only for this architecture anyway)
#   2. Copies the SDR device libraries (and their dependencies like libusb) into the app bundle.
#      They are loaded at runtime with QLibrary, so macdeployqt does not see them.
#      They are taken from /usr/local/lib (manual installation) or else from Homebrew.
#   3. Checks that all referenced libraries are in the app bundle (or are system libraries)
#   4. Signs the app ad-hoc (needed on Apple Silicon, as the changes above invalidate the signature)
#   5. Creates the .dmg file (with a link to /Applications for installing via drag and drop)
#
# The app is not signed with an Apple Developer ID, so macOS asks the user once to confirm the start
# (System Settings -> Privacy & Security -> Open Anyway).
#
# Requirements:
#   macOS with Homebrew, the DABstar build dependencies installed and DABstar built (see docs/building.md)
#   DABstar has to be built with the official Qt (Qt online installer or aqtinstall), not with the Homebrew Qt:
#   macdeployqt does not find all frameworks of the split Homebrew Qt packages (e.g. QtSvg). Set MACDEPLOYQT to
#   <Qt folder>/bin/macdeployqt of this Qt (otherwise macdeployqt is taken from PATH or Homebrew).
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
if [[ -z "${MACDEPLOYQT:-}" ]]; then
    MACDEPLOYQT="$(command -v macdeployqt || true)"
    for keg in qtbase qt; do
        [[ -n "${MACDEPLOYQT}" ]] || [[ ! -x "${BREW_PREFIX}/opt/${keg}/bin/macdeployqt" ]] || MACDEPLOYQT="${BREW_PREFIX}/opt/${keg}/bin/macdeployqt"
    done
fi
[[ -x "${MACDEPLOYQT:-}" ]] || error "macdeployqt not found (set MACDEPLOYQT to its path)"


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

# Prints the dependencies of the Mach-O file $1 (without its own install name)
list_dependencies() {
    local own_id
    own_id="$(otool -D "$1" | tail -n +2 | head -1)"
    # skips the file name line(s), e.g. "<file>:" or "<file> (architecture arm64):" for universal files
    otool -L "$1" | awk '!/:$/ {print $1}' | while read -r dep; do
        [[ "${dep}" == "${own_id}" ]] || echo "${dep}"
    done
}

# Copies the library $1 to $2 and makes it writable and its install name relative to the app
copy_library() {
    cp -L "$1" "$2"
    chmod u+w "$2"
    # the changes below invalidate the signature anyway, it is signed again at the end
    codesign --remove-signature "$2" 2> /dev/null || true
    install_name_tool -id "@executable_path/../Frameworks/$(basename "$2")" "$2"
}

# Copies all non-system dependencies of the library $1 into the Frameworks folder (recursively)
# and lets $1 reference them there.
bundle_dependencies() {
    local file="$1"
    local dep name

    while read -r dep; do
        case "${dep}" in
            /usr/lib/*|/System/*|@*) continue ;;  # system library or already relative
        esac
        name="$(basename "${dep}")"
        if [[ ! -f "${FRAMEWORKS_DIR}/${name}" ]]; then
            info "  + ${name} (needed by $(basename "${file}"))"
            copy_library "${dep}" "${FRAMEWORKS_DIR}/${name}"
            bundle_dependencies "${FRAMEWORKS_DIR}/${name}"
        fi
        install_name_tool -change "${dep}" "@executable_path/../Frameworks/${name}" "${file}"
    done < <(list_dependencies "${file}")
}

# Returns the path inside the app bundle of the relative reference $2 of the Mach-O file $1 (empty if not relative)
resolve_reference() {
    case "$2" in
        @executable_path/*) echo "${APP_PATH}/Contents/MacOS/${2#@executable_path/}" ;;
        @loader_path/*)     echo "$(dirname "$1")/${2#@loader_path/}" ;;
        @rpath/*)           echo "${FRAMEWORKS_DIR}/${2#@rpath/}" ;;  # the rpath of the deployed app is Contents/Frameworks
    esac
}

# ==============================================================================
# 1. Qt and linked libraries
# ==============================================================================
info "Deploying Qt and linked libraries with ${MACDEPLOYQT}..."
"${MACDEPLOYQT}" "${APP_PATH}" -verbose=1

# macdeployqt copies all SQL driver plugins, some need database client libraries which are not available
# (ODBC, PostgreSQL, Mimer, ...). DABstar uses only SQLite.
info "Removing not needed SQL driver plugins..."
find "${APP_PATH}/Contents/PlugIns/sqldrivers" -type f ! -name "libqsqlite.dylib" -print -delete 2> /dev/null || true

# The official Qt provides universal files (x86_64 and arm64). Keep only the architecture of this build.
info "Reducing universal files to ${ARCH}..."
while IFS= read -r f; do
    if [[ "$(lipo -archs "${f}" 2> /dev/null | wc -w)" -gt 1 ]]; then
        lipo "${f}" -thin "${ARCH}" -output "${f}"
    fi
done < <(list_macho_files)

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
    copy_library "${src}" "${dst}"
    bundle_dependencies "${dst}"
done

# ==============================================================================
# 3. Check that all referenced libraries are inside the bundle (or system libraries)
# ==============================================================================
info "Checking the library references of all files in the app bundle..."
bad_refs=0
min_macos="0"
while IFS= read -r f; do
    while read -r dep; do
        case "${dep}" in
            /usr/lib/*|/System/*) ;;  # system library
            @*)
                target="$(resolve_reference "${f}" "${dep}")"
                if [[ ! -e "${target}" ]]; then
                    warn "  ${f#"${APP_PATH}/"}: ${dep} is missing in the app bundle"
                    bad_refs=1
                fi
                ;;
            *)
                warn "  ${f#"${APP_PATH}/"}: ${dep} is outside of the app bundle"
                bad_refs=1
                ;;
        esac
    done < <(list_dependencies "${f}")
    # minimum macOS version this file was built for
    minos="$(otool -l "${f}" | awk '/LC_BUILD_VERSION/ {b=1} b && $1 == "minos" {print $2; exit}')"
    if [[ -n "${minos}" ]]; then
        min_macos="$(printf '%s\n%s\n' "${min_macos}" "${minos}" | sort -V | tail -1)"
    fi
done < <(list_macho_files)
[[ "${bad_refs}" -eq 0 ]] || error "The app bundle references missing libraries or libraries outside the bundle (see above)."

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
