#!/bin/sh
# Takes out what Spyglass's Mac installer put in. Your saved views and log are kept.
set -eu
data="$HOME/Library/Application Support/Spyglass"
if [ -f "$data/x-plane-folders" ]; then
  while IFS= read -r folder; do
    plugin=$folder/Resources/plugins/Spyglass
    rm -f "$plugin/mac_x64/Spyglass.xpl"
    rmdir "$plugin/mac_x64" "$plugin" 2>/dev/null || true
  done < "$data/x-plane-folders"
  rm -f "$data/x-plane-folders"
fi
rm -rf "$HOME/Applications/Spyglass.app"
pkgutil --volume "$HOME" --forget spyglass.app >/dev/null 2>&1 || true
echo "Spyglass is uninstalled. Your saved views and log are still in $data"
