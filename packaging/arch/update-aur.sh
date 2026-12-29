#!/usr/bin/env bash
set -euo pipefail

# Helper script for Atoll Arch/AUR packaging:
#   ./packaging/arch/update-aur.sh <version>   -> Fetches GitHub tag v<version>, updates pkgver + sha256sums + .SRCINFO
#   ./packaging/arch/update-aur.sh --local     -> Builds & verifies an Arch .pkg.tar.zst from the current local workspace

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
PKGBUILD_PATH="${SCRIPT_DIR}/PKGBUILD"

if [[ "${1:-}" == "--local" ]]; then
    PKGVER="$(grep -E '^pkgver=' "${PKGBUILD_PATH}" | cut -d= -f2)"
    WORK_DIR="$(mktemp -d /tmp/atoll-aur-local.XXXXXX)"
    trap 'rm -rf "${WORK_DIR}"' EXIT

    echo "==> Creating source archive Atoll-${PKGVER} from local workspace..."
    TARBALL="${WORK_DIR}/atoll-${PKGVER}.tar.gz"
    tar --exclude='.git' --exclude='build' --exclude='dist' --exclude='packaging/arch/src' \
        --exclude='packaging/arch/pkg' --exclude='*.pkg.tar.*' \
        --transform="s,^\.,Atoll-${PKGVER}," \
        -czf "${TARBALL}" -C "${REPO_ROOT}" .

    SUM="$(sha256sum "${TARBALL}" | awk '{print $1}')"
    cp "${PKGBUILD_PATH}" "${WORK_DIR}/PKGBUILD"
    sed -i -E "s|^source=.*|source=(\"atoll-\${pkgver}.tar.gz\")|" "${WORK_DIR}/PKGBUILD"
    sed -i -E "s|^sha256sums=.*|sha256sums=('${SUM}')|" "${WORK_DIR}/PKGBUILD"

    echo "==> Running makepkg..."
    (cd "${WORK_DIR}" && makepkg -f --noconfirm)

    PKG_FILE="$(find "${WORK_DIR}" -maxdepth 1 -name 'atoll-*.pkg.tar.*' ! -name '*-debug-*' | head -n 1)"
    mkdir -p "${REPO_ROOT}/dist"
    cp -f "${PKG_FILE}" "${REPO_ROOT}/dist/"
    echo "==> Built Arch package: ${REPO_ROOT}/dist/$(basename "${PKG_FILE}")"
    ls -lh "${REPO_ROOT}/dist/$(basename "${PKG_FILE}")"
    exit 0
fi

VERSION="${1:-}"
if [[ -z "${VERSION}" ]]; then
    echo "Usage:"
    echo "  $0 <version>   Update PKGBUILD & .SRCINFO from GitHub tag v<version> (e.g. 1.0.0)"
    echo "  $0 --local     Build a local Arch .pkg.tar.zst from the current workspace into dist/"
    exit 1
fi
VERSION="${VERSION#v}"

URL="https://github.com/ahbandegan/Atoll/archive/refs/tags/v${VERSION}.tar.gz"
TMP_TAR="$(mktemp /tmp/atoll-tag.XXXXXX.tar.gz)"
trap 'rm -f "${TMP_TAR}"' EXIT

echo "==> Downloading ${URL}..."
curl -fLsS "${URL}" -o "${TMP_TAR}"
SUM="$(sha256sum "${TMP_TAR}" | awk '{print $1}')"

sed -i -E "s|^pkgver=.*|pkgver=${VERSION}|" "${PKGBUILD_PATH}"
sed -i -E "s|^pkgrel=.*|pkgrel=1|" "${PKGBUILD_PATH}"
sed -i -E "s|^sha256sums=.*|sha256sums=('${SUM}')|" "${PKGBUILD_PATH}"

(cd "${SCRIPT_DIR}" && makepkg --printsrcinfo > "${SCRIPT_DIR}/.SRCINFO")
echo "==> Updated PKGBUILD and .SRCINFO for v${VERSION} (sha256=${SUM})"
