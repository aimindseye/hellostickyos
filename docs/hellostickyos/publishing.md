# Publish a HelloStickyOS release

Publish from a tested commit on `main` in [aimindseye/hellostickyos](https://github.com/aimindseye/hellostickyos). GitHub Actions verifies pull requests. The release binary is built and tested locally, then uploaded with the release notes.

## Prepare the release commit

1. Set `version` in the `[hellosticky]` section of `platformio.ini`.
2. Update [the release notes](release-notes.md) with the new version and changes. Use full GitHub URLs for links in the published notes so they work from the release page.
3. Merge the release PR after the **Build Sticky firmware** check passes.

## Build and test the application image

Use a clean clone with `origin` pointing at HelloStickyOS, your working Python 3.14 and PlatformIO environment, and an authenticated GitHub CLI. Run the commands from the repository root in the same shell. Replace the example tag with `v` followed by the version from `[hellosticky]`.

```sh
tag=v1.0.1
release_asset="dist/HelloStickyOS-${tag}-sticky-app.bin"

git fetch origin main &&
git switch --detach origin/main &&
git submodule update --init --recursive &&
release_commit="$(git rev-parse HEAD)" &&
python -m platformio run -e gh_release_sticky &&
test -s .pio/build/gh_release_sticky/firmware.bin &&
mkdir -p dist &&
cp .pio/build/gh_release_sticky/firmware.bin "$release_asset"
```

Flash `$release_asset` on an existing Sticky installation using the application-only instructions at offset `0x10000`. Run the physical-device checklist and keep the exact file you flashed for upload. [Build and device testing](build-and-test.md#update-an-existing-test-device)

## Tag and publish

Tag the commit that produced the tested binary. The asset naming follows [v1.0.0](https://github.com/aimindseye/hellostickyos/releases/tag/v1.0.0).

```sh
test "$(git rev-parse HEAD)" = "$release_commit" &&
test -s "$release_asset" &&
git tag -a "$tag" "$release_commit" -m "HelloStickyOS $tag" &&
git push origin "refs/tags/$tag" &&
gh release create "$tag" "$release_asset" \
  --repo aimindseye/hellostickyos \
  --verify-tag \
  --title "HelloStickyOS $tag" \
  --notes-file docs/hellostickyos/release-notes.md
```

Open the new release page and verify the notes and the `HelloStickyOS-<tag>-sticky-app.bin` download. If the tag push succeeded and release creation failed before creating the release, retry the `gh release create` command with the same tested binary.
