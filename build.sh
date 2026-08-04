LIBS="wayland-client cairo pangocairo dbus-1 libcurl"

FLAGS="`pkg-config --cflags --libs $LIBS`"
FLAGS="$FLAGS -Isrc"
FLAGS="$FLAGS -D_GNU_SOURCE"
FLAGS="$FLAGS -fno-stack-protector"
FLAGS="$FLAGS -fomit-frame-pointer"
FLAGS="$FLAGS -std=gnu23"
FLAGS="$FLAGS -Wall"
# FLAGS="$FLAGS -O3"
# FLAGS="$FLAGS -flto"

SRC=""
SRC="$SRC src/*.c"
SRC="$SRC src/wayland/*.c"
SRC="$SRC src/core/*.c"
SRC="$SRC src/menu/*.c"
SRC="$SRC src/stb/*.c"

mkdir -p out

gcc $FLAGS -g -o out/hyprsonic $SRC
