o="src/wayland"

mkdir -p $o

w="$(pkg-config wlr-protocols --variable=pkgdatadir)"
p="unstable/wlr-layer-shell-unstable-v1.xml"

wayland-scanner client-header "$w/$p" $o/wlr-layer-shell.h
wayland-scanner private-code "$w/$p" $o/wlr-layer-shell.c

w="$(pkg-config wayland-protocols --variable=pkgdatadir)"
p="stable/xdg-shell/xdg-shell.xml"

wayland-scanner client-header "$w/$p" $o/xdg-shell.h
wayland-scanner private-code "$w/$p" $o/xdg-shell.c
