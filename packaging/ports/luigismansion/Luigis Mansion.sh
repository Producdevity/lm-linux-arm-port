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
echo "Package: $(cat VERSION 2>/dev/null || echo unknown)"
echo "Device: $DEVICE_NAME ($DEVICE_CPU, ${DEVICE_RAM} GB), $CFW_NAME $CFW_VERSION, PortMaster $PM_VERSION, kernel $(uname -r)"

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

# gptokeyb also quits on Guide+Start, and AmberELEC maps Guide to R3 on the R36S. SDL keeps the last mapping.
if [ "$CFW_NAME" = AmberELEC ] && grep ',GO-Super Gamepad,' <<< "$sdl_controllerconfig" | grep -qv 'rightstick:'; then
  pm_pad=$(grep -m1 ',GO-Super Gamepad,' "$controlfolder/gamecontrollerdb.txt")
  [ -n "$pm_pad" ] && sdl_controllerconfig="$sdl_controllerconfig"$'\n'"$pm_pad"
fi

export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"

# KNULLI asks for sound up to 33 ms apart and two buffers hold 32 ms, so this sets three.
[ "$CFW_NAME" = knulli ] && export PIPEWIRE_ALSA='{ alsa.buffer-bytes = 6144 alsa.period-bytes = 2048 }'

$ESUDO chmod +x "$GAMEDIR/luigi.${DEVICE_ARCH}"
mkdir -p saves cache

export HOTKEY="${HOTKEY:-back}"
$GPTOKEYB "luigi.${DEVICE_ARCH}" &
pm_platform_helper "$GAMEDIR/luigi.${DEVICE_ARCH}"
./luigi.${DEVICE_ARCH} "$disc" saves cache
status=$?

if [ "$status" -gt 128 ] && [ "$status" -ne 143 ]; then
  echo "The game was stopped by signal $((status - 128))."
  dmesg 2>/dev/null | grep -i -A2 "luigi" | tail -n 12
fi

pm_finish
