#!/usr/bin/env bash
# Builds drip into ./out.
#
#   ./build.sh app       out/drip.html, the app: open it in a browser
#   ./build.sh plugin    the plugins for the computer this runs on (Linux, or a Mac with Apple silicon)
#   ./build.sh linux     those for this Linux computer's kind (Intel/AMD or ARM)
#   ./build.sh windows | mac    those for one of these, both kinds, from x86-64 Linux
#
# The plugins are out/drip.vst3, which holds every system that was built, out/clap/<system>/drip.clap
# and, for a Mac, out/drip.component, the Audio Unit. out/app/<system> has drip as a program of its own.
#
# Everything needs Blood 0.0.26 (https://blood-lang.org). Linux needs the X11 headers.
# From Linux, Windows also needs zig 0.17, clang and LLVM 18; the Mac needs those and lld 18.
set -euo pipefail
cd "$(dirname "$0")"
root=$PWD out=$PWD/out work=$PWD/out/work
zig=${ZIG:-zig}
warn="-Wall -Wextra"
mkdir -p "$work"
export BLOOD_CPU=${BLOOD_CPU:-generic} # so it also runs on computers older than this one

blood_build() { (cd "$root/core" && blood build drip "$@"); }

header() {
    blood_build --emit cdylib --emit-header "$work/drip.h" -o "$work/native"
    echo "#define DRIP_VERSION \"$(cat VERSION)\"" > "$work/version.h"
}

app() {
    blood_build --target wasm32-unknown-unknown --emit cdylib -o "$work/drip.wasm"
    python3 web/build.py "$work/drip.wasm" out/drip.html
}

bundle() { # folder, name, file
    mkdir -p "out/drip.vst3/Contents/$1" out/drip.vst3/Contents/Resources
    cp plugin/vst3_c_api.LICENSE.txt LICENSE NOTICE licenses/Apache-2.0.txt out/drip.vst3/Contents/Resources/
    cp plugin/clap/LICENSE out/drip.vst3/Contents/Resources/clap.LICENSE.txt
    cp "$3" "out/drip.vst3/Contents/$1/$2"
}

linux() {
    local dir=$work/linux
    mkdir -p "$dir"
    blood_build --emit staticlib -o "$dir/core.a"
    ${CC:-cc} -std=c11 -D_GNU_SOURCE -O2 $warn -fPIC -fvisibility=hidden -shared -I"$work" \
        plugin/drip.c plugin/inner.c plugin/clap.c plugin/files.c plugin/window_x11.c "$dir/core.a" \
        -lX11 -lm -lpthread -ldl -Wl,-z,defs -Wl,--exclude-libs,ALL -Wl,--wrap=fmodf -s -o "$dir/drip.so"
    bundle "$(uname -m)-linux" drip.so "$dir/drip.so"
    mkdir -p "out/clap/$(uname -m)-linux"
    cp "$dir/drip.so" "out/clap/$(uname -m)-linux/drip.clap"

    local app=out/app/linux
    ${CC:-cc} -std=c11 -D_GNU_SOURCE -O2 $warn -fPIE -pie -I"$work" \
        plugin/drip.c plugin/inner.c plugin/files.c plugin/window_x11.c plugin/app.c plugin/app_x11.c "$dir/core.a" \
        -lX11 -lm -lpthread -ldl -Wl,-z,defs -Wl,--wrap=fmodf -s -o "$dir/drip"
    mkdir -p "$app"
    cp "$dir/drip" "$app/drip-$(uname -m)"
    cp plugin/icon/drip.png plugin/linux/install.sh "$app/"
    app_papers "$app"
}

app_papers() { cp plugin/vst3_c_api.LICENSE.txt LICENSE NOTICE licenses/Apache-2.0.txt "$1/"; } # what has to come with each copy

# Blood compiles for every system but asks for that system's own linker. This keeps the
# objects it hands to the linker, so that another one can join them.
objects() { # target, folder
    local dir=$2
    rm -rf "$dir"
    mkdir -p "$dir/bin" "$dir/objects"
    cat > "$dir/bin/clang" <<'W'
#!/usr/bin/env bash
for a in "$@"; do case $a in -c | --version | -v | -print* | -E) exec "$DRIP_CLANG" "$@" ;; esac; done
out= before=
for a in "$@"; do
    case $a in
        *.o) cp "$a" "$DRIP_OBJECTS/" ;;
        @*) for o in $(tr -d '"' < "${a#@}"); do [[ $o != *.o ]] || cp "$o" "$DRIP_OBJECTS/"; done ;;
    esac
    [[ $before != -o ]] || out=$a
    before=$a
