#!/bin/sh
# Spyglass's Linux installer (ADR 0016), run by self-extract.sh from the folder it unpacked. It asks
# which parts to install, changes nothing until every question is answered, and installs for one user.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
app=$HOME/.local/lib/spyglass
data=${XDG_DATA_HOME:-$HOME/.local/share}
record=$app/x-plane-folder # where the plugin was installed
plugin=Resources/plugins/Spyglass

usage() {
  cat <<'USAGE'
Installs Spyglass, and by choice its X-Plane 12 plugin. Run it again to update or to change the parts.

  --yes            ask nothing: the parts installed before or, the first time, those this PC can use
  --x-plane DIR    install the X-Plane plugin in the X-Plane 12 folder DIR, without asking
  --no-x-plane     leave the X-Plane plugin out, without asking
  --help           show this

To uninstall: sh ~/.local/lib/spyglass/uninstall.sh
USAGE
}
fail() { echo "$*" >&2; exit 1; }
is_x_plane() { [ -d "$1/Resources/plugins" ]; }

ask=yes
want=""   # the X-Plane plugin: yes, no, or not said yet
folder="" # the X-Plane 12 folder it goes in
while [ $# -gt 0 ]; do
  case $1 in
    --yes) ask=no ;;
    --x-plane) [ $# -ge 2 ] || fail "--x-plane needs a folder"; want=yes folder=${2%/}; shift ;;
    --no-x-plane) want=no ;;
    --help | -h) usage; exit 0 ;;
    *) fail "unknown option '$1': try --help" ;;
  esac
  shift
done

[ "$(id -u)" -ne 0 ] || fail "Run this as yourself, not with sudo: Spyglass is installed for one user."
[ "$(uname -sm)" = "Linux x86_64" ] || fail "This Spyglass is for 64-bit Intel and AMD Linux."
if [ "$ask" = yes ] && [ -z "$want" ] && [ ! -t 0 ]; then
  fail "Run this in a terminal, so that it can ask which parts to install, or add --yes."
fi

old=""
if [ -f "$record" ]; then old=$(cat "$record"); fi

# X-Plane's installer lists its folders, one per line; Steam's copy is only in Steam's library.
found=$({
  if [ -n "$old" ]; then echo "$old"; fi
  cat "$HOME/.x-plane/x-plane_install_12.txt" 2>/dev/null || true
  echo "$HOME/.steam/steam/steamapps/common/X-Plane 12"
  echo "$HOME/.local/share/Steam/steamapps/common/X-Plane 12"
} | tr -d '\r' | sed 's:/*$::' | while IFS= read -r line; do
  if [ -n "$line" ] && is_x_plane "$line"; then (cd "$line" && pwd -P); fi
done | awk '!seen[$0]++')

# With --yes: an update keeps the parts it finds, and a first install takes the plugin if X-Plane is here.
if [ -z "$want" ]; then
  want=no
  if [ -n "$found" ] && { [ -n "$old" ] || [ ! -d "$app" ]; }; then want=yes; fi
  if [ "$ask" = yes ]; then
    echo "Spyglass points X-Plane 12's camera at the aircraft you choose."
    echo
    if [ "$want" = yes ]; then hint=Y/n; else hint=y/N; fi
    while :; do
      printf 'Install the X-Plane 12 plugin? [%s] ' "$hint"
      read -r answer || exit 1
      case $answer in
        '') break ;;
        [Yy]*) want=yes; break ;;
        [Nn]*) want=no; break ;;
      esac
    done
  fi
fi

if [ "$want" = yes ] && [ -z "$folder" ]; then
  folder=$(printf '%s\n' "$found" | head -n 1)
  if [ "$ask" = yes ]; then
    if [ "$(printf '%s\n' "$found" | wc -l)" -gt 1 ]; then
      echo "X-Plane 12 is in more than one folder:"
      printf '%s\n' "$found" | sed 's/^/  /'
    fi
    while :; do
      printf 'X-Plane 12 folder%s: ' "${folder:+ [$folder]}"
      read -r answer || exit 1
      # shellcheck disable=SC2088 # The ~ is one the user typed.
      case $answer in '~/'*) answer=$HOME/${answer#??} ;; esac
      answer=${answer:-$folder}
      if [ -n "$answer" ] && is_x_plane "$answer"; then folder=${answer%/}; break; fi
      echo "X-Plane isn't there: that folder has no Resources/plugins."
    done
  fi
fi
if [ "$want" = yes ]; then
  is_x_plane "$folder" || fail "X-Plane isn't in '$folder': it has no Resources/plugins."
  folder=$(cd "$folder" && pwd -P)
  [ -w "$folder/Resources/plugins" ] || fail "You can't write to $folder/Resources/plugins."
fi

# Copies beside the old file and swaps it in, as a running program must keep the file it started from.
put() {
  mkdir -p "$(dirname "$3")"
  cp "$2" "$3.new"
  chmod "$1" "$3.new"
  mv -f "$3.new" "$3"
}

# A plugin left out or moved is taken out: an old plugin can't talk to a new app.
if [ -n "$old" ] && { [ "$want" = no ] || [ "$old" != "$folder" ]; }; then
  rm -f "$old/$plugin/lin_x64/Spyglass.xpl" "$record"
  rmdir "$old/$plugin/lin_x64" "$old/$plugin" 2>/dev/null || true
  echo "Removed the X-Plane plugin from $old"
fi

put 755 "$here/spyglass" "$app/spyglass"
put 755 "$here/uninstall.sh" "$app/uninstall.sh"
put 644 "$here/spyglass.svg" "$app/spyglass.svg"
for licence in "$here"/licences/*; do put 644 "$licence" "$app/licences/${licence##*/}"; done
mkdir -p "$HOME/.local/bin" "$data/applications"
ln -sf "$app/spyglass" "$HOME/.local/bin/spyglass"
cat > "$data/applications/spyglass.desktop" <<ENTRY
[Desktop Entry]
Type=Application
Name=Spyglass
Comment=Points X-Plane's camera at the aircraft you choose
Exec="$app/spyglass"
Icon=$app/spyglass.svg
Terminal=true
Categories=Game;Simulation;
ENTRY
echo "Installed Spyglass. Start it from your applications menu, or run: $HOME/.local/bin/spyglass"

if [ "$want" = yes ]; then
  put 644 "$here/Spyglass.xpl" "$folder/$plugin/lin_x64/Spyglass.xpl"
  printf '%s\n' "$folder" > "$record"
  echo "Installed the X-Plane plugin in $folder. X-Plane loads it the next time it starts."
fi
