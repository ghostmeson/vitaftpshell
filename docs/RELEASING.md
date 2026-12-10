# Releasing vitaFTPShell

The release procedure for a tagged build. It covers the dry run, the tag, the
publish, recovery, and what a release may claim. D139 governs the CI build-number
namespace; this page is the operational side of that decision.

## Tag naming

- A release tag is `v<major>.<minor>.<patch>` — `v0.1.0` for the first release.
- `VITA_VERSION` in `CMakeLists.txt` is the two-decimal form of the same version
  and also becomes `APP_VER`: the tag `v0.1.0` maps to `VITA_VERSION` `01.00`.
  Bump both in the same commit, then tag the merge commit on `main`.
- The tag is the only manual step for publication. The workflow file must
  already be on the commit the tag points at.

## Build-only dry run

Prove the pipeline before a tag exists, and again whenever the toolchain image
or the workflow changes:

```sh
gh workflow run release.yml --ref main -f publish=false
```

The run must be green, upload exactly one VPK as a run artifact, and create no
release. A manual run never publishes, even on a tag ref, unless publication is
requested.

## Tag and publish

Tag first, then let the tag publish:

```sh
git tag -a v0.1.0 -m "vitaFTPShell v0.1.0"
git push origin v0.1.0
```

The tag run repeats the host suites, builds in the pinned VitaSDK image, and
publishes only when the ref is a tag and the run is not a build-only dispatch.
The publish job owns the draft-upload-publish transaction: it deletes a stale
draft for the tag and recreates the release, and it stops on an already
published release instead of overwriting it.

## Failed-run recovery

A failed build or a missing VPK publishes nothing; a pre-existing release is
untouched.

A `test_app_thread_xfer` STOR-capture failure (`n == ...` or `memcmp(stored,
...)`) in the host-tests job is the test-harness timing race recorded in
`FIXES.md` § Host test flake, not a release-source failure. The capture mutex
and the test wait are in `main`; a tag cut before that fix can still hit the
race. Re-run the failed job; the publish job only runs after the host gate is
green.

1. Fix the cause on `main`, or re-run the failed job if the cause was
   infrastructure.
2. Recover a failed publish by dispatching the workflow **on the tag** with
   publication on:

   ```sh
   gh workflow run release.yml --ref v0.1.0 -f publish=true
   ```

3. A stale draft left by an interrupted run is deleted by the publish job's
   preflight. Do not hand-edit or hand-delete a published release to recover;
   a published release stops the job and the tag must be moved deliberately.

## Verify the published asset

```sh
gh release view v0.1.0 --json isDraft,assets,url
```

The release is correct when:

- `isDraft` is `false` and `url` resolves;
- `assets` holds exactly one VPK and no other asset;
- the asset name matches `vitaftpshell-v<version>-b<build>.vpk` for the build
  number printed by the run — the release page is the one place that carries
  the exact asset, never a summary document.

Record the tag, the asset name, and its SHA-256 in `docs/VERIFICATION.md` for the
release evidence.

## CI build-number namespace

The committed `BUILD_NUMBER` identifies the author's local builds. Release
builds occupy a separate range so a tagged build can never reuse a local number
(D139).

1. The build job seeds the counter in CI only: it writes
   `999999 + GITHUB_RUN_NUMBER` into `BUILD_NUMBER` and removes the
   `.source-stamp` file.
2. The unchanged `build.sh` increments it to `1000000 + GITHUB_RUN_NUMBER` and
   emits the VPK under that number.
3. The job reads `BUILD_NUMBER` back and asserts that one VPK exists and that its
   filename carries that number.
4. Nothing writes the CI number back to the committed `BUILD_NUMBER`; the
   committed counter stays the local identity.
5. If the derived asset name already exists on any release, publication stops.
   A recreated workflow restarts `GITHUB_RUN_NUMBER`, and this collision guard is
   what keeps two releases from sharing an asset name.

`build.sh` has no override flag by design: a second number path would bypass the
committed counter. Any local build remains in the low range; any release build is
in the CI range, so the two namespaces cannot meet.

## Claim ceiling

A release is the tested source, not a fresh hardware test.

- The D95 console pass ran on a PCH-1000 on 2026-12-10 against the UI-polish
  review-fix source (commit `5a562f4`; the build number and artifact hash are
  in `docs/VERIFICATION.md`): all 87 matrix rows pass, including the seven
  former PART rows (M5, M10, M13, M14, M25, M26, M27). The UI regression fix
  row M88 passed on the fix build (the `src/` at `7fae3fa`). M24's `imc0:`
  leg is N/A on the PCH-1000 (D154); the PCH-2000 row is future hardware.
- The v0.2.0 release asset is the UX and bug pass source: the tag's
  application source (`src/`) is the UX and bug pass source (commit `3f64183`), and CI
  rebuilds it with `VITA_VERSION` `02.00` and a CI-range build number. The
  UX and bug pass console rows are PENDING; the release notes say so and do
  not claim a fresh console run.
- Do not borrow a console result for a different source tree. If `src/` changes
  after that source, the host-tested build no longer covers the release and a
  new console pass is required.
- The release notes name the tested builds and commits and the PCH-2000
  `imc0:` follow-up; they do not claim a fresh console run.

## Screenshots and tags

Screenshots in `docs/design/` are host renders, not hardware captures.

- Re-render every README-equivalent render (`docs/design/2026-12-03-readme-*`)
  after any merge that affects the UI, and always before tagging.
- The set in `docs/design/` at any moment is not release evidence until it is
  re-rendered from the commit being tagged; renders made before the UI-polish
  merges are replaced, not reused.
- The renders attached to a release must come from the released commit — the
  same commit the tag points at — so a page never shows a screen the tag does
  not ship.
- The type in the reading zone is the Spleen stand-in, not the shipped PVF
  raster; captions say "host render".

## Toolchain image

The build job uses the dated image pinned by digest:

```text
vitasdk/vitasdk@sha256:d3a7df4c703701e55b405326791d9d4953f96c6cbeb5d584fec7eb2d3603d3f9
```

That digest is the tag `2026.08-20261203`. The date tag is mutable, so the digest
is the pin. The package set inside the image is proven by the first successful
build, which is the gate: a missing compiler, `libvita2d`, or codec library fails
before publication. Local development uses the VitaSDK 2026.08 catalogue; a
package that exists locally but not in the image is a blocked CI run, not a
reason to weaken the gate.

## Hardware session from a release

A release VPK carries a CI-range build number, and `./send.sh` refuses any
artifact whose number does not match the committed `BUILD_NUMBER`. For a
hardware session, copy the release asset by hand:

1. Start VitaShell's FTP server on the console.
2. Copy the downloaded VPK to `ftp://<vita-ip>:1337/ux0:/data/`.
3. Install it from `ux0:data/` on the console.

Keep the unstripped ELF from the failing or passing run when a hardware result
needs a stack or crash reading; the release asset alone is not enough.
