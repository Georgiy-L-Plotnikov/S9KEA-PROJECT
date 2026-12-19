#!/bin/bash
   CMSIS_URL="https://github.com/nxp-mcuxpresso/mcux-devices-kinetis/tree/main/KE/MKE02Z4"
CMSIS_FILES=(
    "core_cm0plus.h"
    "cmsis_gcc.h"
    "cmsis_compiler.h"
    "cmsis_version.h"
    "mpu_armv7.h"
)

for file in "${CMSIS_FILES[@]}"; do
    echo "  -> Fetching $file"
    curl -fSL --retry 3 "$CMSIS_URL/$file" -o "cmsis/$file"
done

git clone https://github.com/nxp-mcuxpresso/mcux-devices-kinetis/
