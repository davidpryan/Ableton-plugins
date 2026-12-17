#!/usr/bin/env bash
# Import the Developer ID certificates from repository secrets into a temporary keychain.
#
#   MACOS_CERTIFICATES_P12       base64 of a .p12 holding "Developer ID Application" and,
#                                for signing the installer, "Developer ID Installer"
#                                (both certificates with their private keys)
#   MACOS_CERTIFICATES_PASSWORD  the .p12's export password
#
# If MACOS_CERTIFICATES_P12 is empty it prints a warning and exits 0, and the build stays
# ad-hoc signed. Otherwise it exports, to $GITHUB_ENV when set (else prints):
#   MACOS_SIGN_IDENTITY       e.g. "Developer ID Application: Jane Doe (ABCDE12345)"
#   MACOS_INSTALLER_IDENTITY  e.g. "Developer ID Installer: Jane Doe (ABCDE12345)"
set -euo pipefail

warn() { if [ -n "${GITHUB_ACTIONS:-}" ]; then echo "::warning::$*"; else echo "WARNING: $*"; fi; }
out()  { if [ -n "${GITHUB_ENV:-}" ]; then echo "$1=$2" >> "$GITHUB_ENV"; fi; echo "$1=$2"; }

if [ -z "${MACOS_CERTIFICATES_P12:-}" ]; then
    warn "MACOS_CERTIFICATES_P12 is not set: plug-ins are ad-hoc signed and the installer is unsigned (see docs/macos.md, Signing)."
    exit 0
fi

KC="${RUNNER_TEMP:-/tmp}/olaudio-signing.keychain-db"
KC_PASS="$(uuidgen)"
P12="${RUNNER_TEMP:-/tmp}/olaudio-certs.p12"

echo "$MACOS_CERTIFICATES_P12" | base64 --decode > "$P12"
security create-keychain -p "$KC_PASS" "$KC"
security set-keychain-settings -lut 21600 "$KC"
security unlock-keychain -p "$KC_PASS" "$KC"
security import "$P12" -k "$KC" -P "${MACOS_CERTIFICATES_PASSWORD:-}" \
    -T /usr/bin/codesign -T /usr/bin/productbuild -T /usr/bin/pkgbuild -T /usr/bin/productsign
security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$KC_PASS" "$KC" >/dev/null
# Put it first in the search list, keeping the login/system keychains.
security list-keychains -d user -s "$KC" $(security list-keychains -d user | tr -d '"')
rm -f "$P12"

APP_ID="$(security find-identity -v -p codesigning "$KC" | sed -nE 's/.*"(Developer ID Application: [^"]+)".*/\1/p' | head -n1)"
INST_ID="$(security find-identity -v "$KC" | sed -nE 's/.*"(Developer ID Installer: [^"]+)".*/\1/p' | head -n1)"

if [ -n "$APP_ID" ]; then
    out MACOS_SIGN_IDENTITY "$APP_ID"
else
    warn "No 'Developer ID Application' identity in MACOS_CERTIFICATES_P12: plug-ins stay ad-hoc signed."
fi
if [ -n "$INST_ID" ]; then
    out MACOS_INSTALLER_IDENTITY "$INST_ID"
else
    warn "No 'Developer ID Installer' identity in MACOS_CERTIFICATES_P12: the .pkg stays unsigned."
fi
out MACOS_SIGNING_KEYCHAIN "$KC"
