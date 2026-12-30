#!/ usr / bin / env bash
#Builds the installers(ADR 0016) into spyglass /                               \
    build /.The Mac one can only be made on a Mac,                             \
    and the Windows one
#needs Inno Setup : see windows() below.
#
#Usage : installer / build.sh builds Spyglass for each system, and packs it
#installer / build.sh windows < x64 build> < x86 build>                        \
    packs builds already made
#installer / build.sh linux < x64 build>
#installer / build.sh mac < universal build>
set - euo pipefail

          repo = $(cd "$(dirname " $0 ")/.." && pwd) installer =
    $repo / installer spyglass =
        $repo / spyglass out =
            $spyglass / build work =
                $(mktemp - d "${TMPDIR:-/tmp}/spyglass-installer.XXXXXX")
                    trap 'rm -rf "$work"' EXIT

                    need() {
  command - v "$1" > / dev / null || {
    echo "[INST-TOOL] $1 not found: $2" > &2;
    exit 1;
  };
}
folder() { (cd "$1" && pwd); }
version_of() {
  sed - n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$1/CMakeCache.txt";
}
setting() {
  sed - n "s/^set($1 \"\(.*\)\")\$/\1/p"
          "$spyglass/CMakeLists.txt";
}

#Builds Spyglass in build / < name>, with the CMake options given.
build(){local dir = $out / $1 shift cmake - S "$spyglass" - B "$dir" - G Ninja -
                    DCMAKE_BUILD_TYPE = Release - DSPYGLASS_TESTS = OFF
        "$@" cmake-- build "$dir"}

#The licences of the libraries built into Spyglass.
licences(){mkdir - p
           "$1" cp "$spyglass/third_party/json-schema-validator/LICENSE"
           "$1/json-schema-validator.txt" cp
           "$spyglass/third_party/nlohmann/LICENSE.MIT"
           "$1/nlohmann-json.txt" cp "$spyglass/third_party/spdlog/LICENSE"
           "$1/spdlog.txt" cp "$spyglass/xplane/sdk/license.txt"
           "$1/x-plane-sdk.txt"}

#The time now as a Windows FILETIME, which is how MSFS's layout.json dates files.
filetime() {
  echo "$((($(date +%s) + 11644473600) * 10000000))";
}

#Puts the MSFS label                                                           \
    panel 's package together in <folder>, dated <date>. Only MSFS' s SDK can  \
        make the.spb,
#so the one it made is committed; everything else in the package is the panel's own files, unchanged.
panel() {
  local to = $1 date = $2 panel =
      $spyglass / msfs / panel file size separator = "" local xml =
          InGamePanel_SpyglassLabel.xml if !cmp - s <
          (tr - d '\r' < "$panel/built/$xml") <
          (tr - d '\r' < "$panel/project/PackageSources/InGamePanels/$xml");
  then echo "[INST-PANEL] $xml has changed since built/ was made: run "
            "spyglass/msfs/panel/install.cmd on the PC and commit built/" >
      &2 exit 1 fi mkdir - p "$to/InGamePanels" cp -
          R "$panel/project/PackageSources/html_ui"
            "$to/" rm -
          rf "$to/html_ui/InGamePanels/SpyglassLabel/"
             "logos" #the user's own, never shipped cp
          "$panel/built/InGamePanel_SpyglassLabel.spb"
          "$to/InGamePanels/"
#Lower - case paths, as the SDK writes them.One file to a line,                \
    after a line spyglass.iss looks for to add the user's logos.
  {
    printf '{\n  "content": [\n'(cd "$to" &&find.- type f | sed 's:^\./::' |
                                     LC_ALL = C sort) |
        while IFS = read - r file;
    do
      printf '%s    {"path": "%s", "size": %d, "date": %s}' "$separator"
                                                            "$(tr "
          [:upper:] " "
          [:lower:] " <<< " $file ")"
                    "$(wc -c < " $to /
                        $file
                        ")"
                        "$date" separator = $ ',\n' done printf '\n  ]\n}\n'
  }
  > "$work/layout.json" size =
      $(find "$to" - type f - exec cat{} + | wc - c) mv
      "$work/layout.json"
      "$to/"
#The SDK's manifest counts the logos of the PC it ran on.
      sed "s/\"total_package_size\": \"[0-9]*\"/\"total_package_size\": "
          "\"$((size))\"/"
      "$panel/built/manifest.json" > "$to/manifest.json"
}

#Puts what the Windows installer packs in one folder,                          \
    with its script.Inno Setup only runs on Windows, or under
#Wine : ISCC names a command that runs its compiler,                           \
    such as "wine /path/to/ISCC.exe".Without one, a zip of the
