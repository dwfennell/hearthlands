FROM --platform=linux/amd64 ghcr.io/n64brew/libdragon@sha256:0b4780e6fa7a78db547cba871c73f0910286a52469033ad5e3b346f48764f1bf

ARG RDK_COMMIT=69b2092cd429fdd4184dd3c9a7caf8a12a99ec1b
ARG T3D_COMMIT=f81bd5b04628331bd80ac9dbdca089c9e0055149

RUN mips64-elf-gcc --version

RUN git init -q /opt/rdk && cd /opt/rdk \
 && git fetch -q --depth 1 https://github.com/n64brew/realitydevkit "$RDK_COMMIT" \
 && git checkout -q FETCH_HEAD \
 && ./build.sh --no-examples

RUN git init -q /opt/tiny3d && cd /opt/tiny3d \
 && git fetch -q --depth 1 https://github.com/HailToDodongo/tiny3d "$T3D_COMMIT" \
 && git checkout -q FETCH_HEAD \
 && make -j4 && make install
