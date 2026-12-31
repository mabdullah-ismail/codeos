#!/bin/bash
# Boot the CodeOS image in a UEFI virtual machine. Extra arguments go to QEMU.
# -snapshot throws away disk changes on exit, so every run starts the same.
set -euo pipefail
IMG=${CODEOS_BUILD:-$HOME/codeos-build}/output/images/codeos.img
exec qemu-system-x86_64 -enable-kvm -cpu host -smp 2 -m 2G \
	-bios /usr/share/ovmf/OVMF.fd \
	-device qemu-xhci -device usb-storage,drive=usb \
	-drive "id=usb,if=none,format=raw,file=$IMG" \
	-snapshot "$@"
