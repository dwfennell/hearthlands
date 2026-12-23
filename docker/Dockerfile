FROM --platform=linux/amd64 ghcr.io/n64brew/libdragon@sha256:0b4780e6fa7a78db547cba871c73f0910286a52469033ad5e3b346f48764f1bf

ARG RDK_COMMIT=69b2092cd429fdd4184dd3c9a7caf8a12a99ec1b

RUN mips64-elf-gcc --version

RUN git init -q /opt/rdk && cd /opt/rdk \
 && git fetch -q --depth 1 https://github.com/n64brew/realitydevkit "$RDK_COMMIT" \
 && git checkout -q FETCH_HEAD \
 && ./build.sh --no-examples
