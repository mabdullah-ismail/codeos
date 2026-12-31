#!/bin/sh
# Buildroot runs this last, to join the partitions into one bootable image.
set -e
BOARD_DIR=$(dirname "$0")
cp "$BOARD_DIR/grub.cfg" "$BINARIES_DIR/efi-part/EFI/BOOT/grub.cfg"
cp "$BOARD_DIR/export-readme.txt" "$BINARIES_DIR/"
support/scripts/genimage.sh -c "$BOARD_DIR/genimage.cfg"
