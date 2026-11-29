# mkb-global build image
# Cél: PS5 payload SDK + clang-18/lld-18, arm64 hoston is (a build x86_64 PS5 kódot ad).
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      clang-18 \
      lld-18 \
      llvm-18 \
      make \
      git \
      curl \
      ca-certificates \
      unzip \
      xz-utils \
      file \
 && rm -rf /var/lib/apt/lists/*

# A hivatalos SDK bináris csomagja (ps5-payload-dev/sdk).
ARG SDK_VERSION=latest
RUN curl -fsSL -o /tmp/sdk.zip \
      "https://github.com/ps5-payload-dev/sdk/releases/${SDK_VERSION}/download/ps5-payload-sdk.zip" \
 && mkdir -p /opt \
 && unzip -q /tmp/sdk.zip -d /opt \
 && rm -f /tmp/sdk.zip \
 && ls -d /opt/ps5-payload-sdk

ENV PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
ENV LLVM_CONFIG=/usr/bin/llvm-config-18
ENV CC=clang-18
ENV LD=ld.lld-18

WORKDIR /src

CMD ["make", "-C", "src/probe"]
