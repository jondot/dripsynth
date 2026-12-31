#!/bin/bash
# Makes the Mac installer. Only runs on a Mac.
#
#   plugin/mac/installer.sh FOLDER FILE.pkg    FOLDER holds the signed drip.vst3, drip.component, drip.clap and drip.app
#
# It installs for one person, in their own Library and Applications, so it asks for no password and replaces a copy
# they put there by hand.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
version=$(cat "$here/../../VERSION")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/parts" "$work/words"

part() { # name, bundle, folder
    mkdir "$work/$1"
    ditto "$from/$2" "$work/$1/$2"
    # Without this the installer looks for a copy anywhere on the disk and updates that one instead,
    # and never puts an older version back.
    pkgbuild --quiet --analyze --root "$work/$1" "$work/$1.plist"
    plutil -replace 0.BundleIsRelocatable -bool NO "$work/$1.plist"
    plutil -replace 0.BundleIsVersionChecked -bool NO "$work/$1.plist"
    pkgbuild --quiet --root "$work/$1" --component-plist "$work/$1.plist" --identifier "synth.drip.$1.pkg" \
        --version "$version" --install-location "$3" "$work/parts/$1.pkg"
}

from=$1
part vst3 drip.vst3 /Library/Audio/Plug-Ins/VST3
part au drip.component /Library/Audio/Plug-Ins/Components
part clap drip.clap /Library/Audio/Plug-Ins/CLAP
part app drip.app /Applications
cp "$here/installer.html" "$work/words/welcome.html"
cp "$here/installed.html" "$work/words/conclusion.html"
sed "s/VERSION/$version/" "$here/installer.xml" > "$work/installer.xml"
productbuild --quiet --distribution "$work/installer.xml" --resources "$work/words" --package-path "$work/parts" "$2"
