#!/bin/sh
# Takes out what Spyglass's Linux installer put in. Your saved views and log are kept.
set -eu
app=$HOME/.local/lib/spyglass
data=${XDG_DATA_HOME:-$HOME/.local/share}
if [ -f "$app/x-plane-folder" ]; then
  plugin=$(cat "$app/x-plane-folder")/Resources/plugins/Spyglass
  rm -f "$plugin/lin_x64/Spyglass.xpl"
  rmdir "$plugin/lin_x64" "$plugin" 2>/dev/null || true
fi
rm -f "$HOME/.local/bin/spyglass" "$data/applications/spyglass.desktop"
rm -f "$app/spyglass" "$app/spyglass.svg" "$app/x-plane-folder" "$app/uninstall.sh"
rm -rf "$app/licences"
rmdir "$app" 2>/dev/null || true
echo "Spyglass is uninstalled. Your saved views and log are still in $data/spyglass"
