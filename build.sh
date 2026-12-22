#!/usr/bin/env bash
set -e
PROJ="/media/emanuel/ssd/DreamboxRcu"
SDK_JAR="/home/emanuel/Android/Sdk/platforms/android-29/android.jar"
NDK_BIN="/home/emanuel/Android/Sdk/ndk/21.1.6352462/toolchains/llvm/prebuilt/linux-x86_64/bin"
TOOLS="/media/emanuel/ssd/android/lineage/out/host/linux-x86/bin"

rm -rf "$PROJ/build"
mkdir -p "$PROJ/build/gen" "$PROJ/build/classes" "$PROJ/build/apk/lib/armeabi-v7a" "$PROJ/build/apk/lib/arm64-v8a"

"$NDK_BIN/armv7a-linux-androideabi29-clang" -shared -fPIC -O2 -I"$PROJ/jni" \
    "$PROJ/jni/dreamble_jni.c" -llog -o "$PROJ/build/apk/lib/armeabi-v7a/libdreamble.so"
"$NDK_BIN/aarch64-linux-android29-clang" -shared -fPIC -O2 -I"$PROJ/jni" \
    "$PROJ/jni/dreamble_jni.c" -llog -o "$PROJ/build/apk/lib/arm64-v8a/libdreamble.so"

"$TOOLS/aapt2" compile --dir "$PROJ/res" -o "$PROJ/build/res.zip"
"$TOOLS/aapt2" link -o "$PROJ/build/unsigned.apk" \
    -I "$SDK_JAR" --manifest "$PROJ/AndroidManifest.xml" \
    --java "$PROJ/build/gen" "$PROJ/build/res.zip"

javac --release 11 -cp "$SDK_JAR" -d "$PROJ/build/classes" \
    "$PROJ/src/de/dreambox/rcu/BleBridge.java" \
    "$PROJ/src/de/dreambox/rcu/MainActivity.java" \
    "$PROJ/src/de/dreambox/rcu/VoiceBridgeService.java"

"$TOOLS/d8" --min-api 26 --output "$PROJ/build/apk" $(find "$PROJ/build/classes" -name "*.class")

python3 - << 'PY'
import zipfile
proj = "/media/emanuel/ssd/DreamboxRcu"
with zipfile.ZipFile(f"{proj}/build/unsigned.apk", "r") as zin, \
     zipfile.ZipFile(f"{proj}/build/aligned.apk", "w") as zout:
    for item in zin.infolist():
        zout.writestr(item, zin.read(item.filename))
    zout.write(f"{proj}/build/apk/classes.dex", "classes.dex", compress_type=zipfile.ZIP_DEFLATED)
    for abi in ("armeabi-v7a", "arm64-v8a"):
        zi = zipfile.ZipInfo(f"lib/{abi}/libdreamble.so")
        zi.compress_type = zipfile.ZIP_STORED
        zout.writestr(zi, open(f"{proj}/build/apk/lib/{abi}/libdreamble.so", "rb").read())
PY

SEC="/media/emanuel/ssd/android/lineage/build/make/target/product/security"
"$TOOLS/zipalign" -f -p 4 "$PROJ/build/aligned.apk" "$PROJ/build/pagealigned.apk"
"$TOOLS/apksigner" sign --key "$SEC/platform.pk8" --cert "$SEC/platform.x509.pem" --out "$PROJ/DreamboxRcu.apk" "$PROJ/build/pagealigned.apk"
ls -lh "$PROJ/DreamboxRcu.apk"
