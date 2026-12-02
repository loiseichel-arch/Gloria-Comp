#!/bin/bash
# Builds PlanetGloria-<date>-mac.dmg: ONE installer for the four plugins.
# In the installer, each plugin has its formats (VST3, Audio Unit, app
# ticked; AAX unticked), each one can be unticked.
# Like the single installers, each package first deletes the plugin's file
# under its previous name (Slapdash, Malade, Gloriaverb), format by format.
#
# usage: installer/bundle/make_bundle_dmg.sh <parts dir with <Name>-mac.tgz> <out dir>
set -euo pipefail

PARTS="$1"; OUT="$2"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
DATE="$(date +%Y-%m-%d)"
mkdir -p "$OUT" "$WORK/pkgs"

# name:old name (empty = never renamed)
PLUGINS="GloriaComp: GloriaVerb:Gloriaverb GloriaSat:Slapdash GloriaVib:Malade"

cat > "$WORK/postinstall" <<'POST'
#!/bin/bash
killall -9 AudioComponentRegistrar 2>/dev/null || true
exit 0
POST
chmod +x "$WORK/postinstall"

CHOICES=""      # <choice> elements
OUTLINE=""      # <line> elements
LISTING=""      # for the read me

make_pkg () {   # name, old, key, bundle, install folder -> package id (or nothing)
    local name="$1" old="$2" key="$3" bundle="$4" dest="$5" version="$6"
    [ -d "$bundle" ] || return 0
    local id="com.planetgloria.$(echo "$name" | tr '[:upper:]' '[:lower:]').$key"
    local root="$WORK/root-$name-$key" scripts="$WORK/scripts-$name-$key"
    mkdir -p "$root$dest" "$scripts"
    cp "$WORK/postinstall" "$scripts/postinstall"
    if [ -n "$old" ]; then
        printf '#!/bin/bash\nrm -rf "%s/%s.%s"\nexit 0\n' "$dest" "$old" "${bundle##*.}" > "$scripts/preinstall"
        chmod +x "$scripts/preinstall"
    fi
    ditto "$bundle" "$root$dest/$(basename "$bundle")" >&2
    pkgbuild --analyze --root "$root" "$WORK/$name-$key.plist" >/dev/null
    local i=0
    while /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$WORK/$name-$key.plist" 2>/dev/null; do i=$((i+1)); done
    pkgbuild --root "$root" --component-plist "$WORK/$name-$key.plist" --identifier "$id" --version "$version" \
             --install-location / --scripts "$scripts" "$WORK/pkgs/$name-$key.pkg" >&2
    echo "$id"
}

for spec in $PLUGINS; do
    name="${spec%%:*}"; old="${spec#*:}"
    dir="$WORK/parts/$name"
    mkdir -p "$dir"
    tar -C "$dir" -xzf "$PARTS/$name-mac.tgz"
    version="$(cat "$dir/VERSION")"
    LISTING="$LISTING  $name $version\n"
    sub=""
    for fmt in "vst3:VST3/$name.vst3:/Library/Audio/Plug-Ins/VST3:VST3 plug-in" \
               "au:AU/$name.component:/Library/Audio/Plug-Ins/Components:Audio Unit (AU) plug-in" \
               "aax:AAX/$name.aaxplugin:/Library/Application Support/Avid/Audio/Plug-Ins:AAX plug-in (Pro Tools, needs PACE signing)" \
               "app:Standalone/$name.app:/Applications:$name app (standalone)"; do
        IFS=: read -r key path dest title <<< "$fmt"
        id="$(make_pkg "$name" "$old" "$key" "$dir/$path" "$dest" "$version")"
        [ -n "$id" ] || continue
        start="true"; [ "$key" = "aax" ] && start="false"
        CHOICES="$CHOICES  <choice id=\"$name-$key\" title=\"$title\" start_selected=\"$start\"><pkg-ref id=\"$id\"/></choice>\n"
        CHOICES="$CHOICES  <pkg-ref id=\"$id\" version=\"$version\">$name-$key.pkg</pkg-ref>\n"
        sub="$sub      <line choice=\"$name-$key\"/>\n"
    done
    CHOICES="$CHOICES  <choice id=\"$name\" title=\"$name $version\"/>\n"
    OUTLINE="$OUTLINE    <line choice=\"$name\">\n$sub    </line>\n"
done

{
  echo '<?xml version="1.0" encoding="utf-8"?>'
  echo '<installer-gui-script minSpecVersion="2">'
  echo "  <title>Planet Gloria plug-ins ($DATE)</title>"
  echo '  <options customize="always" require-scripts="false" hostArchitectures="arm64,x86_64"/>'
  echo '  <domains enable_localSystem="true"/>'
  echo '  <volume-check><allowed-os-versions><os-version min="11.0"/></allowed-os-versions></volume-check>'
  echo '  <readme file="readme.txt"/>'
  echo '  <choices-outline>'
  printf "%b" "$OUTLINE"
  echo '  </choices-outline>'
  printf "%b" "$CHOICES"
  echo '</installer-gui-script>'
} > "$WORK/distribution.xml"

mkdir -p "$WORK/res"
export LIST="$(printf "%b" "$LISTING")" DATE
awk '{ gsub(/@DATE@/, ENVIRON["DATE"]); if ($0 == "@LIST@") print ENVIRON["LIST"]; else print }' "$HERE/readme.txt" > "$WORK/res/readme.txt"

DMGDIR="$WORK/dmg"
mkdir -p "$DMGDIR/Licenses"
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK/pkgs" --resources "$WORK/res" \
             "$DMGDIR/Install Planet Gloria.pkg"
cp "$WORK/res/readme.txt" "$DMGDIR/Read me.txt"
cp "$HERE/../../Assets/Fonts/"OFL-*.txt "$DMGDIR/Licenses/"

# hdiutil's own size guess is sometimes too small ("No space left on
# device", seen with GloriaVerb 0.7.0 and its recordings): give it the size.
SIZE_MB=$(( $(du -sm "$DMGDIR" | cut -f1) * 13 / 10 + 20 ))
hdiutil create -volname "Planet Gloria $DATE" -srcfolder "$DMGDIR" -size "${SIZE_MB}m" -fs HFS+ -ov -format UDZO "$OUT/PlanetGloria-$DATE-mac.dmg"
echo "built $OUT/PlanetGloria-$DATE-mac.dmg"
