#!/usr/bin/env bash
# Builds OpenRGB with the sample controller added, in Docker, to show that it compiles and
# links there and that the program still starts. The image clones OpenRGB itself at the commit
# pinned in test/Dockerfile. Nothing is installed on this machine.
#   openrgb-sample/test/build-in-openrgb.sh
#   OPENRGB_COMMIT=<full hash> openrgb-sample/test/build-in-openrgb.sh    another OpenRGB commit
# Takes several minutes: it's a full OpenRGB build. Needs Docker and a network connection.
#
# The built openrgb is started once, to list devices. It runs in a container that is given no
# devices: the script checks that the container has no hidraw, USB or I2C nodes and does not
# start openrgb if it finds one, so nothing can reach a mouse plugged into this machine.
set -euo pipefail

sample="$(cd "$(dirname "$0")/.." && pwd)"
image=openrgb-with-ducky-secret-m-retro-sample

docker build -q -f "$sample/test/Dockerfile" -t "$image" \
  ${OPENRGB_COMMIT:+--build-arg "OPENRGB_COMMIT=$OPENRGB_COMMIT"} "$sample"

docker run --rm --network none "$image" sh -c '
  commit="$(git -C /src rev-parse HEAD)"
  echo "OpenRGB commit: $commit"
  objects="$(find /src -name "*DuckySecretMRetro*.o" | wc -l)"
  echo "object files built from the sample: $objects"
  warnings="$(grep -E "warning|error" /tmp/make.log | grep -c DuckySecretMRetro)"
  echo "compiler warnings or errors naming the sample: $warnings"
  strings /src/openrgb | grep -q "Ducky Secret M Retro" && echo "the detector is in the binary"
  if [ -n "$(ls -d /dev/hidraw* /dev/bus/usb /dev/i2c-* 2>/dev/null)" ]; then
    echo "this container can see device nodes; not starting openrgb"
    exit 1
  fi
  QT_QPA_PLATFORM=offscreen timeout 60 /src/openrgb --noautoconnect --list-devices > /tmp/run.log 2>&1
  status=$?
  echo "openrgb --list-devices exit: $status"
  [ "$objects" = 3 ] && [ "$warnings" = 0 ] && [ "$status" = 0 ] && strings /src/openrgb | grep -q "Ducky Secret M Retro"'
