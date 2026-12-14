#!/bin/sh
# Builds Better Aiming (derNeonLeon, CC0, https://github.com/derNeonLeon/foxhollow-better-aiming, v1.2.0, with
# Pocket-Hollow gyro / Y-axis fixes) for Android arm64 and packs it as an APK asset.
set -e
cd "$(dirname "$0")"
ROOT="$(cd ../../.. && pwd -W 2>/dev/null || pwd)"
NDK="$(ls -d "${ANDROID_SDK:-$HOME/AppData/Local/Android/Sdk}"/ndk/*/toolchains/llvm/prebuilt/*/bin | tail -1)"
rm -rf out && mkdir -p out/lib/linux-arm64
"$NDK/clang" --target=aarch64-linux-android28 -shared -fPIC -O2 -std=gnu11 -fsigned-char -fcommon -ffp-contract=off \
  -w -Wno-error=incompatible-pointer-types -DANDROID -DTARGET_PC -DVERSION_GSAE01 -DBUILD_VERSION=0 -DNDEBUG \
  -include "$ROOT/port/include/foxhollow_compat.h" -Iinclude -I"$ROOT/port/include" \
  -I"$ROOT/extern/aurora/include" -I"$ROOT/game/include" -I"$ROOT/game" \
  -Wl,-z,max-page-size=16384 src/better_aiming.c -o out/lib/linux-arm64/mod.so -lm
cp mod.json LICENSE out/
python -I -c 'import zipfile
with zipfile.ZipFile("'"$ROOT"'/platforms/android/app/src/main/assets/bundled_better_aiming.zip","w",zipfile.ZIP_DEFLATED) as z:
    for n in ("mod.json","LICENSE","lib/linux-arm64/mod.so"):
        i=zipfile.ZipInfo(n,(2026,1,1,0,0,0)); i.compress_type=zipfile.ZIP_DEFLATED; z.writestr(i,open("out/"+n,"rb").read())'
rm -rf out
