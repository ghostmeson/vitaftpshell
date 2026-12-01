# Icon sources

The row marks are 16x16 1-bit masks. The SVGs here are the provenance; the
masks are committed in `src/gfx/file_icons.c` and drawn by `file_icon_draw`.

## Sets

- `heroicons/` — [Heroicons](https://github.com/tailwindlabs/heroicons) 16/solid
  v2.2.0 (MIT), fourteen files. Navigation and content.
- `bootstrap/` — [Bootstrap Icons](https://github.com/twbs/icons) v1.13.2 (MIT),
  two files: `sd-card-fill` and `device-ssd-fill`. The storage pair.
- `project/` — GPLv3 masks drawn for this app on the same grid: the gamepad,
  the disc, and the game-card cartridge.

The notices are in `LICENSES/HEROICONS-MIT.txt` and
`LICENSES/BOOTSTRAP-MIT.txt`; `docs/THIRD_PARTY.md` names every file.

## Recipe

The conversion is a one-time authoring step, not a build dependency. It uses
[resvg](https://github.com/linebender/resvg) through the `resvg-py` bindings:

```sh
python3 -m venv .venv-icons
.venv-icons/bin/pip install resvg-py
.venv-icons/bin/python tools/icons/rasterise.py
```

The script renders each SVG at 16x16, thresholds the alpha channel at 50 %,
and rewrites `src/gfx/file_icons.c`. It prints each mask as ASCII and the
checksum the host test pins.

Do not edit the masks by hand. A mask change means re-running the recipe and
updating the pinned checksum in `tools/test/test_gfx.c`.

`tools/test/check_icon_sources.py` runs in the host gate and checks the
sources' 16x16 viewBox, the file counts, and the notices.