#folder is made, to compile on a PC.
windows() {
  local x64 x86 version date name files x64 = $(folder "$1") x86 =
      $(folder "$2") version = $(version_of "$x64") if[-z "$version"] ||
                               ["$version" != "$(version_of " $x86 ")"];
  then echo "[INST-VERSION] the builds are of different versions: x64 "
            "'$version', x86 '$(version_of " $x86 ")'" > & 2 exit 1 fi name =
      Spyglass - $version - windows files =
          $work / $name - files date =
              $(filetime) mkdir -
              p "$files" /
                  {app, euroscope, xplane} cp
                  "$x64/app/spyglass.exe"
                  "$x64/app/spyglass-msfs.dll"
                  "$files/app/" cp "$x86/euroscope/plugin/Spyglass.dll"
                  "$files/euroscope/" cp "$x64/xplane/plugin/Spyglass.xpl"
                  "$files/xplane/" licences "$files/licences" cp
                  "$spyglass/msfs/client/README.md"
                  "$files/licences/spyglass-msfs.txt" cp
                  "$spyglass/msfs/client/LICENSE.LGPL-3.0.txt"
                  "$files/licences/spyglass-msfs-LGPL-3.0.txt" cp
                  "$spyglass/msfs/client/LICENSE.GPL-3.0.txt"
                  "$files/licences/spyglass-msfs-GPL-3.0.txt" cp
                  "$spyglass/third_party/webview2/LICENSE.txt"
                  "$files/licences/webview2.txt" panel "$files/panel"
                  "$date" cp "$repo" /
                  icon / {
    spyglass.ico, wizard.png, wizard - side.png
  }
  "$installer" / windows / { spyglass.iss, compile.cmd }
  "$files/"
#The mark at its start says it is UTF - 8, for the copyright sign.
      printf '\357\273\277#define VERSION "%s"\n#define AUTHOR "%s"\n#define COPYRIGHT "%s"\n#define PANEL_DATE "%s"\n' "$version"
                                                                                                                        "$(setting SPYGLASS_AUTHOR)"
                                                                                                                        "$(setting SPYGLASS_COPYRIGHT)"
                                                                                                                        "$date" >
      "$files/build.iss" if[-n "${ISCC:-}"];
  then(cd "$files" && $ISCC / Qp spyglass.iss) mv
      "$files/$name-setup.exe"
      "$out/" echo
      "$out/$name-setup.exe" else(cd "$work" && zip - qr "$name-files.zip"
                                                         "$name-files") mv
      "$work/$name-files.zip"
      "$out/" echo "$out/$name-files.zip: unzip it on a Windows PC and run "
                   "compile.cmd there, to make the installer" fi
}

linux(){local x64 version files =
            $work / linux x64 = $(folder "$1")
                version = $(version_of "$x64") licences
                          "$files/licences" cp "$x64/app/spyglass"
                          "$x64/xplane/plugin/Spyglass.xpl"
                          "$installer" /
                          linux /
                          {install, uninstall}.sh "$repo/icon/spyglass.svg"
                                                  "$files"
#No Mac attributes in the archive : Linux's tar warns about each.
                          COPYFILE_DISABLE =
                              1 tar czf "$work/files.tar.gz" -
                                  C "$files".sed
                                  "s/@VERSION@/$version/g"
                                  "$installer/linux/self-extract.sh" |
                              cat - "$work/files.tar.gz" >
                                  "$out/Spyglass-$version-linux.run" chmod + x
                                      "$out/Spyglass-$version-linux.run" echo
                                      "$out/Spyglass-$version-linux.run"}

mac() {
  need productbuild "the Mac installer can only be made on a Mac" local
      universal version app =
          $work / app / Applications / Spyglass.app /
          Contents universal = $(folder "$1") version =
              $(version_of "$universal") mkdir - p "$app/MacOS"
                                                   "$app/Resources"
                                                   "$work/packages"
                                                   "$work/pages" sed
                                                   "s/@VERSION@/$version/g"
                                                   "$installer/mac/Info.plist" >
              "$app/Info.plist" cp "$installer/mac/launch"
              "$app/MacOS/" cp "$universal/app/spyglass"
              "$installer/mac/uninstall.sh"
              "$repo/icon/spyglass.icns"
              "$app/Resources/" licences "$app/Resources/licences"
#Signed with no identity : an Apple silicon Mac runs nothing unsigned.
                  codesign-- force-- sign -
                  "$app/Resources/spyglass" codesign-- force-- sign -
                  "$work/app/Applications/Spyglass.app" pkgbuild-- quiet-- root
                  "$work/app" --install -
                  location / --component -
                  plist "$installer/mac/components.plist" --scripts
                  "$installer/mac/app" --identifier spyglass.app-- version
                  "$version"
                  "$work/packages/app.pkg"

#The plugin travels with its script, which knows where X - Plane is.
                  cp -
                  R "$installer/mac/x-plane"
                    "$work/x-plane" cp "$universal/xplane/plugin/Spyglass.xpl"
                    "$work/x-plane/" codesign-- force-- sign -
                  "$work/x-plane/"
                  "Spyglass.xpl" pkgbuild-- quiet-- nopayload-- scripts
                  "$work/x-plane" --identifier spyglass.x -
                  plane-- version "$version"
                                  "$work/packages/x-plane.pkg"

                      cp "$installer" /
                      mac /*.txt "$work/pages/"
       sed "s/@VERSION@/$version/g" "$installer/mac/distribution.xml" >
     "$work/distribution.xml"
       productbuild --quiet --distribution "$work/distribution.xml" --resources
     "$work/pages" \
         --package-path "$work/packages" "$out/Spyglass-$version-mac.pkg"
       echo "$out/Spyglass-$version-mac.pkg"
     }

     mkdir -p "$out"
     case "${1:-all} $#" in
       "all 0")
         build win-x64
     -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/toolchain-windows-x64.cmake" build
     win-x86 -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/toolchain-windows-x86.cmake"
         build linux-x64
     -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/toolchain-linux-x64.cmake" build mac
     -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0
         windows "$out/win-x64" "$out/win-x86"
         linux "$out/linux-x64"
         mac "$out/mac"
         ;;
       "windows 3") windows "$2" "$3" ;;
       "linux 2") linux "$2" ;;
       "mac 2") mac "$2" ;;
       *)
         sed -n '5,8s/^# */
                      / p' "$0" >&2 exit 2;
  ;
  esac
