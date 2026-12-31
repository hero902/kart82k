FROM ubuntu:24.04
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential git ca-certificates gcc-mipsel-linux-gnu binutils-mipsel-linux-gnu \
    python3 python3-numpy python3-pil && rm -rf /var/lib/apt/lists/*
WORKDIR /kart
