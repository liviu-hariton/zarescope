#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds a Zarescope.app ready to copy to another Apple Silicon Mac (M7),
# and packs it as a .zip and a .dmg. See docs/RELEASE.md.
#
#   tools/package.sh               Release build in build-release/, tests,
#                                  ad-hoc signature, checks, zip + dmg
#   tools/package.sh --skip-tests  the same without running the tests
#   tools/package.sh --notarize    signs with the Developer ID certificate and
#                                  has Apple notarize the app and the disk image
#
# Output: build-release/dist/Zarescope-<version>-arm64.{zip,dmg}
#
# Without --notarize the signature is ad-hoc ("-"): enough for this Mac and,
# after one confirmation, for others. --notarize needs a one-time setup
# (docs/RELEASE.md) and reads two optional variables:
#   ZARESCOPE_SIGN_IDENTITY    the certificate's name or SHA-1, when the keychain
#                              holds more than one Developer ID Application
#   ZARESCOPE_NOTARY_PROFILE   the notarytool keychain profile (default: zarescope)

set -eu

cd "$(dirname "$0")/.."
root=$(pwd)
build="$root/build-release"
skip_tests=0
notarize=0
for arg in "$@"; do
    case "$arg" in
        --skip-tests) skip_tests=1 ;;
        --notarize) notarize=1 ;;
        *) echo "unknown option: $arg" >&2; exit 2 ;;
    esac
done

step() { printf '\n==> %s\n' "$1"; }
fail() { printf 'package: %s\n' "$1" >&2; exit 1; }

# Sends a file to Apple's notary service and waits for the verdict. notarytool's
# exit code only says the upload worked, so the status itself is read.
notarize_file() {
    result=$(xcrun notarytool submit "$1" --keychain-profile "$profile" \
        --wait --timeout 1h --output-format json) || true
    status=$(printf '%s' "$result" | plutil -extract status raw - 2>/dev/null) || status=unknown
    id=$(printf '%s' "$result" | plutil -extract id raw - 2>/dev/null) || id=
    echo "$(basename "$1"): $status ${id:+($id)}"
    [ "$status" = Accepted ] && return 0
    if [ -n "$id" ]; then
        xcrun notarytool log "$id" --keychain-profile "$profile" >&2 || true
    else
        printf '%s\n' "$result" >&2
    fi
    fail "Apple did not notarize $(basename "$1")"
}

identity=-
profile=${ZARESCOPE_NOTARY_PROFILE:-zarescope}
if [ "$notarize" -eq 1 ]; then
    # Checked before the build, so a missing setup shows up at once.
    step "Checking the Developer ID certificate and the notary credentials"
    found=$(security find-identity -v -p codesigning | grep '"Developer ID Application: ' || true)
    if [ -n "${ZARESCOPE_SIGN_IDENTITY:-}" ]; then
        found=$(printf '%s\n' "$found" | grep -F -e "$ZARESCOPE_SIGN_IDENTITY" || true)
    fi
    [ -n "$found" ] || fail "no matching Developer ID Application certificate in the keychain (docs/RELEASE.md)"
    [ "$(printf '%s\n' "$found" | wc -l)" -eq 1 ] ||
        fail "several Developer ID Application certificates match; set ZARESCOPE_SIGN_IDENTITY to one SHA-1:
$found"
    identity=$(printf '%s\n' "$found" | awk '{print $2}')
    printf '%s\n' "$found"
    xcrun notarytool history --keychain-profile "$profile" >/dev/null ||
        fail "the notary profile \"$profile\" doesn't work (docs/RELEASE.md)"
fi

step "Configuring a Release build in build-release/"
cmake -S . -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null

step "Building"
cmake --build "$build"

if [ "$skip_tests" -eq 0 ]; then
    step "Running the tests"
    ctest --test-dir "$build" --output-on-failure
fi

app="$build/Zarescope.app"
exe="$app/Contents/MacOS/Zarescope"
version=$(plutil -extract CFBundleShortVersionString raw "$app/Contents/Info.plist")

step "Stripping local symbols"
# Keeps the exported ones crash reports need; drops everything that only
# helps a debugger (and any build-machine paths that come with it).
strip -x "$exe"

if [ "$notarize" -eq 1 ]; then
    step "Signing with the Developer ID, with the hardened runtime"
    timestamp=--timestamp # Apple's secure timestamp: notarization requires it
else
    step "Signing ad hoc, with the hardened runtime"
    timestamp=--timestamp=none
