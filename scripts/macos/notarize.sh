#!/usr/bin/env bash
# Notarize and staple a signed .pkg.
#
#   scripts/macos/notarize.sh <file.pkg>
#
# Env (repository secrets): APPLE_ID (the Apple Account email of the developer team),
# APPLE_APP_PASSWORD (an app-specific password from account.apple.com), APPLE_TEAM_ID.
# Exits 0 with a warning when they are missing, or when the .pkg isn't signed.
set -euo pipefail
PKG="${1:?usage: notarize.sh <file.pkg>}"
warn() { if [ -n "${GITHUB_ACTIONS:-}" ]; then echo "::warning::$*"; else echo "WARNING: $*"; fi; }

if [ -z "${APPLE_ID:-}" ] || [ -z "${APPLE_APP_PASSWORD:-}" ] || [ -z "${APPLE_TEAM_ID:-}" ]; then
    warn "APPLE_ID, APPLE_APP_PASSWORD or APPLE_TEAM_ID is not set: $(basename "$PKG") is not notarized."
    exit 0
fi
if ! pkgutil --check-signature "$PKG" | grep -q 'Developer ID Installer'; then
    warn "$(basename "$PKG") is not signed with a Developer ID Installer certificate, so it can't be notarized."
    exit 0
fi

echo "==> Submitting $(basename "$PKG") for notarization (this usually takes a few minutes)"
RESULT="$(xcrun notarytool submit "$PKG" --apple-id "$APPLE_ID" --password "$APPLE_APP_PASSWORD" \
    --team-id "$APPLE_TEAM_ID" --wait --timeout 2h --output-format json)" || true
echo "$RESULT"
ID="$(echo "$RESULT" | plutil -extract id raw -o - - 2>/dev/null || true)"
STATUS="$(echo "$RESULT" | plutil -extract status raw -o - - 2>/dev/null || true)"
if [ "$STATUS" != "Accepted" ]; then
    if [ -n "$ID" ]; then
        xcrun notarytool log "$ID" --apple-id "$APPLE_ID" --password "$APPLE_APP_PASSWORD" --team-id "$APPLE_TEAM_ID" || true
    fi
    echo "Notarization failed (status: ${STATUS:-unknown})"
    exit 1
fi

xcrun stapler staple "$PKG"
xcrun stapler validate "$PKG"
spctl --assess --type install --verbose=2 "$PKG"
echo "Notarized and stapled: $PKG"
