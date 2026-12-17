#!/bin/bash
# Compile Ampire (VST3 + AU) en local, sans Internet. Prerequis : Xcode et CMake (brew install cmake).
cd "$(dirname "$0")" || exit 1
cmake -B build -G Xcode && cmake --build build --config Release --target Ampire_VST3 Ampire_AU -- -quiet || { echo "ECHEC de la compilation"; exit 1; }
mkdir -p out && rm -rf "out/Ampire.vst3" "out/Ampire.component"
cp -R "build/Ampire_artefacts/Release/VST3/Ampire.vst3" out/
[ -d "build/Ampire_artefacts/Release/AU/Ampire.component" ] && cp -R "build/Ampire_artefacts/Release/AU/Ampire.component" out/
codesign --force --deep --sign - "out/Ampire.vst3"; [ -d "out/Ampire.component" ] && codesign --force --deep --sign - "out/Ampire.component"
echo "Termine : dossier out (VST3 dans ~/Library/Audio/Plug-Ins/VST3, AU dans ~/Library/Audio/Plug-Ins/Components)"
