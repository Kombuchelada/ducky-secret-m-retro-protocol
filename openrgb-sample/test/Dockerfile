# Builds OpenRGB at a pinned commit with the sample controller added, to show that the sample
# compiles and links there. Built by build-in-openrgb.sh with openrgb-sample/ as the context.
FROM debian:trixie

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential pkg-config git ca-certificates \
    qt6-base-dev qt6-base-dev-tools qt6-tools-dev-tools qmake6 \
    libusb-1.0-0-dev libhidapi-dev libmbedtls-dev \
 && rm -rf /var/lib/apt/lists/*

# OpenRGB master on 2026-12-18. Change both to try another commit.
ARG OPENRGB_REPO=https://gitlab.com/CalcProgrammer1/OpenRGB.git
ARG OPENRGB_COMMIT=b387c49fbfc329152f8b4977105b5cdb3ac41cb9

RUN git clone --quiet "$OPENRGB_REPO" /src \
 && git -C /src checkout --quiet "$OPENRGB_COMMIT" \
 && test "$(git -C /src rev-parse HEAD)" = "$OPENRGB_COMMIT"

COPY Controllers/DuckySecretMRetroController /src/Controllers/DuckySecretMRetroController

WORKDIR /src
RUN qmake6 OpenRGB.pro > /dev/null && make -j"$(nproc)" > /tmp/make.log 2>&1 \
 || { grep -E "error|Error" /tmp/make.log | head -40; exit 1; }
