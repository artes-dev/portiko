FROM archlinux:base
RUN pacman -Syu --noconfirm --needed base-devel && useradd -m builder && pacman -Scc --noconfirm
USER builder
