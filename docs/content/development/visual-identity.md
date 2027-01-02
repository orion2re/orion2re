# Visual identity

## Color theme

The Orion2 Redone branding palette pairs a grass-green foreground with a
midnight-navy background.

| Color | Hex | RGB | Role |
| --- | --- | --- | --- |
| Grass green | `#329C16` | `50, 156, 22` | Emblem and primary accent |
| Midnight navy | `#0A111C` | `10, 17, 28` | Dark background |

Use these exact values when preparing project icons and other branding assets.
This palette describes the project identity; it does not change the original
game's indexed palettes or introduce a selectable in-game theme.

## Icons

The icon is built from simple vector geometry on an 80×80 canvas:

- **O:** a circle with radius 25 and a 6-unit stroke.
- **Chevrons:** two identical 90° angles with a 5.5-unit stroke.
- **Background:** a rounded square with a 13-unit corner radius.

The SVG source and PNG/ICO/ICNS exports live in `data/icons/`. Preserve transparency
around the rounded background when exporting icons.

Linux installations use the scalable SVG with a 256×256 PNG fallback. The SDL
window icon is a 256×256 BMP in `data/base/orion2re.bmp`, included in `base.zip`.
Windows executables embed the ICO as a native icon resource. macOS release app
bundles include the ICNS in `Contents/Resources`, referenced by `CFBundleIconFile`
in `Info.plist`. Bundled launches let macOS keep that icon or a Finder-assigned
custom icon rather than replacing it with the SDL window icon.
The documentation uses the ICO export as `assets/favicon.ico`.

The macOS ICNS uses the same artwork centered at 81.25% of the canvas width,
leaving roughly 9% transparent padding on each side. To regenerate just the
ICNS on macOS, use `rsvg-convert` (from librsvg) and `iconutil`:

```sh
tmp=$(mktemp -d)
mkdir "$tmp/orion2re.iconset"
for size in 16 32 128 256 512; do
    for scale in 1 2; do
        pixels=$((size * scale))
        artwork=$((pixels * 13 / 16))
        inset=$(LC_ALL=C awk -v pixels="$pixels" 'BEGIN { print pixels * 3 / 32 }')
        suffix=
        if [ "$scale" = 2 ]; then suffix=@2x; fi
        rsvg-convert -w "$artwork" -h "$artwork" --page-width "$pixels" --page-height "$pixels" \
            --left "$inset" --top "$inset" -o "$tmp/orion2re.iconset/icon_${size}x${size}${suffix}.png" \
            data/icons/orion2re.svg
    done
done
iconutil -c icns "$tmp/orion2re.iconset" -o data/icons/orion2re.icns
rm -rf "$tmp"
```

After updating the PNG, regenerate the BMP on macOS with:

```sh
sips -s format bmp data/icons/orion2re.png --out data/base/orion2re.bmp
```
