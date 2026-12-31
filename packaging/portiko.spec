Name: portiko
Version: %{portiko_version}
Release: 1.%{flavor}
Summary: High-performance alternative to Dolphin for Linux desktops
License: GPL-3.0-only
URL: https://github.com/artes-dev/portiko
ExclusiveArch: x86_64
Requires: glibc >= 2.36
Requires: /usr/bin/python3, /usr/bin/curl, /usr/bin/git, /usr/bin/gio
Requires: bash, ca-certificates, coreutils, gzip, tar, xdg-utils
Suggests: kio-fuse, kio-extras, kde-cli-tools, udisks2
%if "%{flavor}" == "suse"
Requires: libQt6Widgets6 >= 6.4
Requires: libQt6Svg6, qt6-wayland, libgomp1, poppler-tools, python3dist(pillow)
%else
Requires: qt6-qtbase-gui >= 6.4
Requires: qt6-qtsvg, qt6-qtwayland, libgomp, poppler-utils
%if "%{flavor}" == "el10"
Recommends: python3dist(pillow)
%else
Requires: python3dist(pillow)
%endif
%endif

%description
Browse and filter large folders, preview documents and review Git changes.
Includes extensions, offline file commands and optional on-device AI setup.

%install
mkdir -p %{buildroot}
cp -a /work/root/usr %{buildroot}/

%files
/usr/bin/portiko
/usr/bin/bloodfile
/usr/lib/bloodfile
/usr/share/applications/bloodfile.desktop
/usr/share/icons/hicolor/*/apps/portiko.*
/usr/share/icons/hicolor/*/apps/bloodfile.*
/usr/share/doc/portiko
%license /usr/share/licenses/portiko
