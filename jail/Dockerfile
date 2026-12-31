# Docker only builds the jail's files here. CodeOS itself does not use Docker.
FROM debian:trixie-slim AS jail
RUN apt-get update \
 && apt-get install -y --no-install-recommends g++ libc6-dev \
 && rm -rf /var/lib/apt/lists/* \
 && useradd --uid 1000 --create-home sandbox

# The six tests. scripts/build.sh passes src/tests as the build folder.
# -static lets the same program also run outside the jail, for comparison.
COPY *.cpp /opt/tests/
RUN cd /opt/tests && for f in *.cpp; do \
        g++ -O2 -Wall -Wextra -static -o "${f%.cpp}" "$f" || exit 1; \
    done

# Put the whole Debian system under /jail on the data partition.
FROM scratch
COPY --from=jail / /jail/
