#!/bin/bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 sanyokkua and contributors
# NFS Underground 2 (Xbox): the install script of the porting kit's installer. It ships as kit/bin/install_steps.sh.
#
# The installer app runs it with PORT_SOURCE, PORT_APP, PORT_DATA, PORT_SAVES, PORT_LOGS, PORT_KIT, PORT_WORK,
# PORT_MODE (install|rebuild|reinstall) and PORT_JOBS set (and PORT_GAME=nfsu2, installer.json's one game), and reads
# its stdout lines (porting kit,
# docs/release-and-installer.md section 2.4): STEP, PROGRESS, CREATED, LOG, ERROR, DONE.
#
# Rules this script keeps:
#  - every path it creates inside a target or PORT_WORK is announced with CREATED before it is written;
#  - the player's saves and settings are never announced (they are kept on a rollback and on Remove), and the new
#    app is built in PORT_WORK and swapped into PORT_APP as the very last action.
set -u

# Old settings.ini key (0.1.5) -> new key of the overlay menu ("old new" per entry; the values stay the same words and
# numbers). Used by migrate_settings in the finish step. The new names are the "env" names in the overlay's table
# (engine/src/overlay/nfsu2_options.cpp). 0.1.5 wrote these nine keys: fullscreen, fps, draw, gamma, effects, blur,
# volume, keyboard, fps_counter.
SETTINGS_MAP=(
  "fullscreen NFSU2_FULLSCREEN"
  "gamma NFSU2_GAMMA"
  "effects NFSU2_EFFECTS"
  "volume NFSU2_VOLUME"
  "keyboard NFSU2_KEYBOARD"
  "fps_counter NFSU2_FPS_COUNTER"
)

# Keys whose setting is gone or is not the same any more; migrate_settings drops their lines (the old name and the
# env name it had as a variable):
#  - the frame rate (0.1.5 "fps", NFSU2_FPS_CAP; its default was 60): the game now runs at the Xbox's 30 fps (the step
#    lock) and 60 fps is a Tweak (NFSU2_FPS60) that changes the game, so an old 60 must not turn it on;
#  - draw distance (0.1.5 "draw", NFSU2_DRAW_DISTANCE): replaced by Detail Distance with other steps;
#  - motion blur (0.1.5 "blur", NFSU2_BLUR_OFF): not in the menu for now.
SETTINGS_DROPPED=(fps NFSU2_FPS_CAP draw NFSU2_DRAW_DISTANCE blur NFSU2_BLUR_OFF)

# Lines of player/nfsu2x_options.txt (the game's own Options rows) that are dropped. The five rows reflections, scale,
# fxaa, aniso and square keep their names and values. Controller vibration is not in this version (for now).
OPTIONS_DROPPED=(vibration)
# The game's six volume levels keep their values under new keys (old new).
OPTIONS_RENAMED=(
  "menu_music volume_menu"
  "game_music volume_game"
  "speech volume_speech"
  "sfx volume_effects"
  "tires volume_tires"
  "engine volume_engine"
)

APP_VERSION_FILE="VERSION"

fail() { echo "ERROR $1"; exit 1; }
created() { echo "CREATED $1"; }
make_dir() { [ -d "$1" ] || { created "$1"; mkdir -p "$1" || fail "Could not create $1."; }; }
run_step() { echo "STEP $1"; "step_$1"; echo "DONE $1"; }
player_dir() { echo "$HOME/Library/Application Support/NFS Underground 2"; }

# Runs a command and passes its stdout lines (PROGRESS, ERROR, ...) on. When it fails, the script ends: with the
# command's own ERROR line, or with the message given as the first argument when it printed none.
run_relayed() {
  local fallback="$1" line rc=1 saw_error=0
  shift
  while IFS= read -r line; do
    case "$line" in
      "@exit "*) rc="${line#@exit }" ;;
      ERROR*) saw_error=1; echo "$line" ;;
      *) echo "$line" ;;
    esac
  done < <("$@"; echo "@exit $?")
  [ "$rc" = 0 ] && return 0
  [ "$saw_error" = 1 ] && exit 1
  fail "$fallback"
}

