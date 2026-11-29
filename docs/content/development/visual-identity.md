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
in `Info.plist`, so Finder can display the icon before the game is launched.
The documentation uses the ICO export as `assets/favicon.ico`.

After updating the PNG, regenerate the BMP on macOS with:

```sh
sips -s format bmp data/icons/orion2re.png --out data/base/orion2re.bmp
```
