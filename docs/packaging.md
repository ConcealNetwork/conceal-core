# Linux packages: Arch `.pkg.tar.zst` and Debian `.deb`

Status: Active. Manual test builds, plus release upload on tag push (added
2026-11-04, not yet run). Launchpad PPA `ppa:concealnetwork/conceal-core`
in use since 2026-12-10 (manual signed source upload, see
[Launchpad PPA](#launchpad-ppa)).
Scope: native Linux packages of the Conceal Core command-line binaries.

Last updated because: first version, added with the `Arch Linux package` and
`Debian package` workflows (2026-10-29). Same day: Debian LTO turned off after
link failures, and the observed Ubuntu dependencies and lintian results added.
Container job hosts pinned to `ubuntu-24.04` before the `ubuntu-latest` move
to 26.04. After the first Arch test passed on Omarchy, log artifacts are
uploaded only on failure (both workflows). After the Ubuntu 22.04 test, the
missing LGPL-3.0-or-later license was added to both packages. Artifacts
slimmed to package, `SHA256SUMS`, and `README.txt`; the CI upgrade test
package was dropped after it passed. 2026-11-04: linked the proposed CLI
binary rename plan (`docs/binary-naming.md`); package contents table below
still describes **current** names until that plan is accepted and
implemented. Same day (docs revision): moved the proposed-rename note below
the full contents table (including license rows) so the table markup stays
valid; see DEC-0002 / `docs/binary-naming.md` for rollout policy.

Last updated because: 2026-11-04 (6.7.6) — packages install only the new
names `conceal-daemon`, `conceal-wallet`, `conceal-walletd`, and
`conceal-optimizer` (no legacy aliases); default logs moved to the data
directory; Ubuntu 26.04 `.deb` added; both workflows also run on tag push and
attach to the GitHub Release. The earlier "manual only", "current names", and
"proposed rename" statements are superseded below. Same day: Debian versions
changed from `+ubuntu<release>` to `-<revision>~<codename>1` so a planned
Launchpad PPA upload sorts below an Ubuntu archive package of the same
upstream version. No PPA upload job exists yet *(superseded 2026-12-10,
see below)*. Same day: Arch test builds
use `pkgrel=0` instead of `0.<date>`. AUR and Omarchy keep `pkgrel=1`.

Last updated because: 2026-11-05 — Ubuntu 26.04 `.deb` configure failed because
Boost 1.90 has no `boost_system` CMake package. CMake no longer requests the
`system` component (header-only since Boost 1.69); Apple/MinGW retry path
removed. Debian `Depends` unchanged.

Last updated because: 2026-11-05 — SonarCloud `githubactions:S7637` on PR #362
flagged `softprops/action-gh-release@v3` in new `ubuntu26.yml`. All tag
release workflows and `check.yml` now pin third-party Actions to full commit
SHAs (`softprops/action-gh-release@efb35369…` = v3.0.3;
`actions/checkout@fbc6f399…` = v5.1.0). Arch/Debian package workflows already
pinned release/checkout and keep those pins.

Last updated because: 2026-12-08 — package version examples and recipe targets
moved from `6.7.6` to `6.7.7` for the pre-fork patch release. The 6.7.6 binary
rename history is unchanged. Same day: `package/deb/control`,
`package/deb/README.md`, and `.github/workflows/debian.yml` install
`libunbound-dev` so Debian builds match the Arch `unbound` dependency and
[DEC-0012](DECISIONS.md).

Last updated because: 2026-12-09 — added native Apple Silicon (arm64) macOS CI
job (`build-macos-arm64` in `.github/workflows/check.yml`) and separate tag
release workflow (`.github/workflows/macOS-arm64.yml`, targeting `macos-15`
with deployment target `11.0`, ad-hoc `codesign` after `strip`, and archive
name `ccx-cli-macOS-arm64-v<ver>.zip`). Intel `macOS.yml` and
`ccx-cli-macOS-v<ver>.zip` are unchanged. *(Superseded 2026-12-10 by matrix
consolidation below.)* Linux packages are not affected.

Last updated because: 2026-12-10 — `macos-15` Apple Silicon CI passed on
`b93a3854`. Consolidated Intel (`macos-15-intel`) and Apple Silicon (`macos-15`)
into `fail-fast: false` matrix jobs in `.github/workflows/check.yml`
(`build-macos`) and `.github/workflows/macOS.yml`, and removed the separate
`.github/workflows/macOS-arm64.yml`. Release archive names
(`ccx-cli-macOS-v<ver>.zip` and `ccx-cli-macOS-arm64-v<ver>.zip`), deployment
targets (`10.12` Intel / `11.0` arm64), and post-`strip` ad-hoc `codesign` for
arm64 are unchanged.

Last updated because: 2026-12-10 — first Launchpad PPA release. `6.7.7-1`
source packages for `jammy`, `noble`, and `resolute` from
[`.github/workflows/ppa-source.yml`](../.github/workflows/ppa-source.yml)
were signed locally and uploaded with `dput`. The "PPA planned, not
implemented" and "source format stays `3.0 (native)`" statements are
superseded: the workflow (added 2026-11-05) builds `3.0 (quilt)` with an
`.orig.tar.gz`. The release procedure is under [Launchpad PPA](#launchpad-ppa).

Last updated because: 2026-12-12 — `check.yml` `push` and `pull_request`
triggers limited to `master` and `development` (push was `**`; pull_request
had no branch filter).

Last updated because: 2026-12-30 — package version examples and recipe targets
use `6.8.1` (patch with classic blockchain storage repair, slice 5.07).
Last updated because: 2026-12-20 — package version examples and recipe targets
moved from `6.7.7` to `6.8.0` for the V9 upgrade release. Historical `6.7.6`
binary-rename and `6.7.7-1` first Launchpad PPA release notes are unchanged.

## Channels

| Package | Built by | Who installs it | Distribution |
| --- | --- | --- | --- |
| `conceal-core-<ver>-<rel>-x86_64.pkg.tar.zst` | [`.github/workflows/archlinux.yml`](../.github/workflows/archlinux.yml) | Arch Linux and Omarchy, with `pacman -U` | Workflow artifact for testing. Later submitted to the Omarchy package repository. |
| `conceal-core_<ver>-<rev>~jammy1_amd64.deb` | [`.github/workflows/debian.yml`](../.github/workflows/debian.yml) | Ubuntu 22.04 only | GitHub Release binary. Launchpad builds the same version from the PPA source upload |
| `conceal-core_<ver>-<rev>~noble1_amd64.deb` | same workflow | Ubuntu 24.04 only | same |
| `conceal-core_<ver>-<rev>~resolute1_amd64.deb` | same workflow | Ubuntu 26.04 only | same |

- Both workflows run on `workflow_dispatch` (test builds: Arch `pkgrel=0`,
  Debian revision `0`) and on any tag push (revision `1`). On a tag, a `release` job
  that runs after `test` has `contents: write` and attaches the packages,
  `<artifact>.SHA256SUMS`, and `<artifact>.README.txt` to that tag's GitHub
  Release with `softprops/action-gh-release` pinned to commit SHA v3.0.3
  (`append_body`), as the tarball workflows do. Other jobs keep
  `contents: read`. *(Supersedes "dispatch only", 2026-11-04. SHA pin added
  2026-11-05 for SonarCloud S7637.)*
- A tag push fails the `test` job if the tag differs from CMake `VERSION`,
  because `--version` must report the package's upstream version.
- Workflow artifacts expire on GitHub's retention schedule. Manual runs are
  test builds, not a pacman or apt repository and not a published release.
- The `.deb` files are not submitted to the Debian or Ubuntu archives, and
  are not part of Omarchy. The Launchpad PPA takes a signed source upload,
  not these binaries, and builds its own `.deb` files
  (see [Launchpad PPA](#launchpad-ppa)).
- The tag-triggered Ubuntu (22.04, 24.04, and since 2026-11-04 26.04 as
  `ccx-cli-ubuntu-2604`), Windows, and macOS release workflows ship the same
  four binaries in their archives. `macOS.yml` builds two archives from a
  `fail-fast: false` matrix: Intel (`ccx-cli-macOS-v<ver>.zip`) and Apple
  Silicon (`ccx-cli-macOS-arm64-v<ver>.zip`, added 2026-12-09 and consolidated
  into `macOS.yml` 2026-12-10).
- Flatpak is out of scope. A blockchain node needs network access and a large
  persistent data directory, so a sandboxed package needs its own permission
  design. Omarchy installs ordinary Arch packages, so the Arch package is the
  path there.

## Package contents

Package name: `conceal-core` on both systems.

| Path | Contents |
| --- | --- |
| `/usr/bin/conceal-daemon` | node daemon |
| `/usr/bin/conceal-wallet` | command-line wallet |
| `/usr/bin/conceal-walletd` | payment gateway service |
| `/usr/bin/conceal-optimizer` | wallet optimizer tool |
| `/usr/share/licenses/conceal-core/` (Arch) | `LICENSE` (MIT), `LICENSE.miniupnpc` (BSD-3-Clause), `LICENSE.parallel_hashmap` (Apache-2.0) |
| `/usr/share/doc/conceal-core/copyright` (Debian) | MIT, LGPL-3.0-or-later, BSD-3-Clause, and Apache-2.0, in Debian copyright format |

Renamed in 6.7.6 from `conceald`, `concealwallet`, `walletd`, and
`optimizer` ([`docs/binary-naming.md`](binary-naming.md), DEC-0002). The old
names are not installed, not even as symlinks; `test-install.sh` fails if
they are. Earlier "proposed rename / transitional alias" text here is
superseded.

The binaries write no log under `/usr/bin`. Default logs are
`conceal-daemon.log`, `conceal-wallet.log`, and `conceal-walletd.log` in the
data directory (`~/.conceal`, `~/.conceal/testnet` with `--testnet`);
`--log-file` overrides it (a bare file name still goes in the data
directory). `conceal-optimizer` logs to the console.

`/usr/bin` is where package-managed commands go; `/usr/local/bin` is for
software installed outside the package manager. Upstream
[`src/CMakeLists.txt`](../src/CMakeLists.txt) has no `install()` rules for
the four binaries, so each package copies them and sets mode `755`.

miniupnpc and parallel-hashmap are compiled into the binaries, which is why
their licenses ship too.

32 files under `src/` are LGPL-3.0-or-later: CryptoNote/Bytecoin, Karbo,
and the optimizer code, including `src/Platform/Linux/System/*`, `src/Rpc/*`,
`src/Common/*`, and `src/Wallet/WalletSerializationV2.*`. They are compiled
into every binary; `conceal-optimizer --help` prints a GNU license notice.

- **Arch:** `license=('MIT' 'LGPL-3.0-or-later' 'BSD-3-Clause' 'Apache-2.0')`.
  The LGPL text comes from Arch's shared SPDX license directory, so it is not
  copied.
- **Debian:** `copyright` lists the LGPL files in their own stanza. It points
  to `/usr/share/common-licenses/LGPL-3` and `GPL-3`.

This LGPL entry corrects the first version of these packages (2026-10-29),
which declared only MIT, BSD-3-Clause, and Apache-2.0.

Nothing else is installed. Installing, upgrading, or removing a package does
not start or enable a service, create or import a wallet, download blockchain
data, open firewall ports, enable mining, or change user configuration. There
is no Arch `.install` script and no Debian maintainer script.

## Packaging files

```text
package/
  test-install.sh       install and removal check (disposable containers only)
  arch/
    PKGBUILD
    README.md
  deb/
    control
    rules
    copyright
    changelog
    source/format
    README.md
```

The Debian build copies `package/deb` to `debian/` at the source root, because
`dpkg-buildpackage` requires that path. `/debian/` is in `.gitignore`.
Local build steps are in [`package/arch/README.md`](../package/arch/README.md)
and [`package/deb/README.md`](../package/deb/README.md).

The Debian files follow the
[Debian Packaging Tutorial](https://www.debian.org/doc/manuals/packaging-tutorial/packaging-tutorial)
(Lucas Nussbaum, version 0.30): `dh` with `debhelper-compat (= 13)` and the
CMake build system, built with `dpkg-buildpackage`, checked with `lintian`.
The `.deb` archive is never assembled by hand.

## Build settings

Both packages build the exact commit the workflow checked out (`github.sha`)
with full git history, so CMake's `git log -1` stamps the real commit into
`--version` instead of the hardcoded `COMMIT` in
[`CMakeLists.txt`](../CMakeLists.txt).

```text
-DCMAKE_BUILD_TYPE=Release -DSTATIC=OFF -DARCH=x86-64 -DBUILD_TESTS=OFF
```

- Two compile jobs. The Debian jobs also add the 6 GB swap file the Ubuntu
  release jobs use. The Arch job runs in a container, where swap cannot be
  added; it relies on the runner's memory.
- `STATIC=OFF`: the binaries link the distribution's shared Boost, libstdc++,
  and glibc. The in-tree libraries and miniupnpc are static archives, as
  upstream declares them. The binaries are not fully static; `ldd` output is
  saved with each build.
- CPU baseline: generic x86-64 with AES-NI. CMake passes `-march=x86-64` and
  `-maes`. `NO_AES` stays off, so a CPU without AES-NI is not supported.
  `-march=native` is never used.
- Arch uses its standard `makepkg.conf` flags (`-O2`, `_FORTIFY_SOURCE=3`,
  stack clash and CET protection). The PKGBUILD removes any `-march=` from
  `CFLAGS` and `CXXFLAGS`, so a host-specific `makepkg.conf` cannot change the
  CPU baseline. `options=('!lto' '!debug')` keeps peak build memory down and
  skips the separate debug package.
- Debian uses its standard hardening and turns LTO off
  (`DEB_BUILD_MAINT_OPTIONS="hardening=+all optimize=-lto"`), with
  `DEB_BUILD_OPTIONS="parallel=2 noddebs"`. Ubuntu's default `dpkg-buildflags`
  add `-flto=auto -ffat-lto-objects`. With LTO, the 2026-10-29 builds on
  22.04 and 24.04 failed to link, with undefined references to
  `cn_slow_hash<...>::explode_scratchpad_3()` and related members
  (`src/crypto/cn_slow_hash_hard_intel.cpp`). Without LTO, both link. Arch has
  LTO off for the same reason, plus lower peak memory.
- CMake's own `-O3 -DNDEBUG` Release flags are added after the distribution
  flags, as in the existing release builds.

On Arch, CMake 4.4.5 accepts `cmake_minimum_required(VERSION 3.5)` with a
deprecation warning (2026-10-29). Ubuntu 26.04 / Boost 1.90 does not ship
`boost_systemConfig.cmake` or `libboost-system*` (header-only; stub removed
around Boost 1.89). As of 2026-11-05, top-level `CMakeLists.txt` requests
Boost components without `system` on all platforms. *(Supersedes the earlier
note that Linux `find_package(... system ...)` needed no change.)*

## Dependencies

With `STATIC=OFF`, Linux builds request these Boost components:
`filesystem`, `thread`, `date_time`, `chrono`, `regex`, `serialization`, and
`program_options`. `system` is not requested (header-only since Boost 1.69).
Only some of the listed components are still separate shared libraries. The
rest are header-only in current Boost. The binaries also need `libresolv`,
`libstdc++`, `libgcc_s`, and `libc`. There is no direct OpenSSL, zlib, or
database dependency. As of 2026-12-08 the Arch package also depends on
`unbound` so the daemon can validate DNS checkpoint TXT records.

### Arch

- `depends=('boost-libs' 'glibc' 'libgcc' 'libstdc++' 'unbound')`
- `makedepends=('boost' 'cmake' 'git' 'unbound')`, plus `base-devel`

Arch splits `gcc-libs` into `libgcc` and `libstdc++`. `namcap` on the
2026-10-29 build reported the four runtime packages from that date, which
linked `libboost_filesystem` and `libboost_program_options` from Boost 1.92.
The `unbound` dependency was added on 2026-12-08 with slice 2.94. `pacman -U`
installs missing dependencies from the configured repositories.

As of 2026-12-01, official Arch `core/openssl` is 4.x (`libcrypto.so=4-64`,
`libssl.so=4-64`). The compat package `openssl-3` provides the SONAME 3
libraries for packages not yet rebuilt. Current `extra/unbound` depends on
OpenSSL 4. Keep the Arch package on shared `unbound` (do not static-link for
this packaging path): the daemon only `DT_NEEDED`s `libunbound`, so at
install time the user's repo supplies an `unbound` built for that machine's
OpenSSL. Omarchy channels can lag or partially sync during that move; a 404
for `unbound` or a transaction that upgrades `openssl` to 4.x while leaving
`curl`/`pacman`/etc. on SONAME 3 is a mirror or channel problem, not a
PKGBUILD bug. Fix with a full consistent `pacman -Syu` that also installs
`openssl-3` when needed, or switch to a channel whose mirror has OpenSSL 4
and the rebuilt dependents together. See [package/arch/README.md](../package/arch/README.md).

Last updated 2026-12-12 because Arch OpenSSL 4 / Omarchy mirror sync broke
local `unbound` installs; the Arch workflow digests and pacman provision
steps were refreshed the same day.

### Debian and Ubuntu

The build installs the prerequisite set from [README.md](../README.md) and
[`tools/deploy.sh`](../tools/deploy.sh), plus the compilers named in
`check.yml` and the packaging tools:

```bash
sudo apt-get install -y build-essential python3-dev gcc g++ git cmake libboost-all-dev libunbound-dev debhelper lintian
```

- `Build-Depends`: `debhelper-compat (= 13), cmake, git, libboost-all-dev, libunbound-dev, python3-dev`.
  `build-essential`, `gcc`, and `g++` are implied in a Debian build and are
  not listed.
- Last updated 2026-12-08 because slice 2.94 links libunbound for DNS checkpoint TXT validation ([DEC-0012](DECISIONS.md)). If `libunbound` is not installed, CMake downloads Unbound 1.22.0 and builds it statically against the system OpenSSL. That path needs OpenSSL headers (`libssl-dev`), which the Ubuntu CI images already have. Expat is built the same way when its headers are missing. A build that links the static library does not add a libunbound package to `Depends`. Installing `libunbound-dev` instead uses the shared library, and `dh_shlibdeps` then records that runtime package. The 2026-10-29 `Depends` table below was recorded before either link.
- `Depends: ${shlibs:Depends}, ${misc:Depends}`. `dh_shlibdeps` writes the
  real runtime packages, such as `libboost-filesystem1.83.0`, `libstdc++6`,
  `libc6`, and `libgcc-s1`. Those package names include the Boost version, so
  the Ubuntu 22.04 and 24.04 packages have different dependencies and cannot
  be swapped. `python3` is not a runtime dependency.

`Depends` generated on the 2026-10-29 local builds:

| Release | Toolchain | Generated `Depends` |
| --- | --- | --- |
| 22.04 | GCC 11.4, CMake 3.22.1 (apt; the GitHub runner's preinstalled 3.31.6 takes precedence there), Boost 1.74 | `libboost-filesystem1.74.0, libboost-program-options1.74.0, libc6 (>= 2.34), libgcc-s1 (>= 3.0), libstdc++6 (>= 12)` |
| 24.04 | GCC 13.3, CMake 3.28.3, Boost 1.83 | `libboost-filesystem1.83.0, libboost-program-options1.83.0, libc6 (>= 2.38), libgcc-s1 (>= 3.0), libstdc++6 (>= 13.1)` |
| 26.04 | TODO: record from the first `debian.yml` run (job log prints compiler, CMake, Boost) | TODO: from that run's `dpkg-deb --info` |

`lintian` reports no errors. Its warnings:

- `no-manual-page` for each of the four binaries. Upstream ships no man pages.
- Info-level `spelling-error-in-binary` notes for misspellings in upstream
  strings, such as `Succesfully` and `ouput`. They are left as-is, because
  packaging does not change program output.

Install with `sudo apt install ./conceal-core_*.deb`, which installs missing
dependencies. `sudo dpkg -i` does not, and leaves the package unconfigured
until `sudo apt-get -f install` runs.

## Versions, upgrade, uninstall

The upstream version is CMake's `VERSION`, or the tag when the built commit
has an exact `X.Y.Z` or `vX.Y.Z` tag. The commit is recorded in the
artifact's `README.txt` and in `--version` output, not in the package
version, so versions stay ordered.

| Build | Arch | Debian |
| --- | --- | --- |
| Manual test build | `6.8.1-0` | `6.8.1-0~<codename>1` |
| Tag release package | `6.8.1-1` | `6.8.1-1~<codename>1` |

`<codename>` comes from `/etc/os-release`: `jammy` (22.04), `noble` (24.04),
`resolute` (26.04). A 22.04 release file is
`conceal-core_6.8.1-1~jammy1_amd64.deb`.

- Arch test builds use `pkgrel=0`, so the file is
  `conceal-core-6.8.1-0-x86_64.pkg.tar.zst`. The date stamp is gone
  (2026-11-04): AUR and Omarchy do not use one, and their recipes stay at
  `pkgrel=1` (`package/arch/README.md`). Two test builds share `6.8.1-0`;
  `pacman -U` reinstalls that version. `pkgrel=1` upgrades `pkgrel=0`.
- Debian test builds carry no date. Two test builds of the same upstream
  version share `6.8.1-0~<codename>1`: install the second with
  `sudo apt install --reinstall ./conceal-core_*_amd64.deb`.
- Revision `1` sorts above revision `0`, so `6.8.1-1~jammy1` upgrades
  `6.8.1-0~jammy1`. Checked with `dpkg --compare-versions` on 2026-11-04
  (same ordering for any `X.Y.Z`):
  `6.7.6-0~jammy1` < `6.7.6-1~jammy1` < `6.7.6-1~jammy2`, and
  `6.7.6-1~jammy1` < `6.7.6-1~noble1` < `6.7.6-1~resolute1`.
- `+ubuntu22.04` (used earlier the same day) is superseded. `+` sorts after a
  plain revision, so that package would look newer than an Ubuntu archive
  package `6.8.1-1` and block it. `~` sorts before, which is what a PPA
  wants. Launchpad does not require a date in the version.
- Upgrade replaces the files in `/usr/bin` only.
- Uninstall removes the packaged files only. Wallets and blockchain data under
  the default data directory, `~/.conceal`, are never touched by installation,
  upgrade, or removal. Delete them yourself only if you mean to; that
  directory can hold wallet keys.

```bash
# Arch / Omarchy
sudo pacman -U ./conceal-core-*.pkg.tar.zst   # install or upgrade
sudo pacman -R conceal-core                   # uninstall

# Ubuntu
sudo apt install ./conceal-core_*_amd64.deb   # install or upgrade
sudo apt remove conceal-core                  # uninstall
```

### Launchpad PPA

Status: in use. First release `6.7.7-1` for `jammy`, `noble`, and
`resolute`, uploaded 2026-12-10. Launchpad build results for that upload:
TODO, record from the PPA build page.

Users install from it with:

```bash
sudo add-apt-repository ppa:concealnetwork/conceal-core
sudo apt update
sudo apt install conceal-core
```

How it fits together:

- A PPA accepts a signed source package (`.dsc` and `_source.changes` via
  `dput`), then Launchpad compiles the binary on its own builders. The
  `.deb` attached to the GitHub Release cannot be uploaded.
- [`.github/workflows/ppa-source.yml`](../.github/workflows/ppa-source.yml)
  (`workflow_dispatch` only) prepares one **unsigned** source package per
  series. It never signs and never contacts Launchpad. Signing and upload
  stay on the operator's machine, so no Launchpad or GPG secret is stored
  in GitHub.
- Source format is `3.0 (quilt)` (`package/deb/source/format`). The workflow
  exports the commit with `git archive`, stamps the exported
  `CMakeLists.txt` with the short commit (the checkout is not modified), and
  writes `conceal-core_<ver>.orig.tar.gz` with fixed mtime, owner, and gzip
  header. The tarball is byte-identical for all three series of one commit,
  which Launchpad requires when the same `.orig.tar.gz` is uploaded again.
  *(Supersedes the 2026-11-04 note that the source format stays
  `3.0 (native)`.)*
- The revision comes from the git ref the run starts from, not from an
  input. A branch gives `0` (`6.8.1-0~jammy1`, test). A tag equal to CMake
  `VERSION` (`6.8.1` or `v6.8.1`) gives `1` (`6.8.1-1~jammy1`, release). A
  tag that does not match fails the run.
- One version per Ubuntu series: `6.8.1-1~jammy1`, `6.8.1-1~noble1`,
  `6.8.1-1~resolute1`. The changelog distribution is that codename.
- The final digit is the upload count. Launchpad rejects a repeated version,
  so a rebuild of the same upstream version must become `~jammy2`. The
  workflow always writes `1`, so that rebuild is a local edit of
  `debian/changelog` followed by `dpkg-buildpackage -S`.
- Launchpad keeps the first `conceal-core_<ver>.orig.tar.gz` uploaded to a
  PPA. A later upload of the same upstream version with a different tarball
  (for example a revision `0` test from another commit, then a release from
  the tag) is rejected. Send test uploads to a separate test PPA, or do not
  upload them.
- Artifacts: `conceal-core-ppa-source-<series>`, each holding the
  `.orig.tar.gz`, `.debian.tar.xz`, `.dsc`, `_source.changes`,
  `_source.buildinfo`, `SHA256SUMS`, and `README.txt` (version, series,
  commit).

#### Release procedure

Checked end to end on 2026-12-10 for `6.7.7-1`.

One-time prerequisites: upload rights to the `concealnetwork` Launchpad
team; a GPG signing key published to `keyserver.ubuntu.com` and confirmed
on the uploader's Launchpad account; `sudo apt install devscripts dput`.

1. Confirm the release tag exists upstream and matches CMake `VERSION`:

   ```bash
   git ls-remote upstream refs/tags/<ver>
   ```

2. Run the workflow from the tag. In the web UI this is **Run workflow** >
   **Use workflow from** > **Tags** > `<ver>`.

   ```bash
   gh workflow run ppa-source.yml -R ConcealNetwork/conceal-core --ref <ver>
   gh run watch <run-id> -R ConcealNetwork/conceal-core --exit-status
   ```

   `-R` is needed when the checkout has more than one GitHub remote.

3. Download the three artifacts into an empty directory:

   ```bash
   rm -rf ppa-upload
   gh run download <run-id> -R ConcealNetwork/conceal-core -D ppa-upload
   cd ppa-upload
   ```

4. Verify every series before signing. Each must show matching checksums,
   `Version: <ver>-1~<series>1` in `README.txt` and `.changes`,
   `Distribution: <series>`, the tag's commit, a clean extract, and the same
   SHA256 for all three `.orig.tar.gz` files:

   ```bash
   for s in jammy noble resolute; do
     echo "=== $s ==="
     ( cd conceal-core-ppa-source-$s &&
       sha256sum -c --quiet SHA256SUMS && echo "checksums OK" &&
       grep -E '^(Version|Ubuntu series|Source commit):' README.txt &&
       grep -E '^(Version|Distribution):' conceal-core_*_source.changes &&
       rm -rf /tmp/ccx-x-$s &&
       dpkg-source --no-check -x conceal-core_*.dsc /tmp/ccx-x-$s >/dev/null &&
       echo "extract OK" &&
       head -1 /tmp/ccx-x-$s/debian/changelog )
   done
   sha256sum conceal-core-ppa-source-*/conceal-core_*.orig.tar.gz
   ```

5. Sign each `.changes` (this also signs the `.dsc` and `.buildinfo`), then
   check for two `Good signature` lines per series:

   ```bash
   for s in jammy noble resolute; do
     debsign -k <key-fingerprint> \
       conceal-core-ppa-source-$s/conceal-core_<ver>-1~${s}1_source.changes
   done
   for s in jammy noble resolute; do
     echo "=== $s ==="
     gpg --verify conceal-core-ppa-source-$s/conceal-core_<ver>-1~${s}1_source.changes 2>&1 | grep -E 'Good signature|BAD'
     gpg --verify conceal-core-ppa-source-$s/conceal-core_<ver>-1~${s}1.dsc 2>&1 | grep -E 'Good signature|BAD'
   done
   ```

6. Simulate, then upload:

   ```bash
   dput -s ppa:concealnetwork/conceal-core \
     conceal-core-ppa-source-jammy/conceal-core_<ver>-1~jammy1_source.changes
   for s in jammy noble resolute; do
     dput ppa:concealnetwork/conceal-core \
       conceal-core-ppa-source-$s/conceal-core_<ver>-1~${s}1_source.changes
   done
   ```

   `dput` warns that the `.orig.tar.gz` is included although the revision
   suggests it may not be needed. That is expected for the first upload of an
   upstream version; the identical tarball in the other two series is
   accepted. `dput` writes a `.upload` log next to each `.changes`; delete
   it before retrying a failed upload.

7. Launchpad emails an acceptance or rejection per series, then a build
   result. An upload signed by a key Launchpad does not know is dropped
   without any email.

## Checksums

Each artifact contains `SHA256SUMS` with the package filename and its
SHA256. Verify before installing:

```bash
sha256sum -c SHA256SUMS
```

MD5 is not used. On Arch, the `git bundle` source also has a real
`sha256sums` entry that `makepkg` verifies, never `SKIP`.

## Workflows

Every container job runs on an `ubuntu-24.04` host. It is pinned because
`ubuntu-latest` moves to Ubuntu 26.04 between 2026-10-19 and 2026-11-19
([GitHub changelog](https://github.blog/changelog/2026-09-17-ubuntu-26-generally-available-and-latest-migration/)).

### Arch Linux package

1. `build`, in `archlinux/archlinux:base-devel` pinned by digest (refreshed
   2026-12-12), after `archlinux-keyring`, `pacman -Syu`, and the build
   deps, with a short retry on transient mirror failures. This is an
   isolated Arch container, not a `devtools` clean
   chroot; nested `systemd-nspawn` is not a reliable fit for GitHub-hosted
   container jobs.
   - Root installs build dependencies, writes the `git bundle` of the
     commit, and fills `pkgver`, `pkgrel`, `_commit`, and `sha256sums` in a
     copy of the PKGBUILD.
   - `makepkg` runs as the unprivileged `builder` user.
   - Checks: `bash -n`, `namcap` on the PKGBUILD and package (any `E:` fails
     the job), file list, mode `755`, `ldd`, and license files. The output,
     compiler, CMake, Boost, and compile flags are printed in the job log.
2. `test`, in a fresh `archlinux/archlinux:base` container. `base-devel`
   cannot be used here, because its `gdb` already pulls in `boost-libs`.
   It verifies `SHA256SUMS`, then runs
   [`package/test-install.sh`](../package/test-install.sh).

### Debian package

1. `build` on GitHub-hosted `ubuntu-22.04`, `ubuntu-24.04`, and
   `ubuntu-26.04` runners. The
   build runs as the runner user; `sudo` is used only for swap and `apt-get`.
   `dpkg-buildpackage -b -us -uc` builds the binary package. Then
   `lintian --fail-on error`, `dpkg-deb --contents`, and `ldd` check it. The
   results and toolchain versions go to the job log.
2. `test` in fresh `ubuntu:22.04`, `ubuntu:24.04`, and `ubuntu:26.04`
   containers pinned by digest (26.04 digest pulled 2026-11-04). Each verifies `SHA256SUMS` and runs `package/test-install.sh` on
   its own release's package.

### What `test-install.sh` checks

1. Boost runtime libraries are absent before install.
2. Install pulls them in, all four binaries are in `/usr/bin` with mode
   `755`, `ldd` finds every library, and none of the old names
   (`conceald`, `concealwallet`, `walletd`, `optimizer`) exists.
3. `conceal-daemon --version`, `conceal-wallet --version`, and
   `conceal-walletd --version` print the upstream version and the built
   commit. `conceal-optimizer --help` prints its options. Each runs under a
   20-second timeout with a temporary `HOME` and working directory, which
   must stay empty. These paths exit before any wallet, network, or mining
   code. `conceal-wallet --version` exits with status 1 after printing; the
   test checks the output, not the exit status.
4. Log location: `conceal-walletd` with a missing container and a temporary
   `HOME` must write `$HOME/.conceal/conceal-walletd.log`, create no
   container, and leave no `*.log` in `/usr/bin`.
5. Removal deletes the four binaries and leaves a marker file in
   `~/.conceal`.

The first version also ran an upgrade to a repackaged higher revision. It
passed on Arch, Ubuntu 22.04, and Ubuntu 24.04 (2026-10-29). It was then
removed, so CI builds only what users download. Upgrades are still checked
by hand in step 5 of the developer test.

### Artifacts

Each artifact holds only what a user needs:

| Artifact | Contents |
| --- | --- |
| `conceal-core-arch-x86_64` | `.pkg.tar.zst`, `SHA256SUMS`, `README.txt` |
| `conceal-core-deb-ubuntu-2204`, `conceal-core-deb-ubuntu-2404`, `conceal-core-deb-ubuntu-2604` | `.deb`, `SHA256SUMS`, `README.txt` |
| `*-build-logs`, `*-test-logs` | build and install logs, uploaded only when the job fails |

`README.txt` gives the version, the commit, and the verify, install, check,
and uninstall commands for that package. The namcap/lintian, `ldd`,
file-list, and toolchain details are in the run's job log, not in the
artifact.

## Testing plan

The workflow checks run in containers. They do not replace a test on a real
machine.

### 1. Trigger

1. Open **Actions** in GitHub.
2. Select **Arch Linux package** or **Debian package**.
3. Choose **Run workflow**, select the branch or tag, and run it.
4. When it finishes, download the artifact from the run summary:
   `conceal-core-arch-x86_64`, `conceal-core-deb-ubuntu-2204`,
   `conceal-core-deb-ubuntu-2404`, or `conceal-core-deb-ubuntu-2604`.

With the GitHub CLI:

```bash
gh workflow run archlinux.yml --ref <branch-or-tag>
gh workflow run debian.yml --ref <branch-or-tag>
gh run list --workflow archlinux.yml --limit 1
gh run download <run-id> --name conceal-core-arch-x86_64
```

### 2. Developer test on the target OS

| Package | Machines |
| --- | --- |
| `.pkg.tar.zst` | Arch Linux x86_64, then Omarchy x86_64 |
| `~jammy1` `.deb` | Ubuntu 22.04 x86_64 |
| `~noble1` `.deb` | Ubuntu 24.04 x86_64 |
| `~resolute1` `.deb` | Ubuntu 26.04 x86_64 |

Record the OS, CPU, and the commit from `README.txt`, then:

1. In the artifact directory, run `sha256sum -c SHA256SUMS`.
2. Install with `sudo pacman -U ./conceal-core-*.pkg.tar.zst` or
   `sudo apt install ./conceal-core_*_amd64.deb`. Confirm the package
   manager lists and installs the missing dependencies.
3. Check `ls -l /usr/bin/conceal-daemon /usr/bin/conceal-wallet /usr/bin/conceal-walletd /usr/bin/conceal-optimizer`,
   and that `ls /usr/bin/conceald /usr/bin/concealwallet /usr/bin/walletd /usr/bin/optimizer`
   finds none of them.
4. Run `conceal-daemon --version`, `conceal-wallet --version`,
   `conceal-walletd --version`, and `conceal-optimizer --help`. The version
   must show the commit from `README.txt`. Do not create a wallet, start a
   sync, or mine.
5. Upgrade: install a tag release package over the test build (Arch
   `6.8.1-1` over `6.8.1-0`, Ubuntu `6.8.1-1~<codename>1` over
   `6.8.1-0~<codename>1`). Confirm `pacman -Q conceal-core` or
   `dpkg -s conceal-core` shows the release version. The binaries must still
   run.
6. Remove with `sudo pacman -R conceal-core` or `sudo apt remove conceal-core`.
   Confirm the binaries are gone and `~/.conceal`, if present, is unchanged.

Write pass or fail for each machine next to the workflow run. A passing test
shows the package installs, upgrades, and uninstalls cleanly. It does not
show that the node syncs, that wallets work correctly, or that Omarchy will
list the package.

## After the developer test

1. Tag automation: **implemented 2026-11-04, not yet run** (see Channels). A
   tag push builds revision `1` and attaches the `.pkg.tar.zst`, the three
   `.deb` files, and their renamed `SHA256SUMS` / `README.txt` to that tag's
   GitHub Release. The manual trigger stays for test builds.
2. Omarchy: submit a recipe to
   [omacom/omarchy-pkgs](https://github.com/omacom/omarchy-pkgs), as
   described in [`package/arch/README.md`](../package/arch/README.md).
   Omarchy builds from a pinned upstream tag, so this does not wait for tag
   automation or release artifacts. The recipe targets `6.8.1` (6.7.6 was the
   first tag with the `conceal-*` names). Omarchy's upstream watch proposes
   later versions. Users then
   install it with `omarchy pkg add conceal-core` or Install > Package in the
   Omarchy menu.

## Known limitations

- x86_64 only. No ARM package yet.
- A CPU without AES-NI cannot run these binaries.
- Arch is rolling. A package built today links today's Boost soname
  (`1.92.0`). After Arch moves to a newer Boost, an old artifact stops
  resolving `libboost_*`; rebuild instead of forcing it.
- Each `.deb` matches only its own Ubuntu release. Other Debian-based
  distributions are untested.
- The Arch build runs in a container, not a clean chroot.
- The 22.04 `.deb` builds on the GitHub-hosted `ubuntu-22.04` runner. GitHub
  started deprecating it on 2026-09-17 and stops supporting it on 2027-04-17.
  Before that date, move the 22.04 build into an `ubuntu:22.04` container or
  drop the 22.04 package.

## Daemon RPC and AI registration

Last updated: 2026-11-17, because AI provider registration is loopback-only and a same-host reverse proxy would hide that.

Packages install `conceal-daemon`. They do not ship a `conceal.conf`. Discovery stays off until the operator sets `--enable-ai-discovery` or `enable-ai-discovery=TRUE`. `/registeraiprovider` is accepted only from `127.0.0.0/8`. A reverse proxy on the same machine makes that path look local. Block it at the proxy. The nginx example and the rest of the rule are in [`ai-provider-discovery.md`](ai-provider-discovery.md).
