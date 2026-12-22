# DreamboxRcu

Android remote control app for Dreambox Bluetooth (BLE) RCUs with voice input bridge support.

## Features
- Bluetooth Low Energy (BLE) bridge for Dreambox remote controls (`BleBridge`, `dreamble_jni`)
- Voice button / audio bridge service (`VoiceBridgeService`)
- Lightweight direct command-line build (`clang` + `aapt2` + `javac` + `d8` + `zipalign` + `apksigner`) without Gradle

## Project Structure
- `src/de/dreambox/rcu/` – Java activities, BLE bridge, and voice service
- `jni/` – Native C JNI bindings (`dreamble_jni.c`) for `armeabi-v7a` and `arm64-v8a`
- `res/` – App icons, TV banner, and string resources
- `build.sh` – Direct APK build script

## Building
1. Adjust `PROJ`, `SDK_JAR`, `NDK_BIN`, `TOOLS`, and `SEC` in `build.sh` to match your local Android SDK/NDK and signing key paths.
2. Run:
   ./build.sh

This compiles the native JNI libraries, resources, and Java classes into `DreamboxRcu.apk`.