done
: > "$out"
W
    chmod +x "$dir/bin/clang"
    # Blood takes the newest one it finds
    for v in 18 19 20 21 22; do cp "$dir/bin/clang" "$dir/bin/clang-$v"; done
    DRIP_CLANG=$(command -v clang-18) DRIP_OBJECTS=$dir/objects PATH=$dir/bin:$PATH \
        blood_build --target "$1" --emit cdylib -o "$dir/unlinked" || true
    ls "$dir"/objects/*.o > /dev/null
}

windows_half() { # Blood's name, zig's name, dlltool's name, the folder, the app
    local dir=$work/$4
    objects "windows-$1" "$dir"
    printf '%s\n' 'LIBRARY api-ms-win-core-synch-l1-2-0.dll' EXPORTS WaitOnAddress WakeByAddressSingle WakeByAddressAll > "$dir/sync.def"
    "$zig" dlltool -m "$3" -d "$dir/sync.def" -l "$dir/libsync.a"
    "$zig" cc -target "$2-windows-gnu" -std=c11 -O2 $warn -shared -s -I"$work" \
        plugin/drip.c plugin/inner.c plugin/clap.c plugin/files.c plugin/window_win32.c "$dir"/objects/*.o "$dir/libsync.a" \
        -lgdi32 -luser32 -lcomdlg32 -lole32 -lshell32 -luuid -o "$dir/drip.dll" &
    local other=$!
    local version=$(cat VERSION)
    sed "s/NUMBERS/${version//./,},0/; s/VERSION\"/$version\"/; s#\.\./icon#$root/plugin/icon#; s#\"app.man#\"$root/plugin/windows/app.man#" plugin/windows/app.rc > "$dir/app.rc"
    (cd "$dir" && "$zig" rc app.rc app.res) # it takes a path that begins with / for an option
    "$zig" cc -target "$2-windows-gnu" -std=c11 -O2 $warn -s -Wl,--subsystem,windows -I"$work" \
        plugin/drip.c plugin/inner.c plugin/files.c plugin/window_win32.c plugin/app.c plugin/app_win32.c "$dir"/objects/*.o "$dir/libsync.a" "$dir/app.res" \
        -lgdi32 -luser32 -lcomdlg32 -lole32 -lshell32 -luuid -lwinmm -lavrt -o "$dir/drip.exe"
    wait $other
    bundle "$4" drip.vst3 "$dir/drip.dll"
    mkdir -p "out/clap/$4"
    cp "$dir/drip.dll" "out/clap/$4/drip.clap"
    mkdir -p out/app/windows
    cp "$dir/drip.exe" "out/app/windows/$5"
}

windows() {
    windows_half x64 x86_64 i386:x86-64 x86_64-win drip.exe &
    local other=$!
    windows_half arm64 aarch64 arm64 arm64-win drip-arm64.exe
    wait $other
    app_papers out/app/windows
}

mac_bundles() {
    bundle MacOS drip "$1/vst3"
    mac_about vst3 out/drip.vst3
    mac_bundle clap out/clap/mac/drip.clap "$1/clap"
    mac_bundle au out/drip.component "$1/au"
    # An Audio Unit says what it is in here, with its version as a number.
    local major minor patch about=out/drip.component/Contents/Info.plist
    IFS=. read -r major minor patch < VERSION
    sed "s/NUMBER/$((major << 16 | minor << 8 | patch))/" plugin/mac/au.plist > "$work/au.plist"
    sed "/<key>LSMinimumSystemVersion/r $work/au.plist" "$about" > "$work/Info.plist"
    cp "$work/Info.plist" "$about"

    local app=out/app/mac/drip.app/Contents
    mkdir -p "$app/MacOS" "$app/Resources"
    cp "$1/app" "$app/MacOS/drip"
    cp plugin/icon/drip.icns "$app/Resources/"
    app_papers "$app/Resources"
    sed "s/VERSION/$(cat VERSION)/" plugin/mac/program.plist > "$app/Info.plist"
    printf 'APPL????' > "$app/PkgInfo"
}

mac_about() { # format, bundle
    sed "s/VERSION/$(cat VERSION)/; s/FORMAT/$1/" plugin/mac/Info.plist > "$2/Contents/Info.plist"
    printf 'BNDL????' > "$2/Contents/PkgInfo"
}

mac_bundle() { # format, bundle, file
    mkdir -p "$2/Contents/MacOS" "$2/Contents/Resources"
    cp plugin/vst3_c_api.LICENSE.txt LICENSE NOTICE licenses/Apache-2.0.txt "$2/Contents/Resources/"
    cp plugin/clap/LICENSE "$2/Contents/Resources/clap.LICENSE.txt"
    cp "$3" "$2/Contents/MacOS/drip"
    mac_about "$1" "$2"
}

empty_library() { # name, where a Mac keeps it
    cat <<T
--- !tapi-tbd
tbd-version:     4
targets:         [ x86_64-macos, arm64-macos ]
install-name:    '$2'
exports:
  - targets:         [ x86_64-macos, arm64-macos ]
    symbols:         [ _drip_unused_$1 ]
...
T
}

mac_half() { # Blood's name, zig's name, the linker's name
    local dir=$work/mac-$3 lib=$work/mac-lib
    objects "macos-$1" "$dir"
    local cc=("$zig" cc -target "$2-macos.15.0" -O2 $warn -Wno-four-char-constants -fPIC -fvisibility=hidden -I"$work") part format
    for part in drip inner clap au files app; do "${cc[@]}" -std=c11 -c "plugin/$part.c" -o "$dir/$part.o"; done
    for part in au_view app_mac; do "${cc[@]}" -c "plugin/$part.m" -o "$dir/$part.o"; done
    for format in vst3 clap au app; do
        "${cc[@]}" $(own_view $format) -c plugin/window_mac.m -o "$dir/window-$format.o"
        # The names of the system's own functions are looked up when the plugin loads, as the lists of them come only with Xcode.
        ld64.lld-18 -arch "$3" -platform_version macos 15.0 15.0 -adhoc_codesign -dead_strip -S -undefined dynamic_lookup \
            $(if [[ $format != app ]]; then echo -bundle $(printf -- '-exported_symbol %s ' $(mac_exports $format)); fi) \
            $(for part in $(mac_parts $format); do echo "$dir/$part.o"; done) "$dir/window-$format.o" "$dir"/objects/*.o "$lib"/*.tbd -o "$dir/$format"
    done
}

# On a Mac each format has a file of its own, with only what it needs.
mac_parts() { case $1 in vst3) echo drip files ;; clap) echo drip inner clap files ;; au) echo drip inner au au_view files ;; app) echo drip inner files app app_mac ;; esac; }
mac_exports() { case $1 in vst3) echo _GetPluginFactory _bundleEntry _bundleExit ;; clap) echo _clap_entry ;; au) echo _DripAudioUnit ;; esac; }
# A host may load more than one of them, and all share its list of class names.
own_view() { echo "-DDripSynthEditorView_1=DripSynthEditorView_$1_1"; }

mac() {
    local lib=$work/mac-lib libc
    mkdir -p "$lib"
    libc=$("$zig" env | sed -n 's/.*lib_dir.*"\(.*\)".*/\1/p')/libc/darwin/libSystem.tbd
    perl -0pe 's/,\s*arm64e\.x1-\w+//g; s/arm64e\.x1-\w+,\s*//g' "$libc" > "$lib/libSystem.tbd" # newer than lld 18 knows
    empty_library AppKit /System/Library/Frameworks/AppKit.framework/Versions/C/AppKit > "$lib/AppKit.tbd"
    empty_library QuartzCore /System/Library/Frameworks/QuartzCore.framework/Versions/A/QuartzCore > "$lib/QuartzCore.tbd"
    empty_library objc /usr/lib/libobjc.A.dylib > "$lib/objc.tbd"
    empty_library CoreFoundation /System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation > "$lib/CoreFoundation.tbd"
    empty_library AudioToolbox /System/Library/Frameworks/AudioToolbox.framework/Versions/A/AudioToolbox > "$lib/AudioToolbox.tbd"
    empty_library CoreMIDI /System/Library/Frameworks/CoreMIDI.framework/Versions/A/CoreMIDI > "$lib/CoreMIDI.tbd"
    mac_half arm64 aarch64 arm64 &
    local other=$!
    mac_half x64 x86_64 x86_64
    wait $other
    mkdir -p "$work/mac"
    local format
    for format in vst3 clap au app; do llvm-lipo-18 -create "$work/mac-arm64/$format" "$work/mac-x86_64/$format" -output "$work/mac/$format"; done
    mac_bundles "$work/mac"
}

