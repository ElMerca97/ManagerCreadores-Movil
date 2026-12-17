#!/bin/bash
# Compila libmain.so (arm64) y arma ManagerCreadores_Movil.apk sin Gradle.
# Uso: bash android/build.sh [lib|apk|all]   (por defecto all). Herramientas en C:\dev\android-tools.
set -e
T=/c/dev/android-tools
SDK=$T/sdk
NDK=$SDK/ndk/27.3.13750724
BT=$SDK/build-tools/36.1.0
JAR=$SDK/platforms/android-36/android.jar
J=$T/jdk17/bin
R=$(cd "$(dirname "$0")/.." && pwd)
A=$R/android
OUT=$R/build_android
B=$OUT/apk
w() { cygpath -w "$1"; }
CMAKE=$(ls -d /c/dev/vcpkg/downloads/tools/cmake-*/*/bin/cmake.exe | tail -1)
NINJA=$(ls -d /c/dev/vcpkg/downloads/tools/ninja*/ninja.exe /c/dev/vcpkg/downloads/tools/ninja-*/*/ninja.exe 2>/dev/null | tail -1)
STEP=${1:-all}
mkdir -p "$OUT"

if [ "$STEP" = lib ] || [ "$STEP" = all ]; then
  "$CMAKE" -G Ninja -S "$(w "$R")" -B "$(w "$OUT/lib")" -DCMAKE_MAKE_PROGRAM="$(w "$NINJA")" \
    -DCMAKE_TOOLCHAIN_FILE=C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake \
    -DVCPKG_CHAINLOAD_TOOLCHAIN_FILE="$(w "$NDK")/build/cmake/android.toolchain.cmake" \
    -DVCPKG_TARGET_TRIPLET=arm64-android-release -DVCPKG_OVERLAY_TRIPLETS=C:/dev/vcpkg/triplets/community \
    -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_shared -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 > "$OUT/cmake.log" 2>&1 \
    || { tail -30 "$OUT/cmake.log"; exit 1; }
  "$CMAKE" --build "$(w "$OUT/lib")" -j 6
fi

if [ "$STEP" = apk ] || [ "$STEP" = all ]; then
  rm -rf "${B:?}"; mkdir -p "$B/classes" "$B/assets" "$B/lib/arm64-v8a"
  # Java de SDL + MainActivity -> classes.dex
  "$J/javac" -encoding UTF-8 -nowarn -source 11 -target 11 -classpath "$(w "$JAR")" -d "$(w "$B/classes")" $(find "$A/java" -name '*.java' | while read -r f; do w "$f"; done) 2>&1 | grep -v "^warning\|^Note\|^[0-9]* warning" || true
  cmd //c "$(w "$BT/d8.bat")" --release --min-api 28 --lib "$(w "$JAR")" --output "$(w "$B")" $(find "$B/classes" -name '*.class' | while read -r f; do w "$f"; done)
  # datos del juego (versión lite: sin video de intro ni música de menú)
  cp -r "$R/data/." "$B/assets/"
  # ni el estadio del amistoso ("Estadio Mundial"): en la lite solo hay carrera
  rm -rf "$B/assets/media/intro" "$B/assets/media/music" "$B/assets/media/objects/stadiums/test"
  # escudos y camisetas de la liga Reales (no están en git): del juego de PC
  [ -d /c/dev/ManagerCreadores/data/databases/default/images_teams/reales ] && \
    cp -r /c/dev/ManagerCreadores/data/databases/default/images_teams/reales/. "$B/assets/databases/default/images_teams/reales/"
  # assets.txt = lo que se copia al celular la primera vez; los modelos .ase (300 MB) no: el juego los lee del APK
  (cd "$B/assets" && { date +%Y%m%d%H%M%S; find . -type f ! -name "*.ase" | sed 's|^\./||'; } > "$B/assets.txt") && mv "$B/assets.txt" "$B/assets/"
  # recursos + manifiesto + assets
  "$BT/aapt2.exe" compile --dir "$(w "$A/res")" -o "$(w "$B/res.zip")"
  "$BT/aapt2.exe" link --debug-mode -I "$(w "$JAR")" --manifest "$(w "$A/AndroidManifest.xml")" \
    -o "$(w "$B/unsigned.apk")" "$(w "$B/res.zip")"
  "$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-strip.exe" -o "$(w "$B/lib/arm64-v8a/libmain.so")" "$(w "$OUT/lib/libmain.so")"
  cp "$NDK/toolchains/llvm/prebuilt/windows-x86_64/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so" "$B/lib/arm64-v8a/"
  (cd "$B" && "$J/jar" ufM unsigned.apk classes.dex lib/arm64-v8a/libmain.so lib/arm64-v8a/libc++_shared.so assets)
  "$BT/zipalign.exe" -f -p 4 "$(w "$B/unsigned.apk")" "$(w "$B/aligned.apk")"
  # firma de depuración (para instalar a mano o con adb; no sirve para Play Store)
  KS=$T/debug.keystore
  [ -f "$KS" ] || "$J/keytool" -genkeypair -keystore "$(w "$KS")" -storepass android -keypass android -alias debug \
    -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US" > /dev/null
  cmd //c "$(w "$BT/apksigner.bat")" sign --ks "$(w "$KS")" --ks-pass pass:android --out "$(w "$OUT/ManagerCreadores_Movil.apk")" "$(w "$B/aligned.apk")"
  ls -l "$OUT/ManagerCreadores_Movil.apk"
fi
