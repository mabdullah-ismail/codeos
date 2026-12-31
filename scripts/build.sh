#!/bin/bash
# Build the bootable CodeOS image. Works outside the project folder, because
# Buildroot cannot handle the space in "Os Lab".
set -euo pipefail
PROJECT=$(cd "$(dirname "$0")/.." && pwd)
WORK=${CODEOS_BUILD:-$HOME/codeos-build}
BR=buildroot-2026.08.3
SHA=f4ca60492fc974baa8dce2208dc456c91ae7e8a86005034ec5d13fdd16f35fa9
IMAGES=$WORK/output/images
mkdir -p "$WORK/dl-src" "$IMAGES"

# 1. Download and verify Buildroot
if [ ! -d "$WORK/$BR" ]; then
	TAR=$WORK/dl-src/$BR.tar.xz
	[ -f "$TAR" ] || curl -f -o "$TAR" "https://buildroot.org/downloads/$BR.tar.xz"
	echo "$SHA  $TAR" | sha256sum -c
	tar -xf "$TAR" -C "$WORK"
fi

# 2. Build the g++ jail and pack it into an ext4 image (no root needed)
if [ ! -f "$IMAGES/data.ext4" ] ||
	[ -n "$(find "$PROJECT/jail" "$PROJECT/src/tests" -newer "$IMAGES/data.ext4")" ]; then
	docker build -t codeos-jail -f "$PROJECT/jail/Dockerfile" "$PROJECT/src/tests"
	CID=$(docker create codeos-jail none)   # a container is needed for export; it never runs
	# Docker adds a few top-level files of its own; keep only /jail
	docker export "$CID" | tar -f - --delete .dockerenv dev etc proc sys > "$WORK/jail.tar"
	docker rm "$CID" > /dev/null
	rm -f "$IMAGES/data.ext4"
	mke2fs -q -t ext4 -L codeos-data -d "$WORK/jail.tar" "$IMAGES/data.ext4" 2G
fi

# 3. Build Linux and the final image
rsync -a --delete --exclude=/src "$PROJECT/buildroot/" "$WORK/external/"
rsync -a --delete --exclude=/codeos-run "$PROJECT/src/" "$WORK/external/src/"
make -C "$WORK/$BR" O="$WORK/output" BR2_EXTERNAL="$WORK/external" codeos_defconfig
# Buildroot does not notice changes in src/, so ask for our programs to be rebuilt
make -C "$WORK/output" codeos-run-rebuild codeos-gui-rebuild
make -C "$WORK/output"
echo "Image ready: $IMAGES/codeos.img"
