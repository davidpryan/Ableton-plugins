#!/bin/bash
# postinstall for the "Ableton presets" choice of the all-in-one installer.
# The pack lands in /Library/Application Support/OlAudio/Ableton Presets; this merges its
# Presets folder into the logged-in user's Ableton User Library, as that user, without
# touching anything else there. It never fails the install.
SRC="$2/Presets"
[ -d "$SRC" ] || SRC="/Library/Application Support/OlAudio/Ableton Presets/Presets"
[ -d "$SRC" ] || exit 0

USER_NAME="$(stat -f%Su /dev/console 2>/dev/null)"
case "$USER_NAME" in ""|root|loginwindow|_mbsetupuser) echo "No logged-in user; presets left in $SRC"; exit 0 ;; esac
HOME_DIR="$(dscl . -read "/Users/$USER_NAME" NFSHomeDirectory 2>/dev/null | awk '{print $2}')"
[ -d "$HOME_DIR" ] || exit 0

DEST="$HOME_DIR/Music/Ableton/User Library/Presets"
sudo -u "$USER_NAME" mkdir -p "$DEST" && sudo -u "$USER_NAME" ditto "$SRC" "$DEST" \
    && echo "Presets copied to $DEST" || echo "Could not copy presets to $DEST"
exit 0