step_clt() {
  if ! { dir="$(xcode-select -p 2>/dev/null)" && [ -d "$dir" ] && xcrun --find clang >/dev/null 2>&1 &&
         /usr/bin/python3 -IB -c pass >/dev/null 2>&1; }; then
    fail "Apple's Command Line Tools are missing. Open Terminal, type: xcode-select --install   Wait until it finishes, then press Try again."
  fi
}

# True while a program from inside the installed app runs (the game). It writes its settings on quit and its saves
# while it plays, so they must not move under it, and its app is the one being replaced.
game_running() {
  local cmd
  [ -d "$PORT_APP" ] || return 1
  while IFS= read -r cmd; do
    case "$cmd" in "$PORT_APP/Contents/"*) return 0 ;; esac
  done < <(/bin/ps -axww -o command= 2>/dev/null)
  return 1
}

quit_message() { echo "Quit NFS Underground 2 first (it is running), then press Try again."; }

# At the end of the app step, while Stop still works: the player may have started the game during the build. Waits
# up to PORT_GAME_WAIT seconds (default 10 minutes) for it to quit.
wait_for_game() {
  local waited=0 limit="${PORT_GAME_WAIT:-600}"
  game_running || return 0
  echo "PROGRESS 95 Waiting: Quit NFS Underground 2 to finish the install."
  while game_running; do
    [ "$waited" -ge "$limit" ] && fail "$(quit_message)"
    sleep 1; waited=$((waited + 1))
  done
}

step_disc() {
  game_running && fail "$(quit_message)"
  if [ "$PORT_MODE" = rebuild ]; then
    # the game's files are already in place: check the program the build starts from
    /usr/bin/python3 -IB "$PORT_KIT/mac/xbe_check.py" "$PORT_DATA/default.xbe" >/dev/null 2>&1 ||
      fail "The game files in $PORT_DATA are missing or are not the supported disc. Choose Reinstall and pick your disc image again."
    return 0
  fi
  # the probe already said ok when the disc was chosen; the player may have swapped the file since
  local answer verdict message game
  answer="$(/usr/bin/python3 -IB "$PORT_KIT/bin/probe" "$PORT_SOURCE")" ||
    fail "The disc image could not be read. Check that the file is still there and try again."
  verdict="$(printf '%s' "$answer" | /usr/bin/python3 -IB -c 'import json,sys; print(json.load(sys.stdin)["verdict"])')"
  game="$(printf '%s' "$answer" | /usr/bin/python3 -IB -c 'import json,sys; print(json.load(sys.stdin).get("game_id", ""))')"
  if [ -n "${PORT_GAME:-}" ] && [ "$verdict" = ok ] && [ "$game" != "$PORT_GAME" ]; then
    fail "This disc image now holds another game than the one chosen. Start the installer again and pick your disc image."
  fi
  if [ "$verdict" != ok ]; then
    message="$(printf '%s' "$answer" | /usr/bin/python3 -IB -c 'import json,sys; print(json.load(sys.stdin).get("message", ""))')"
    fail "${message:-That disc image is not the one this port supports.}"
  fi
}

step_copy() {
  [ "$PORT_MODE" = rebuild ] && return 0
  # copy_disc.py fills "<data>.part" and renames it, or merges it into an existing folder (UDATA and TDATA stay)
  trap 'rm -rf "$PORT_DATA.part"; exit 143' TERM INT
  [ -e "$PORT_DATA" ] || created "$PORT_DATA"
  run_relayed "The game files could not be copied from the disc image." \
    /usr/bin/python3 -IB "$PORT_KIT/mac/copy_disc.py" "$PORT_SOURCE" "$PORT_DATA"
  trap - TERM INT
}

step_translate() {
  make_dir "$PORT_WORK"
  run_relayed "The game's program could not be translated." \
    bash "$PORT_KIT/mac/build_game.sh" translate "$PORT_KIT" "$PORT_DATA/default.xbe" "$PORT_WORK"
}

step_compile() {
  make_dir "$PORT_WORK"
  NFSU2_BUILD_JOBS="${PORT_JOBS:-}" run_relayed "The game code could not be compiled." \
    bash "$PORT_KIT/mac/build_game.sh" compile "$PORT_KIT" "$PORT_KIT/libs" "$PORT_WORK" "$PORT_WORK/nfsu2"
}