mac_here() {
    local dir=$work/mac-here
    mkdir -p "$dir"
    blood_build --emit staticlib -o "$dir/core.a"
    local format part one
    for format in vst3 clap au app; do
        local files=(plugin/window_mac.m)
        for part in $(mac_parts $format); do
            for one in plugin/"$part".[cm]; do [[ ! -f $one ]] || files+=("$one"); done
        done
        clang -O2 $warn -Wno-four-char-constants -fvisibility=hidden -I"$work" $(own_view $format) "${files[@]}" "$dir/core.a" \
            $(if [[ $format != app ]]; then echo -bundle $(printf -- '-Wl,-exported_symbol,%s ' $(mac_exports $format)); fi) \
            -framework Cocoa -framework QuartzCore -framework AudioToolbox -framework CoreMIDI -o "$dir/$format"
    done
    mac_bundles "$dir"
    for one in out/drip.vst3 out/clap/mac/drip.clap out/drip.component out/app/mac/drip.app; do codesign --force --sign - "$one"; done
}

case ${1:-} in
    app) app ;;
    linux | windows | mac) header; "$1" ;;
    plugin) header; if [[ $(uname) == Darwin ]]; then mac_here; else linux; fi ;;
    *) sed -n '2,13s/^# \{0,1\}//p' build.sh; exit 1 ;;
esac
