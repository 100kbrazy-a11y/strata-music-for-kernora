#!/bin/bash
# Starts the built app on a virtual screen with a few generated songs and fails if any QML can't load or throws.
set -u
BIN=${1:-build/strata-music}
export HOME=$(mktemp -d) XDG_RUNTIME_DIR=$(mktemp -d) QT_QPA_PLATFORM=offscreen QT_FORCE_STDERR_LOGGING=1
mkdir -p "$HOME/Music/Smoke"
for i in 1 2 3; do
  ffmpeg -loglevel error -y -f lavfi -i "sine=frequency=$((200*i)):duration=8" -metadata title="Smoke $i" -metadata artist="CI" -metadata album="Checks" -metadata track=$i "$HOME/Music/Smoke/$i.mp3"
done
mkdir -p "$HOME/.config/strata-music"
printf '[General]\nfirstRun=false\n' > "$HOME/.config/strata-music/strata-music.conf"
timeout 90 "$BIN" --tour > "$HOME/log.txt" 2>&1
echo "exit code $?"
grep -v "EOI missing" "$HOME/log.txt" | head -120
grep -q "tour: quit" "$HOME/log.txt" || { echo "::error::The page tour didn't finish"; exit 1; }
if grep -qE "failed to load component|unavailable|ReferenceError|TypeError|SyntaxError|is not a type|Cannot assign|Invalid property" "$HOME/log.txt"; then
  echo "::error::QML problems at start-up"; exit 1
fi
echo "Smoke test passed"
