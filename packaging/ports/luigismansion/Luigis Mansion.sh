#!/bin/bash

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/luigismansion"
cd "$GAMEDIR"
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
# Bug reports come from log.txt alone: name the build and the device.
echo "Package: $(cat VERSION 2>/dev/null || echo unknown)"
echo "Device: $DEVICE_NAME ($DEVICE_CPU, ${DEVICE_RAM} GB), $CFW_NAME $CFW_VERSION, PortMaster $PM_VERSION, kernel $(uname -r)"

# The player's disc image: plain ISO/GCM, or RVZ (Dolphin's default Zstandard or uncompressed).
disc=""
for f in gamefiles/*; do
  case "${f,,}" in
    *.iso|*.gcm|*.rvz) disc="$f"; break ;;
  esac
done
if [ -z "$disc" ]; then
  echo "No disc image in $GAMEDIR/gamefiles."
  pm_message "Copy your Luigi's Mansion disc image (USA, GLME01) as .iso, .gcm or .rvz into luigismansion/gamefiles."
  sleep 5
  pm_finish
  exit 1
fi
echo "Disc: $disc"

# AmberELEC's GO-Super Gamepad mapping (R36S) puts Guide on the right stick button and leaves FN
# unmapped, so the overlay menu cannot open from FN. PortMaster's own entry for the pad maps both;
# SDL keeps the last mapping given for a controller.
if [ "$CFW_NAME" = AmberELEC ] && grep ',GO-Super Gamepad,' <<< "$sdl_controllerconfig" | grep -qv 'rightstick:'; then
  pm_pad=$(grep -m1 ',GO-Super Gamepad,' "$controlfolder/gamecontrollerdb.txt")
  [ -n "$pm_pad" ] && sdl_controllerconfig="$sdl_controllerconfig"$'\n'"$pm_pad"
fi

# The first launch translates the game's code from the disc (a progress bar shows it) and
# keeps the result in cache/ with the shader cache; memory cards are kept in saves/.
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
$ESUDO chmod +x "$GAMEDIR/luigi.${DEVICE_ARCH}"
mkdir -p saves cache

$GPTOKEYB "luigi.${DEVICE_ARCH}" &
pm_platform_helper "$GAMEDIR/luigi.${DEVICE_ARCH}"
./luigi.${DEVICE_ARCH} "$disc" saves cache
status=$?

# A crash would otherwise leave no trace in log.txt.
if [ "$status" -gt 128 ] && [ "$status" -ne 143 ]; then
  echo "The game was stopped by signal $((status - 128))."
  dmesg 2>/dev/null | grep -i -A2 "luigi" | tail -n 12
fi

pm_finish