step_app() {
  # The folder PORT_APP sits in is made by the installer. PORT_APP itself is untouched until the swap in step_finish.
  make_dir "$PORT_WORK"
  # a leftover from a run that died without a rollback must not block this one
  rm -rf "$PORT_WORK/app.new"
  make_dir "$PORT_WORK/app.new"
  local icon="$PORT_WORK/nfsu2.icns"
  echo "PROGRESS 10 Making the icon from the disc's title image"
  if ! bash "$PORT_KIT/mac/make_icon.sh" "$PORT_DATA/default.xbe" "$icon" >/dev/null; then
    echo "LOG No icon could be made; the app gets the plain one."
    icon=-
  fi
  echo "PROGRESS 50 Assembling the app"
  bash "$PORT_KIT/mac/assemble_app.sh" "$PORT_WORK/nfsu2" "$PORT_KIT/libs" "$icon" "$PORT_WORK/app.new" \
    "$(cat "$PORT_KIT/$APP_VERSION_FILE")" || fail "The app could not be put together."
  wait_for_game
}

# The 0.1.x installers kept the game's saves in <data>/UDATA and <data>/TDATA (the 0.1.x kernel had no rule for them);
# the game now reads and writes <saves>/xboxrecomp/UDATA and TDATA (kernel_path.c). The kernel's own partitions
# (<saves>/xboxrecomp/UserData, TitleData, Cache) were already in that place in 0.1.x, so nothing moves for them. Copy, never move, and merge file by file: a file that is already in the new place
# is never replaced, so a save the player made there stays, and an interrupted copy is finished by the next run.
# A copy that fails is only logged (this runs after the app swap, and the old files are still where they were).
migrate_saves() {
  local name from to file rel copied skipped
  for name in UDATA TDATA; do
    from="$PORT_DATA/$name"
    to="$PORT_SAVES/xboxrecomp/$name"
    [ -d "$from" ] || continue
    copied=0; skipped=0
    while IFS= read -r -d '' file; do
      rel="${file#"$from"/}"
      if [ -e "$to/$rel" ]; then skipped=$((skipped + 1)); continue; fi
      if mkdir -p "$(dirname "$to/$rel")" && cp -p "$file" "$to/$rel.part" && mv "$to/$rel.part" "$to/$rel"; then
        copied=$((copied + 1))
      else
        rm -f "$to/$rel.part"
        echo "LOG Saves: $file could not be copied to $to/$rel; the old copy is kept and the next Rebuild tries again."
      fi
    done < <(find "$from" -type f -print0)
    echo "LOG Saves: $name: $copied copied to $PORT_SAVES/xboxrecomp, $skipped already there and left as they are (the old files are kept)."
  done
}

# The new name of a settings.ini key, or nothing when it keeps its name or is not in the table.
dropped_key() {
  local k
  for k in "${SETTINGS_DROPPED[@]}"; do [ "$k" = "$1" ] && return 0; done
  return 1
}

# What the log says besides "not a setting": the frame rate has a Tweak instead.
dropped_note() {
  case "$1" in
    fps|NFSU2_FPS_CAP) echo "; the game runs at the Xbox's 30 fps and 60 fps is now a Tweak" ;;
  esac
}

renamed_key() {
  local entry
  for entry in "${SETTINGS_MAP[@]}"; do
    if [ "${entry%% *}" = "$1" ] && [ "${entry#* }" != "$1" ]; then
      echo "${entry#* }"
      return 0
    fi
  done
}

# Renames the old keys in a settings.ini. A key whose new name is already in the file is dropped (the new one wins).
# Safe to run any number of times.
migrate_settings() {
  local file="$1" line key new changed=0
  [ -f "$file" ] || return 0
  : >"$file.part" || return 0
  while IFS= read -r line || [ -n "$line" ]; do
    key="${line%%=*}"
    if [ "$key" != "$line" ] && dropped_key "$key"; then
      changed=1
      echo "LOG Settings: dropped $key (it is not a setting of this version$(dropped_note "$key"))."
      continue
    fi
    if [ "$key" != "$line" ]; then
      new="$(renamed_key "$key")"
      if [ -n "$new" ]; then
        changed=1
        if grep -q "^$new=" "$file"; then
          echo "LOG Settings: dropped the old $key line ($new is already set)."
          continue
        fi
        echo "LOG Settings: $key is now $new."
        line="$new=${line#*=}"
      fi
    fi
    if [ "$line" = "NFSU2_EFFECTS=ssao" ]; then
      changed=1
      echo "LOG Settings: Effects Bloom + AO is now Bloom (AO was removed in 0.2.0)."
      line="NFSU2_EFFECTS=bloom"
    fi
    printf '%s\n' "$line" >>"$file.part" || { rm -f "$file.part"; echo "LOG Settings: could not be written, left as they were."; return 0; }
  done <"$file"
  if [ "$changed" = 1 ]; then
    mv "$file.part" "$file" || { rm -f "$file.part"; echo "LOG Settings: could not be replaced, left as they were."; return 0; }
  else
    rm -f "$file.part"
  fi
}

