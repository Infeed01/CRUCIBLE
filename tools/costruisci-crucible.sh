#!/bin/bash
# CRUCIBLE: compila il plugin su questo Mac e crea l'installer nella cartella CRUCIBLE.
# Non installa niente nel sistema: lavora in ~/Library/Caches/INFEED-build (si puo cancellare quando vuoi).
OUT="$HOME/Desktop/INFEED PLUGINS/CRUCIBLE"; W="$HOME/Library/Caches/INFEED-build"; LOG="$OUT/build-log.txt"
mkdir -p "$W" "$OUT" || exit 1
main() {
  set -e
  trap 'echo; echo "FERMATO alla riga $LINENO. Scrivi a Claude: si e fermato."' ERR
  echo "== $(date) · macOS $(sw_vers -productVersion) · $(uname -m)"
  if ! xcrun --find clang++ >/dev/null 2>&1 || ! xcrun --find git >/dev/null 2>&1; then
    echo "Mancano gli strumenti di Apple. Si apre una finestra: premi Installa, aspetta la fine e rilancia lo stesso comando."
    xcode-select --install || true; echo "ESITO: STRUMENTI_MANCANTI"; exit 3
  fi
  xcrun clang++ --version | head -1

  CM="$(command -v cmake || true)"
  if [ -z "$CM" ]; then
    V=3.31.6; D="$W/cmake-$V-macos-universal"; CM="$D/CMake.app/Contents/bin/cmake"
    if [ ! -x "$CM" ]; then
      echo "== Scarico CMake $V (resta solo nella cartella di lavoro)"
      curl -fL --progress-bar -o "$W/cmake.tgz" "https://github.com/Kitware/CMake/releases/download/v$V/cmake-$V-macos-universal.tar.gz"
      echo "330b9514f5112e5ed4fb08b8b05803b776fd9b539a6ae12927d14dcc0ee2ba8d  $W/cmake.tgz" | shasum -a 256 -c -
      tar -xzf "$W/cmake.tgz" -C "$W"
    fi
  fi
  "$CM" --version | head -1

  echo "== Scarico il codice"
  cd "$W"
  if [ -d src/.git ]; then git -C src fetch -q --depth 1 origin main; git -C src reset -q --hard origin/main; else rm -rf src; git clone -q --depth 1 https://github.com/Infeed01/CRUCIBLE.git src; fi
  cd src; VER=$(sed -n 's/.*project(CRUCIBLE VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
  echo "CRUCIBLE $VER, commit $(git rev-parse --short HEAD)"

  echo "== Provo motore ed effetti"
  T="$W/t"; mkdir -p "$T"
  xcrun clang++ -std=c++17 -O2 -w -o "$T/et" tests/engine_test.cpp; "$T/et" > "$T/et.txt" || { cat "$T/et.txt"; false; }; tail -1 "$T/et.txt"
  xcrun clang++ -std=c++17 -O2 -w -o "$T/ft" tests/fx_test.cpp; "$T/ft" > "$T/ft.txt" || { cat "$T/ft.txt"; false; }; tail -1 "$T/ft.txt"

  echo "== Compilo (Apple Silicon + Intel): e la parte lunga"
  B="$W/build"
  "$CM" -S . -B "$B" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
  "$CM" --build "$B" --parallel "$(sysctl -n hw.ncpu)"

  echo "== Preparo l'installer"
  A="$B/Crucible_artefacts/Release"; P="$W/pkg"; rm -rf "$P"; mkdir -p "$P/vst3root" "$P/auroot" "$P/scripts" "$P/res"
  cp -R "$A/VST3/CRUCIBLE.vst3" "$P/vst3root/"; cp -R "$A/AU/CRUCIBLE.component" "$P/auroot/"
  export COPYFILE_DISABLE=1; xattr -cr "$P"
  for b in "$P/vst3root/CRUCIBLE.vst3" "$P/auroot/CRUCIBLE.component"; do codesign --force --deep --sign - "$b"; codesign --verify --deep "$b"; lipo -archs "$b/Contents/MacOS/CRUCIBLE"; done
  cp installer/mac/postinstall "$P/scripts/"; chmod +x "$P/scripts/postinstall"; cp installer/mac/welcome.txt "$P/res/"
  for k in vst3 au; do pkgbuild --analyze --root "$P/${k}root" "$P/$k.plist" >/dev/null; plutil -replace 0.BundleIsRelocatable -bool NO "$P/$k.plist"; done
  pkgbuild --root "$P/vst3root" --component-plist "$P/vst3.plist" --identifier com.infeed.crucible.vst3 --version "$VER" --install-location /Library/Audio/Plug-Ins/VST3 --scripts "$P/scripts" "$P/vst3.pkg"
  pkgbuild --root "$P/auroot" --component-plist "$P/au.plist" --identifier com.infeed.crucible.au --version "$VER" --install-location /Library/Audio/Plug-Ins/Components --scripts "$P/scripts" "$P/au.pkg"
  N="CRUCIBLE-$VER-Mac-Installer.pkg"
  productbuild --distribution installer/mac/distribution.xml --resources "$P/res" --package-path "$P" "$W/$N"

  echo "== Controllo il VST3 con pluginval"
  PV="$W/pluginval.app/Contents/MacOS/pluginval"; R="non eseguito"
  if [ ! -x "$PV" ]; then curl -fsL -o "$W/pv.zip" https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval_macOS.zip && unzip -qo "$W/pv.zip" -d "$W" || true; fi
  if [ -x "$PV" ]; then if "$PV" --strictness-level 5 --skip-gui-tests --validate "$P/vst3root/CRUCIBLE.vst3" > "$W/pluginval.txt" 2>&1; then R=ok; else R=FALLITO; tail -25 "$W/pluginval.txt"; fi; fi
  echo "PLUGINVAL VST3: $R"
  if [ "$R" = FALLITO ]; then echo "ESITO: CONTROLLO_FALLITO (installer non consegnato, il vecchio resta)"; exit 4; fi

  cp "$W/$N" "$OUT/"
  for f in "$OUT"/CRUCIBLE-*-Mac-Installer.pkg; do [ "$f" = "$OUT/$N" ] || { rm "$f"; echo "Tolto il vecchio $(basename "$f")"; }; done
  echo; echo "ESITO: FATTO. $N e nella cartella CRUCIBLE."; open -R "$OUT/$N" || true
}
( main ) 2>&1 | tee "$LOG"
