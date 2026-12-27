FROM debian:bookworm
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends wget ca-certificates xz-utils >/dev/null && rm -rf /var/lib/apt/lists/*
RUN wget -q -O /tmp/t.tar.xz https://github.com/shauninman/miyoomini-toolchain-buildroot/releases/download/v0.0.3/miyoomini-toolchain.tar.xz && tar xJf /tmp/t.tar.xz -C /opt && rm /tmp/t.tar.xz