fi
# Extended attributes from this machine (quarantine tags naming the app a
# file was downloaded with, Finder info) don't belong in the bundle; the
# signature doesn't use them. macOS keeps com.apple.provenance, which the
# zip and the disk image leave out below.
xattr -cr "$app" 2>/dev/null || true
# The bundle is signed as a whole, so its resources (tokens, fonts,
# catalog) are sealed too: a changed file makes the signature fail.
codesign --force --sign "$identity" --options runtime "$timestamp" \
    --entitlements "$root/cmake/Zarescope.entitlements" "$app"
codesign --verify --strict --deep --verbose=1 "$app"

step "Checking the bundle"
# 1. Only system libraries: nothing outside /usr/lib and /System.
outside=$(otool -L "$exe" | tail -n +2 | awk '{print $1}' | grep -v -e '^/usr/lib/' -e '^/System/' || true)
[ -z "$outside" ] || fail "links to libraries outside macOS: $outside"
# 2. No path from this machine left inside (the user's home or the build tree).
if strings -a "$exe" | grep -q -e "$HOME" -e "$root"; then
    fail "the executable still contains paths from this machine"
fi
# 3. Apple Silicon, and the minimum macOS from the Info.plist.
lipo -archs "$exe" | grep -qx arm64 || fail "the executable isn't arm64-only"
minimum=$(plutil -extract LSMinimumSystemVersion raw "$app/Contents/Info.plist")
# 4. The location entitlement (Settings › Use my current location).
codesign -d --entitlements - "$app" 2>/dev/null | grep -q personal-information.location ||
    fail "the location entitlement is missing"
# 5. Everything the app reads at start-up is in the bundle.
for file in zarescope.tokens.json presets.json sat_catalog.json antenna_types.json Zarescope.icns \
            fonts/Inter-Regular.ttf fonts/JetBrainsMonoNL-Regular.ttf \
            help/guide.en.md help/guide.ro.md; do
    [ -f "$app/Contents/Resources/$file" ] || fail "missing from the bundle: $file"
done
echo "arm64, macOS $minimum or later, system libraries only, resources present"

step "Packing"
dist="$build/dist"
rm -rf "$dist"
mkdir -p "$dist"
name="Zarescope-$version-arm64"
if [ "$notarize" -eq 1 ]; then
    # The app goes first, on its own, so that its ticket can be stapled to it
    # before it is packed: a stapled app opens on a Mac that is offline.
    step "Notarizing the app (Apple usually answers in a few minutes)"
    ditto -c -k --norsrc --noextattr --keepParent "$app" "$dist/submit.zip"
    notarize_file "$dist/submit.zip"
    rm "$dist/submit.zip"
    xcrun stapler staple "$app"
    spctl --assess --type execute --verbose "$app"
    step "Packing the notarized app"
fi
# ditto keeps the bundle's structure and signature intact (plain zip doesn't);
# no extended attributes or resource forks go in (the signature is in the files).
ditto -c -k --norsrc --noextattr --keepParent "$app" "$dist/$name.zip"
# A disk image with the app and a link to /Applications, to drag it across.
stage="$dist/stage"
mkdir -p "$stage"
ditto --norsrc --noextattr "$app" "$stage/Zarescope.app"
ln -s /Applications "$stage/Applications"
hdiutil create -quiet -volname "Zarescope $version" -srcfolder "$stage" -format UDZO \
    -ov "$dist/$name.dmg"
rm -rf "$stage"

if [ "$notarize" -eq 1 ]; then
    step "Signing and notarizing the disk image"
    codesign --force --sign "$identity" --timestamp "$dist/$name.dmg"
    notarize_file "$dist/$name.dmg"
    xcrun stapler staple "$dist/$name.dmg"
    spctl --assess --type open --context context:primary-signature --verbose "$dist/$name.dmg"
fi

# Nothing from this machine travels in the zip: no AppleDouble (._) entries.
if unzip -Z1 "$dist/$name.zip" | grep -q '/\._'; then
    echo "The zip carries extended attributes (._ files)" >&2; exit 1
fi

step "Done"
ls -lh "$dist"
echo
if [ "$notarize" -eq 1 ]; then
    echo "Signed with the Developer ID and notarized: it opens on other Macs without"
    echo "a trip to System Settings."
else
    echo "Copy the .dmg (or .zip) to the other Mac. The first time, macOS asks for"
    echo "confirmation because the app isn't notarized: docs/RELEASE.md says how."
fi
