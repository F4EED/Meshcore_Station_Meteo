#!/usr/bin/env bash
# Compagnon Bluetooth Vision Master E290, même pin MeshCore que la station.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
MESH="$ROOT/build/MeshCore"
PIN="81dbae592ffad40b4212bc0b37e82b38da08f4bc"
REPO="https://github.com/meshcore-dev/MeshCore.git"

if command -v pio >/dev/null 2>&1; then
  PIO=(pio)
elif [[ -x "${HOME}/.platformio/penv/Scripts/pio.exe" ]]; then
  PIO=("${HOME}/.platformio/penv/Scripts/pio.exe")
elif [[ -x "${HOME}/.local/bin/pio" ]]; then
  PIO=("${HOME}/.local/bin/pio")
elif command -v platformio >/dev/null 2>&1; then
  PIO=(platformio)
else
  echo "PlatformIO est absent. Installer pio, puis relancer ./scripts/build-companion.sh" >&2
  exit 1
fi

mkdir -p "$ROOT/build"
if [[ ! -d "$MESH/.git" ]]; then
  git clone --filter=blob:none "$REPO" "$MESH"
fi
git -C "$MESH" fetch --depth 1 origin "$PIN"
git -C "$MESH" checkout --detach "$PIN"
git -C "$MESH" reset --hard "$PIN"
git -C "$MESH" apply --whitespace=nowarn "$ROOT/firmware/patches/companion-meteo.patch"

rm -rf "$MESH/examples/companion_meteo"
mkdir -p "$MESH/examples/companion_meteo" "$MESH/examples/station_meteo" "$MESH/variants/heltec_e290_meteo"
cp "$ROOT"/firmware/companion/*.h "$ROOT"/firmware/companion/*.cpp "$MESH/examples/companion_meteo/"
cp "$ROOT"/firmware/station/*.h "$MESH/examples/station_meteo/"
cp "$ROOT/firmware/companion/platformio.ini" "$MESH/variants/heltec_e290_meteo/platformio.ini"

( cd "$MESH" && "${PIO[@]}" run -e Heltec_E290_meteo_companion_ble )

OUT="$MESH/.pio/build/Heltec_E290_meteo_companion_ble"
BIN="$OUT/firmware.bin"
if [[ ! -f "$BIN" ]]; then
  echo "Compilation terminée, binaire introuvable à $BIN" >&2
  exit 1
fi

VER="$(sed -n "s/.*FIRMWARE_VERSION='\"\([^\"]*\)\"'.*/\1/p" "$ROOT/firmware/companion/platformio.ini")"
if [[ -z "$VER" ]]; then
  echo "FIRMWARE_VERSION introuvable dans firmware/companion/platformio.ini" >&2
  exit 1
fi

# Image complète à écrire en 0x0 : mêmes adresses que pio run -t upload.
PKG="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/packages"
python3 "$PKG/tool-esptoolpy/esptool.py" --chip esp32s3 merge_bin -o "$OUT/firmware-merged.bin" \
  --flash_mode keep --flash_freq keep --flash_size keep \
  0x0 "$OUT/bootloader.bin" 0x8000 "$OUT/partitions.bin" \
  0xe000 "$PKG/framework-arduinoespressif32/tools/partitions/boot_app0.bin" 0x10000 "$BIN"

mkdir -p "$ROOT/firmware/releases"
cp "$BIN" "$ROOT/firmware/releases/${VER}.bin"
cp "$OUT/firmware-merged.bin" "$ROOT/firmware/releases/${VER}-complet.bin"
echo "BIN: $ROOT/firmware/releases/${VER}.bin (0x10000)"
echo "BIN: $ROOT/firmware/releases/${VER}-complet.bin (0x0)"
