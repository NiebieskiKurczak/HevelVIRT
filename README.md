# HevelVIRT

HevelVIRT is a general-purpose full virtualization software forked from
**Oracle VirtualBox** (OSE base platform packages).

It provides a graphical user interface (Qt6) and command-line management tools
(`VBoxManage`) for running virtual machines on x86_64 hosts.

## Origin & Attribution

HevelVIRT is a fork of **VirtualBox**:

- Upstream repository: https://github.com/VirtualBox/virtualbox
- Upstream documentation: https://docs.oracle.com/en/virtualization/virtualbox/index.html

All original copyright notices in source files, documentation, and license
files are preserved as required by the license.

## Building (Linux / Arch)

1. Initialize the `kBuild` submodule:

   ```bash
   git submodule update --init --depth 1 kBuild
   ```

2. Configure:

   ```bash
   ./configure.py --with-kbuild-path="$PWD/kBuild/kBuild" \
       --disable-java --disable-gsoap --disable-gsoapsources \
       --disable-makeself --disable-openwatcom \
       --disable-dxmt --disable-dxvk --disable-libvncserver
   ```

3. For local unprivileged development runs, create `LocalConfig.kmk`:

   ```makefile
   VBOX_WITHOUT_HARDENING := 1
   # On Arch Linux, Qt6 libexec tools (moc/uic/rcc) live in /usr/lib/qt6:
   PATH_TOOL_QT6_LIBEXEC := /usr/lib/qt6
   PATH_SDK_QT6_LIBEXEC := /usr/lib/qt6
   ```

4. Build and run:

   ```bash
   source ./env.sh
   kmk -j"$(nproc)"
   ./out/linux.amd64/release/bin/VirtualBox
   ```

## License

HevelVIRT is distributed under the **GNU General Public License v3.0**
(see [COPYING](./COPYING) and [LICENSE.txt](./LICENSE.txt)).

- Original VirtualBox code: `Copyright (C) 2004-2026 Oracle and/or its affiliates.`
- Certain VirtualBox header files carry an upstream GPL-3.0 / CDDL-1.0 dual-license exception (see [COPYING](./COPYING) and [COPYING.CDDL](./COPYING.CDDL)).
- Third-party component licenses are documented in `doc/manual/en_US/dita/topics/licensing/vbox-base` (see [THIRD_PARTY_LICENSES.txt](./THIRD_PARTY_LICENSES.txt)).
- HevelVIRT modifications are licensed under GPL-3.0-only.