# Removes the dropped lines from the game's options file. Safe to run any number of times; other lines are kept as
# they are, and a file that holds none of them is not touched.
migrate_options() {
  local file="$1" line key k pair changed=0 renamed=0
  [ -f "$file" ] || return 0
  : >"$file.part" || return 0
  while IFS= read -r line || [ -n "$line" ]; do
    key="${line%%=*}"
    if [ "$key" != "$line" ]; then
      for k in "${OPTIONS_DROPPED[@]}"; do
        if [ "$k" = "$key" ]; then
          changed=1
          echo "LOG Options: dropped $key (not in this version for now)."
          continue 2
        fi
      done
      for pair in "${OPTIONS_RENAMED[@]}"; do
        if [ "${pair%% *}" = "$key" ]; then
          changed=1
          renamed=1
          line="${pair#* }=${line#*=}"
          break
        fi
      done
    fi
    printf '%s\n' "$line" >>"$file.part" || { rm -f "$file.part"; echo "LOG Options: could not be written, left as they were."; return 0; }
  done <"$file"
  if [ "$changed" = 1 ]; then
    mv "$file.part" "$file" || { rm -f "$file.part"; echo "LOG Options: could not be replaced, left as they were."; return 0; }
    if [ "$renamed" = 1 ]; then echo "LOG Options: volume levels kept under their new names."; fi
  else
    rm -f "$file.part"
  fi
}

step_finish() {
  # The commit: the installer offers no Stop here, and a Stop signal sent just before is ignored from the first line
  # to the end of the script, so the run never ends between the swap and the saves and settings move (the player
  # would have the new app while the installer reports a rollback). Everything that can fail comes before the swap.
  trap '' TERM INT
  game_running && fail "$(quit_message)"
  # the build work goes; the new app waits in PORT_WORK/app.new for the swap
  find "$PORT_WORK" -mindepth 1 -maxdepth 1 ! -name app.new -exec rm -rf {} +
  [ -d "$PORT_WORK/app.new" ] || fail "The new app was not built."
  swap_app
  # after the swap, so that nothing in them can cost the player the app
  migrate_saves
  migrate_settings "$(player_dir)/player/settings.ini"
  migrate_options "$(player_dir)/player/nfsu2x_options.txt"
}

# The old app is moved aside inside PORT_WORK, the new one renamed into place, then the old one deleted. Anything that
# fails before the rename leaves the old app where it was. A Stop (TERM, INT) is ignored while the two moves run, and an
# EXIT trap puts the old app back if the script ends with no app in place. The Stop signals stay ignored after it: the
# caller (step_finish) moves the saves and settings next. app.old is not announced (a rollback must never delete the
# only app), and PORT_APP is announced once the rename has worked.
restore_old_app() {
  if [ ! -e "$PORT_APP" ] && [ -e "$PORT_WORK/app.old" ]; then mv "$PORT_WORK/app.old" "$PORT_APP"; fi
}

swap_app() {
  trap '' TERM INT
  trap restore_old_app EXIT
  if [ -e "$PORT_APP" ]; then
    mv "$PORT_APP" "$PORT_WORK/app.old" || fail "The old app could not be moved aside: $PORT_APP"
  fi
  mv "$PORT_WORK/app.new" "$PORT_APP" || fail "The new app could not be put in place: $PORT_APP"
  created "$PORT_APP"
  trap - EXIT
  rm -rf "$PORT_WORK/app.old"
  rmdir "$PORT_WORK" 2>/dev/null || true   # nothing is left in it
}

# when sourced (by the tests), only the functions and the table are defined
[ "${BASH_SOURCE[0]}" = "$0" ] || return 0
for id in clt disc copy translate compile app finish; do run_step "$id"; done
exit 0
