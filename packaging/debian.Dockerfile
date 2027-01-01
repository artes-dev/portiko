FROM debian:bookworm-slim
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends g++ make pkg-config qt6-base-dev libqt6opengl6-dev qt6-svg-dev libmpv-dev desktop-file-utils qt6-qpa-plugins qt6-wayland fakeroot rpm dpkg-dev xz-utils zstd ca-certificates file patchelf squashfs-tools fonts-dejavu-core && rm -r /var/lib/apt/lists/*
