# The build: an Android userland for 64-bit ARM (Termux), as the game's library needs bionic. The SDK, its tools and
# the programs using it are built and run here, with --platform linux/arm64 (natively on an arm64 host). The game's
# files are mounted at run time, never copied in.
FROM termux/termux-docker:aarch64@sha256:cd3f166fad38077285a087a61564a1f69de87afab90312ee81033050a731f69a
SHELL ["/system/bin/sh", "-c"]
# Termux's package manager refuses to run as root; uid 1000 is Android's "system" user, which the image's entrypoint
# switches to.
USER 1000:1000
# clang and bionic's sysroot build the SDK; OpenSSL is the client's cryptography; the game's runtime loads ICU by name.
RUN yes | pkg install -y clang make cmake ninja openssl libicu doxygen && cmake --version | head -1
ENV LD_LIBRARY_PATH=/data/data/com.termux/files/usr/lib
