# Contributing

Issues and pull requests are welcome.

## Before you open a pull request

1. **Build and test against an engine you have.**

   ```
   Tools/ci/build_and_test.sh /path/to/UnrealEngine
   ```

   The script runs Epic's `BuildPlugin`, builds a throwaway host project, and runs every `RotatingHabitat.*` automation test headless.

   In the editor, the same tests are under Tools > Session Frontend > Automation. Filter on `RotatingHabitat`.

2. **Run the engine-free checks.**

   ```
   pip install clang-format==18.1.8
   bash Tools/ci/check.sh
   ```

   Install the pinned `clang-format` once. `shellcheck` must be on your `PATH`. This is the same command the no-engine CI job runs. It checks the plugin descriptor, the Unreal source rules, license headers, formatting and the shell scripts. It does not compile the plugin, so it does not replace step 1.

   The style is Epic's coding standard: tabs, Allman braces, and the `U`/`A`/`F`/`E` type prefixes. To fix formatting, run `clang-format -i $(git ls-files '*.h' '*.cpp')`.

3. **Add a test** for any change in behaviour. Where a physics result has an exact answer, test against it: see `Source/RotatingHabitat/Private/Tests`.

4. **Add a line under `[Unreleased]`** in `CHANGELOG.md`.

## Engine versions

The plugin supports Unreal Engine 5.8 and 5.9. CI builds and tests both. Where the two need different code, use the engine version macros from `Misc/EngineVersionComparison.h`:

```cpp
#if UE_VERSION_NEWER_THAN_OR_EQUAL(5, 9, 0)
```

## Scope

This plugin is physics for rotating habitats: gravity, Coriolis, character movement and view. It holds no game content.

## Continuous integration

`.github/workflows/ci.yml` runs on every push to `main` and on every pull request. It has two parts:

- **Checks with no engine.** These always run, through `Tools/ci/check.sh`:
  - the plugin descriptor;
  - the Unreal source rules in `Tools/ci/check_source.py`;
  - `clang-format`;
  - license headers;
  - `shellcheck`.
- **Unreal Engine 5.8 and 5.9.** For each version the job runs `Tools/ci/build_and_test.sh` inside Epic's official engine container. That covers `BuildPlugin` for Editor, Development and Shipping, then the automation tests.

Epic's container images are only available to GitHub accounts linked to an Epic Games account (see [Epic's container documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/quick-start-guide-for-using-container-images-in-unreal-engine)). To enable the engine job, a maintainer sets two repository secrets:

| Secret | Value |
|---|---|
| `EPIC_GHCR_USER` | the linked GitHub username |
| `EPIC_GHCR_TOKEN` | a classic personal access token from that account with the `read:packages` scope |

If the secrets are missing, which is always the case for pull requests from forks, the engine job is skipped with a notice. The image tags default to `dev-slim-5.8` and `dev-slim-5.9`. Override them with the repository variables `UE_IMAGE_5_8` and `UE_IMAGE_5_9`.

`BuildPlugin` runs with `-StrictIncludes` (no unity build, no precompiled headers), so a missing include fails the build. Both modules set shadow-variable and undefined-identifier warnings to errors. Unsafe-cast warnings stay warnings, because making them errors fails the build on Chaos headers. The script then fails if a deprecation or unsafe-cast diagnostic is attributed to a file under `Source/RotatingHabitat`. The same diagnostic in an engine header does not fail it.

## Releases

1. Move the `[Unreleased]` entries in `CHANGELOG.md` under a new version heading.
2. Set `VersionName` in `RotatingHabitat.uplugin` to the same version.
3. Push a tag `vX.Y.Z`.

`release.yml` reruns CI, checks that the tag matches the plugin version, and publishes a GitHub release. The release carries a source zip and the changelog section as its notes.
