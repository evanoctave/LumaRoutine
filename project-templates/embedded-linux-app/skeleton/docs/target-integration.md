# Sysroots, Buildroot and Yocto

None of the recipes below has been built or run as part of this template. They are starting
points; the Buildroot user manual and the Yocto Project reference manual for **your** version are
the authority.

## The C library problem

The distribution cross compiler links against its own C library. A board with an older glibc can
refuse to start the result ("version `GLIBC_...' not found"). See which versions a binary needs:

```sh
aarch64-linux-gnu-objdump -T build/cross-aarch64/{{project_slug}} | grep -o 'GLIBC_[0-9.]*' | sort -uV
```

Compare with `ldd --version` on the board. Images that use musl need a musl toolchain.

## Toolchain and sysroot

A sysroot is a copy of the target's headers and libraries. The dependable way to get a matching
one is the SDK of the system that built the image (Buildroot `make sdk`, Yocto `populate_sdk`):
it brings a compiler and a sysroot that belong together.

```sh
export CROSS_PREFIX=/path/to/sdk/bin/<target-triple>-
export TARGET_SYSROOT=/path/to/sdk/<sysroot>
rm -rf build/cross-aarch64 && make cross
```

Adding only `TARGET_SYSROOT` to the Debian or Ubuntu cross compiler is a trap: that compiler was
configured with fixed search directories and goes on using its own headers and C library (on
Ubuntu 24.04 a program still linked with `--sysroot` pointing at a directory that did not exist).
Whatever you use, check which libraries were really linked:

```sh
<prefix>gcc --sysroot=<sysroot> hello.c -Wl,--trace | grep 'libc\.so'
```

If the image has no SDK, the simplest reliable alternative is to build on the board itself, or in
a container of the same distribution release as the board.

## Buildroot

Put a package in an external tree (`BR2_EXTERNAL`) as `package/<pkg>/`. `<pkg>` is the project
name in lower case and `<PKG>` is it in upper case with `-` written as `_`.

`Config.in`:

```
config BR2_PACKAGE_<PKG>
	bool "<pkg>"
	help
	  {{description}}
```

`<pkg>.mk`:

```make
<PKG>_VERSION = 0.1.0
<PKG>_SITE = /path/to/{{project_slug}}
<PKG>_SITE_METHOD = local
<PKG>_LICENSE = MIT
<PKG>_LICENSE_FILES = LICENSE
<PKG>_CONF_OPTS = -DBUILD_TESTING=OFF

$(eval $(cmake-package))
```

Source the external tree's `Config.in` as the manual describes. Buildroot installs with prefix
`/usr`, and the unit file follows it. Enabling the service needs a `<PKG>_INSTALL_INIT_SYSTEMD`
hook or a root filesystem overlay, and an image that uses systemd.

## Yocto

A recipe in your own layer, for example `recipes-apps/{{project_slug}}/{{project_slug}}_0.1.0.bb`:

```bitbake
SUMMARY = "{{description}}"
LICENSE = "MIT"
LIC_FILES_CHKSUM = "file://LICENSE;md5=<md5sum of your LICENSE file>"

SRC_URI = "git://<your-server>/<repository>.git;protocol=https;branch=main"
SRCREV = "<full commit hash>"
S = "${WORKDIR}/git"

inherit cmake systemd

EXTRA_OECMAKE = "-DBUILD_TESTING=OFF"
SYSTEMD_SERVICE:${PN} = "{{project_slug}}.service"
FILES:${PN} += "${systemd_system_unitdir}"
```

The variable syntax and the handling of `S` differ between releases. The image must use systemd
as its init manager. For day-to-day work on the source, see `devtool` in the Yocto manuals.
