# LplKernel

Kernel of the Laplace project

## Description

This is the kernel of the Laplace project.

![image](docs/image.gif)

## Try it on a PC

Each release from 0.2.0 on carries two images that start a PC from a USB stick, **at your own risk**:
`lpl-client` draws a world to walk in; `lpl-server` shows its version, then runs the engine without a
screen and logs to the first serial port. Both are in the
[latest release](https://github.com/MasterLaplace/LplKernel/releases/latest).

1. Write the image to a USB stick, **which erases the stick**. On Windows, [Rufus](https://rufus.ie) does it:
   choose "Write in DD Image mode" when it asks. On Linux, `lsblk` names the stick, then
   `sudo dd if=<image> of=/dev/<stick> bs=4M conv=fsync` erases whatever disk you name.
2. In the PC's firmware settings, turn Secure Boot off: the image is not signed. On a PC whose disk
   BitLocker encrypts, **have its [recovery key](https://aka.ms/myrecoverykey) at hand first**: Windows can
   ask for it [as long as Secure Boot is off](https://learn.microsoft.com/en-us/windows/security/operating-system-security/data-protection/bitlocker/preboot-recovery-screen).
3. Start the PC with the stick in, open the firmware's boot menu (often F12, F11, F9 or Esc) and choose
   the stick. To leave, hold the power button, take the stick out and put the firmware settings back.

What to expect:

- **A PC that starts by UEFI** runs the client on one processor only, because the kernel does not find the
  ACPI tables there yet ([#279](https://github.com/MasterLaplace/LplKernel/issues/279)). The server shows
  nothing there: its text needs a PC that starts by BIOS, which firmwares call Legacy or CSM.
- **The keyboard and the mouse** are read as PS/2 ones. A laptop's own often are; a USB one works only where
  the firmware presents it as PS/2.
- **No shell**, on purpose: the console is left out of the image, not merely locked, so there is no command to
  type and nothing there to attack. [Talos Linux](https://docs.siderolabs.com/talos/v1.11/learn-more/philosophy)
  makes the same choice.
- **Your disks**: a release image is published after `tools/boot-usb-stick.sh` started it under QEMU, by BIOS
  and by UEFI, beside a SATA and an NVMe disk that both came out unchanged.
- **No run on a real PC has been reported yet**, so yours is worth
  [an issue](https://github.com/MasterLaplace/LplKernel/issues/new): the machine, and a photo of the screen.

## How it is put together

The kernel image links five libraries, each from its own place:

| Library | What it is | Where it comes from |
|---|---|---|
| `libk` | the freestanding C library | `libc/` |
| `libkxx` | the C++ runtime: `operator new`, the ABI, `kstd` | `libkxx/` |
| `libengine` | the engine: maths, ECS, physics, rendering, worlds | [LplPlugin](https://github.com/MasterLaplace/LplPlugin), a sibling checkout (`LPLPLUGIN_ROOT`) |
| `libassistant` | inference and the agent, in ring 0 | [LplAssistant](https://github.com/Christian-guajardo/LplAssistant), a sibling checkout (`LPLASSISTANT_ROOT`) |
| `libknowledge` | the reader of knowledge images | [LplKnowledge](https://github.com/MasterLaplace/LplKnowledge), a sibling checkout (`LPLKNOWLEDGE_ROOT`) |

Without LplPlugin the kernel is plain C and still builds and boots; without LplAssistant or
LplKnowledge it boots without those layers. `DEPENDENCIES.lock` names the commit of each sibling
the kernel was tested with: `tools/deps.sh status` compares it with the checkouts next to this one,
and `tools/deps.sh fetch` clones exactly those commits.

## Dependencies

to build the kernel, you need to install the following dependencies:
```sh
sudo apt update
sudo apt install build-essential bison flex libgmp3-dev libmpc-dev libmpfr-dev texinfo grub-pc-bin grub-efi-amd64-bin grub-common mtools xorriso

mkdir -p ~/src
cd ~/src
wget http://ftp.gnu.org/gnu/binutils/binutils-2.36.tar.gz
tar -xvf binutils-2.36.tar.gz
wget http://ftp.gnu.org/gnu/gcc/gcc-10.2.0/gcc-10.2.0.tar.gz
tar -xvf gcc-10.2.0.tar.gz

mkdir -p ~/src/build-binutils
cd ~/src/build-binutils
../binutils-2.36/configure --target=i686-elf --prefix=/usr/local/i686-elf --disable-nls --disable-werror
make -j$(nproc)
sudo make install

mkdir -p ~/src/build-gcc
cd ~/src/build-gcc
../gcc-10.2.0/configure --target=i686-elf --prefix=/usr/local/i686-elf --disable-nls --enable-languages=c,c++ --without-headers
make all-gcc -j$(nproc)
make all-target-libgcc -j$(nproc)
sudo make install-gcc
sudo make install-target-libgcc

echo 'export PATH=/usr/local/i686-elf/bin:$PATH' >> ~/.zshrc
source ~/.zshrc
```

to run the kernel, you need to install QEMU:
```sh
sudo apt install qemu-system-x86 qemu-utils
```

> [!NOTE]
> If your terminal comes from the VSCode snap package the
> Snap runtime injects library paths (`/snap/core20/...`) into the
> environment which confuse `qemu-system-*` and lead to a symbol lookup
> error for `libpthread.so.0`.  The `qemu.sh` wrapper now clears that
> environment automatically, but you can also work around the problem by
> running the command from a non‑snap shell or by prefixing it with `sudo`.

## Build

```sh
cd LplKernel

./clean.sh
./build.sh --client   # deterministic client profile
./build.sh --server   # throughput server profile
```

### Build ISO per profile

```sh
./iso.sh --client
cp lpl.iso lpl-client.iso

./iso.sh --server
cp lpl.iso lpl-server.iso
```

### One-shot dual-profile pipeline

```sh
./pipeline_profiles.sh
```

Pipeline outputs:

- `lpl-client.iso`
- `lpl-server.iso`
- `lpl-client.kernel`
- `lpl-server.kernel`

## Run

```sh
./qemu.sh --client  # graphics + deterministic policy
./qemu.sh --server  # text + throughput policy
```

### Running using nix

```sh
nix run github:MasterLaplace/LplKernel
```

## Keyboard layout

LplKernel ships several keyboard layouts. The default is **US QWERTY**.

### Choose the layout at build time

Pass `--azerty` (French AZERTY) or `--qwerty` (US QWERTY, the default) to
`build.sh`. The flag combines with the profile flags and is forwarded by
`iso.sh` / `qemu.sh` (they source `build.sh`):

```sh
./build.sh --client --azerty   # deterministic client, French AZERTY
./build.sh --server            # throughput server, US QWERTY (default)
./qemu.sh  --client --azerty   # build + ISO + run, French AZERTY
```

Changing the layout flag is recorded in `.last_build_mode` and triggers an
automatic clean rebuild, so stale objects never leak across layouts.

### Switch the layout at runtime

In **text-mode** builds (`--server` / `--text`) the interactive console exposes
a `layout` command:

```
> layout        # show the active layout
> layout fr     # switch to French AZERTY
> layout us     # switch to US QWERTY
```

> In graphics/client builds the interactive command parser is disabled, so the
> build-time flag (`--azerty` / `--qwerty`) is the way to choose the layout there.

> The guest performs the scancode → character mapping itself, so selecting the
> layout that matches your physical keyboard is sufficient. QEMU's `-k` option
> only affects VNC sessions and is not needed for the local display.

## Debugging

The project is configured for VSCode debugging with GDB and QEMU integration.

### Quick Start

Press **F5** in VSCode to:
1. Build the kernel automatically
2. Launch QEMU with GDB server (`-s -S`)
3. Connect GDB and set breakpoints at kernel startup (`kernel_main`, `kernel_initialize`)
4. Start debugging with full source-level debugging support

### Available Tasks

Use `Ctrl+Shift+P` → "Tasks: Run Task" to access:

- **Build Kernel** - Compile the kernel (`./build.sh`)
- **Build Kernel (Client)** - Compile deterministic client profile (`./build.sh --client`)
- **Build Kernel (Server)** - Compile throughput server profile (`./build.sh --server`)
- **Launch QEMU with GDB** - Start QEMU in debug mode (background task)
- **Run QEMU (No Debug)** - Run kernel without debugging
- **Build ISO** - Create bootable ISO image
- **Build ISO (Client)** - Create client-profile ISO (`./iso.sh --client`)
- **Build ISO (Server)** - Create server-profile ISO (`./iso.sh --server`)
- **Validate Pipeline (Client+Server)** - Build both profiles and generate distinct artifacts
- **Kill QEMU** - Stop running QEMU instances

### Custom GDB Commands

The `.gdbinit` file provides kernel-specific debugging helpers:

```gdb
dump_pd [address]     # Dump page directory entries with flags
dump_gdt              # Display GDT information (segments, base, limit, flags)
show_mode             # Show CPU mode (protected, paging, PAE, interrupts)
```

### Debug Output Files

When debugging, QEMU generates log files in the project root:

- **`serial.log`** - Serial output from the kernel (COM1)
- **`qemu.log`** - QEMU debug logs (interrupts, CPU resets)

### Manual GDB Connection

If you need to connect GDB manually:

```sh
# Terminal 1: Start QEMU with GDB server
qemu-system-i386 -cdrom lpl.iso -s -S

# Terminal 2: Connect GDB
i686-elf-gdb kernel/lpl.kernel
(gdb) target remote localhost:1234
(gdb) break kernel_main
(gdb) continue
```

### Debugging Tips

- **Breakpoints**: Set breakpoints on functions before hardware initialization
- **Watchpoints**: Use `watch variable` to track memory changes
- **Page Tables**: Use `dump_pd` to inspect paging structures
- **GDT/Segments**: Use `dump_gdt` to verify segmentation setup
- **CPU State**: Use `show_mode` to check protected mode, paging, interrupts
- **Registers**: All CPU registers are displayed automatically at each breakpoint
- **Tick**: `-append lpl.timer=pit` keeps the tick on the PIT, the path a failed calibration of the local timer takes
- **Local timer**: under KVM, `-cpu host` offers TSC-deadline mode, in which a tickless sleep arms its wake-up
  (`tsc_deadline=1` in the `[LPLTLM] machine` record); `-cpu host,-tsc-deadline` keeps it counting down, as under TCG
- **Screen size**: `LPL_SCREEN_MODE=1920x1080x32 ./iso.sh --client` packs an ISO that asks GRUB for that screen, and
  for 1024x768 where the machine does not offer it
- **ACPI tables**: `-append lpl.acpi.tables=print` prints the tables of the boot's ACPI directory (the root table's
  entries and the DSDT) as acpidump does; `build/acpi-host/test-acpi --firmware-log serial.log` runs the ACPI tests
  on those bytes on the build machine
- **Network card**: QEMU's `pc` machine attaches an Intel 82540EM, which the `e1000` tests drive through its PHY
  loopback; one test sends a frame with the loopback off, which reaches QEMU's network backend. `-nic none` skips
  them, and so does q35, whose 82574L the driver does not drive yet (#878): `-nic user,model=e1000` gives it an 82540EM

### Requirements

- Cross-compiler at `/usr/local/i686-elf/bin/i686-elf-gcc` (or update `.vscode/c_cpp_properties.json`)
- QEMU installed (`qemu-system-i386`)
- GDB with i686-elf support

## Portfolio / Live demo

The Laplace project has a showcase site (Astro + Tailwind) in [`site/`](site/) that presents
LplKernel, LplPlugin, and the origin projects (Engine-3D, Flakkari), plus a blog/papers section.
Its headline feature is an **in-browser boot of the kernel** via the [v86](https://github.com/copy/v86)
WASM emulator — visitors can run both the text-console and graphics profiles without installing
anything.

- **Hosting:** GitHub Pages, served from the `gh-pages` branch. The site source stays on `main`
  under `site/`; only the built output is published to `gh-pages` (never polluting `main`).
- **CI:** [`.github/workflows/deploy_portfolio.yml`](.github/workflows/deploy_portfolio.yml) runs on
  every push to `main`. It reuses the cached i686-elf toolchain, rebuilds `lpl-client.iso` /
  `lpl-server.iso` via `pipeline_profiles.sh`, builds the Astro site, embeds the fresh ISOs, and
  publishes to `gh-pages` — so the live demo always matches the latest commit.
- **One-time setup:** after the first successful run, set **Settings → Pages → Source: Branch
  `gh-pages` / (root)**.

Local development:

```sh
cd site
npm install
npm run fetch-v86              # vendor the v86 runtime blobs
../pipeline_profiles.sh        # build the ISOs (from repo root)
cp ../lpl-*.iso public/isos/   # let the local emulator find them
npm run dev
```

The roadmap page is built from the GitHub issues when `GITHUB_TOKEN` or `GH_TOKEN` is set (for
example `GITHUB_TOKEN=$(gh auth token) npm run dev`). The token is optional: without it, or when the
roadmap could not be built from the issues, the site still builds and the page shows the hand-written
fallback in `site/src/data/roadmap.ts` under a notice.

## Roadmap

The roadmap is the issues: the [Laplace project](https://github.com/users/MasterLaplace/projects/7)
orders them, and the [roadmap page](https://masterlaplace.github.io/LplKernel/roadmap/) of the site
is built from them.

## Contributing

Read [CONTRIBUTING](.github/CONTRIBUTING.md): where a change goes, the determinism contract, the
slice workflow, and the rules of the kernel code. The flow every Laplace repository shares is linked
from there.

## References

- [OSDev Wiki](https://wiki.osdev.org/Main_Page)
- [OSDev Notes](https://github.com/dreamportdev/Osdev-Notes/tree/master)

## License

This project is licensed under the MIT License: see the [LICENSE](LICENSE) file.

## Author

This project is authored by [Master Laplace](https://github.com/MasterLaplace).
