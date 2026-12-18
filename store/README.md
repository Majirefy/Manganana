# Manganana — BananaOS Store package

This directory contains the Store submission metadata and release tooling for
**Manganana 1.0.2**. The app is a native dual-screen manga reader for BananaOS on
the Anbernic RG DS Plus and RG DS.

## Versioning

`VERSION` in the repository root is the single source of truth. Releases use
Semantic Versioning (`MAJOR.MINOR.PATCH`), starting at **1.0.0**.

- `main` — Store-ready releases.
- `develop` — integration for the next release.
- `feature/<name>`, `fix/<name>` — small, focused branches.
- `release/<major>.<minor>` — stabilization; tag `v<version>` here.
- `hotfix/<version>` — emergency fix from a tag, then tag a new version.

Every release is a Git tag `vX.Y.Z` with the asset
`Manganana-X.Y.Z-aarch64.zip`. The Store catalog references that tag/asset
pattern.

## Store-required content

| Content | Location / value |
|---|---|
| App id | `manganana` |
| Tile name | `Manganana` |
| Devices | `rgds-plus`, `rgds` |
| Icon | `store/apps/manganana/icon.png` (32×32) |
| Screenshots | `store/apps/manganana/screen-*.png` (320×240) |
| Catalog entry | `store/catalog-entry.json` (merge into the upstream catalog) |
| Release asset | `Manganana-{version}-aarch64.zip` |
| Package root | `Manganana/` |
| Entry point | `launch.sh`, `bin/manganana` |
| Version file | `VERSION` |
| Retained data | `config/`, `cache/` |
| Tile media | `assets/icon-256.png` |

The Store zip excludes the repository's local-only manga sample art
(`assets/pages/`, `assets/covers/`) so third-party pages are not redistributed.
It contains:

```text
Manganana.sh                 # optional manual Ports entry
Manganana/
  bin/manganana              # aarch64 executable
  launch.sh                  # cd into the app dir, restore panel power, start --banana-egl
  VERSION
  assets/                    # fonts, pinyin dictionary, icons, sample pages
  config/                    # settings/history, kept across updates
  cache/                     # page cache, kept across updates
```

The Store extracts only `Manganana/` and creates its own tile entry;
`Manganana.sh` is for users who install the zip as a Port.

## Build the release

```sh
# aarch64 binary (see ../README.md for the target build)
MANGANANA_BIN=/path/to/manganana-aarch64 ./store/package.sh
./store/validate.sh dist/Manganana-1.0.1-aarch64.zip
```

`package.sh` writes `dist/Manganana-<version>-aarch64.zip`. Upload that file to
the GitHub release tagged `v<version>`; the Store then installs and updates from
the tag.

## Submission checklist

- [ ] `VERSION` is `x.y.z`; the UI footer/About row and `--version` agree.
- [ ] Binary is aarch64 and launches from the extracted folder.
- [ ] `config/` and `cache/` are kept across updates.
- [ ] Catalog JSON validates; icon is 32×32; screenshots are 320×240.
- [ ] Tag `vX.Y.Z`; asset name matches `Manganana-{version}-aarch64.zip`.
- [ ] Merge `catalog-entry.json` into the BananaOS Store catalog; do not replace
      the upstream catalog with this file.

## Notes

- Manganana needs internet for source APIs/covers/pages. Cached chapters work
  offline.
- The app does not bundle a manga source; it talks to public source sites. Some
  sources may be blocked by DNS, geo restrictions or upstream changes.
- The app writes only inside its own folder (`config/`, `cache/`, logs). It does
  not modify system settings except the requested panel backlight brightness.
