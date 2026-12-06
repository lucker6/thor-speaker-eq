#!/usr/bin/env bash
# Build the quick settings tile APK without Gradle.
# Env: BUILD_TOOLS (dir with aapt2, d8, zipalign, apksigner), ANDROID_JAR,
#      VERSION_CODE, VERSION_NAME, optional KEYSTORE (PKCS12) + KEYSTORE_PASS.
# Usage: build_apk.sh <out.apk>
set -euo pipefail
OUT="$(realpath -m "${1:?output apk}")"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
: "${BUILD_TOOLS:?}" "${ANDROID_JAR:?}" "${VERSION_CODE:?}" "${VERSION_NAME:?}"
W="$(mktemp -d)"
trap 'rm -rf "$W"' EXIT

"$BUILD_TOOLS/aapt2" compile --dir "$ROOT/app/res" -o "$W/res.zip"
"$BUILD_TOOLS/aapt2" link -I "$ANDROID_JAR" --manifest "$ROOT/app/AndroidManifest.xml" \
    --min-sdk-version 30 --target-sdk-version 33 \
    --version-code "$VERSION_CODE" --version-name "$VERSION_NAME" \
    --java "$W/gen" -o "$W/base.apk" "$W/res.zip"
mkdir -p "$W/classes" "$W/dex"
mapfile -t SRC < <(find "$ROOT/app/src" "$W/gen" -name '*.java' | sort)
javac -Xlint:all -Werror --release 11 -classpath "$ANDROID_JAR" -d "$W/classes" "${SRC[@]}"
mapfile -t CLS < <(find "$W/classes" -name '*.class' | sort)
"$BUILD_TOOLS/d8" --release --min-api 30 --lib "$ANDROID_JAR" --output "$W/dex" "${CLS[@]}"
(cd "$W/dex" && zip -q -X "$W/base.apk" classes.dex)
"$BUILD_TOOLS/zipalign" -p -f 4 "$W/base.apk" "$W/aligned.apk"
if [ -n "${KEYSTORE:-}" ]; then
    "$BUILD_TOOLS/apksigner" sign --ks "$KEYSTORE" --ks-type PKCS12 --ks-pass env:KEYSTORE_PASS \
        --v1-signing-enabled false --v2-signing-enabled true --v3-signing-enabled true \
        --v4-signing-enabled false \
        --out "$OUT" "$W/aligned.apk"
    "$BUILD_TOOLS/apksigner" verify --print-certs "$OUT" | head -n 3
else
    cp "$W/aligned.apk" "$OUT"
    echo "unsigned: $OUT"
fi
