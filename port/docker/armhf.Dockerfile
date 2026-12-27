FROM debian:bookworm
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq gcc-arm-linux-gnueabihf libc6-dev-armhf-cross qemu-user cmake make gcc libc6-dev file python3 >/dev/null && rm -rf /var/lib/apt/lists/*
