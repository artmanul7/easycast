#!/bin/sh
# EasyCast: Dreamcast emulator (Flycast + Vulkan) for BananaOS. https://github.com/artmanul7/easycast
# Starts the installed version (/data/banana/easycast/current). Updates: Settings > About > Check for updates.
R=/data/banana/easycast
V=$(cat "$R/current" 2>/dev/null)
[ -f "$R/runtime/$V/run.py" ] || V=$(cat "$R/previous" 2>/dev/null)
export EASYCAST_ASYNC_PRESENT=1
exec python3 "$R/runtime/$V/run.py"
