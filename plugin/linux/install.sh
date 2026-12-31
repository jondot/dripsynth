#!/bin/sh
# Puts drip among your programs. It needs no password: everything goes into your own folders.
#
#   ./install.sh           install it
#   ./install.sh remove    take it away again
set -eu
cd "$(dirname "$0")"
data=${XDG_DATA_HOME:-$HOME/.local/share} bin=$HOME/.local/bin
icon=$data/icons/hicolor/256x256/apps/drip-synth.png entry=$data/applications/drip-synth.desktop

if [ "${1:-}" = remove ]; then
    rm -f "$bin/drip-synth" "$icon" "$entry"
    echo "drip is gone. Your sounds are still there."
    exit
fi

mkdir -p "$bin" "$(dirname "$icon")" "$(dirname "$entry")"
cp "drip-$(uname -m)" "$bin/drip-synth.new"
chmod 755 "$bin/drip-synth.new"
mv -f "$bin/drip-synth.new" "$bin/drip-synth" # so it also works while drip runs
cp drip.png "$icon"
cat > "$entry" <<D
[Desktop Entry]
Type=Application
Name=drip
GenericName=Synthesizer
Comment=A small synthesizer with a character
Exec="$bin/drip-synth"
Icon=drip-synth
Categories=AudioVideo;Audio;Midi;Music;
Keywords=synth;midi;drum machine;music;
StartupWMClass=drip
Terminal=false
D
if command -v update-desktop-database > /dev/null; then update-desktop-database -q "$(dirname "$entry")" || true; fi
echo "drip is now among your programs."
