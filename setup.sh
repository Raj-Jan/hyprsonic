o="src/gen"

mkdir -p $o

w="$(pkg-config wlr-protocols --variable=pkgdatadir)"
p="unstable/wlr-layer-shell-unstable-v1.xml"

wayland-scanner client-header "$w/$p" $o/wlr-layer-shell.h
wayland-scanner private-code "$w/$p" $o/wlr-layer-shell.c

w="$(pkg-config wayland-protocols --variable=pkgdatadir)"
p="stable/xdg-shell/xdg-shell.xml"

wayland-scanner client-header "$w/$p" $o/xdg-shell.h
wayland-scanner private-code "$w/$p" $o/xdg-shell.c

echo "" > src/gen/svg-icon.h

python svg2cairo.py svg/power.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/vscode.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/firefox.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/discord.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/steam.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/spotify.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/blender.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/krita.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/osu.svg >> src/gen/svg-icon.h

python svg2cairo.py svg/gpu.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/cpu.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/ram.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/root.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/home.svg >> src/gen/svg-icon.h

python svg2cairo.py svg/play_bg.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/play_bwd.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/play_fwd.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/play_start.svg >> src/gen/svg-icon.h
python svg2cairo.py svg/play_stop.svg >> src/gen/svg-icon.h
