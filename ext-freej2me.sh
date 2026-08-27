#!/bin/sh

. /opt/muos/script/var/func.sh

NAME=$1
CORE=$2
FILE=${3%/}

FREEJ2ME_DIR="$MUOS_SHARE_DIR/emulator/freej2me"

# --- EXPORT SOUNDFONT VA TIMIDITY CHO SDL_MIXER ---
export SDL_SOUNDFONT="/usr/share/soundfonts/GeneralUser-GS.sf2"
export TIMIDITY_CFG="$FREEJ2ME_DIR/timidity/timidity.cfg"

SETUP_SDL_ENVIRONMENT

export HOME="$FREEJ2ME_DIR"
export XDG_CONFIG_HOME="$HOME/.config"

cd "$FREEJ2ME_DIR" || exit 1

SET_VAR "system" "foreground_process" "sdl_interface"

export JAVA_TOOL_OPTIONS="-Djava.util.prefs.systemRoot=./java/system -Djava.util.prefs.userRoot=./java/user -Djava.awt.headless=true -Dsun.jnu.encoding=UTF-8 -Dfile.encoding=UTF-8 -Djava.library.path=/opt/zulu/lib"
export JAVA_BIN="/opt/zulu/bin/java"

# Sử dụng exec để thay thế shell process và ghi log vào tmpfs (RAM) thay vì thẻ SD
exec ./sdl_interface "$FILE" > /tmp/freej2me_debug.log 2>&1
