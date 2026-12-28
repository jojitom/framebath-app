#!/bin/sh
# Installs the .deb on a clean Ubuntu and opens the app once. Run it as root in a container:
# docker run --rm -v "$PWD:/work:ro" ubuntu:26.04 sh /work/packaging/check-install.sh /work/build/framebath_1.3.1_amd64.deb
set -eu
export DEBIAN_FRONTEND=noninteractive QT_QPA_PLATFORM=offscreen
apt-get update -qq
apt-get install -y -qq "$1" >/tmp/install.log 2>&1 || { cat /tmp/install.log; exit 1; }
. /etc/os-release
echo "$PRETTY_NAME: installed framebath $(dpkg-query -W -f '${Version}' framebath)"
framebath --version
framebath --ui-smoke
echo "$PRETTY_NAME: OK"
