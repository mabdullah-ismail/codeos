#!/bin/sh
# Buildroot runs this before packing the root filesystem ($1 is its folder).
# Start our session script on the console instead of a plain login.
set -e
sed -i 's|^console::respawn:.*|console::respawn:/usr/bin/codeos-session # GENERIC_SERIAL|' "$1/etc/inittab"
