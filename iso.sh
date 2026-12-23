#!/bin/sh
set -e

# Whether the arguments name a profile, in the flags build.sh reads.
names_a_profile() {
    for argument in "$@"; do
        case "$argument" in
            --graphics | --text | --realtime | --client | --server | --satellite | --azerty | --qwerty)
                return 0
                ;;
        esac
    done
    return 1
}

# The build.sh flags that give back the profile .last_build_mode records.
last_build_profile_flags() {
    realtime=1
    graphics=0
    keyboard=us
    satellite=0
    for field in $(cat .last_build_mode); do
        case "$field" in
            REALTIME=*) realtime=${field#REALTIME=} ;;
            GRAPHICS=*) graphics=${field#GRAPHICS=} ;;
            KEYBOARD=*) keyboard=${field#KEYBOARD=} ;;
            SATELLITE=*) satellite=${field#SATELLITE=} ;;
        esac
    done
    if [ "$satellite" = 1 ]; then
        printf '%s ' --satellite
    else
        if [ "$realtime" = 0 ]; then printf '%s ' --server; else printf '%s ' --realtime; fi
        if [ "$graphics" = 1 ]; then printf '%s ' --graphics; else printf '%s ' --text; fi
    fi
    if [ "$keyboard" = fr ]; then printf '%s\n' --azerty; else printf '%s\n' --qwerty; fi
}

# Without a profile, the image is the one of the last build, not the default profile:
# `./build.sh --server && ./iso.sh` packs a server.
if ! names_a_profile "$@" && [ -f .last_build_mode ]; then
    set -- $(last_build_profile_flags) "$@"
    echo "[iso] no profile given: packing the last build's, $*"
fi

. ./build.sh "$@"

mkdir -p iso/boot/grub


cp sysroot/boot/lpl.kernel iso/boot/lpl.kernel
# GRUB loads the debug sections of a kernel nowhere, and they are most of its file: the image
# carries a copy without them. kernel/lpl.kernel keeps them, for GDB.
"${HOST}-strip" --strip-debug iso/boot/lpl.kernel

# LPL_BOOT_OPTIONS goes on the kernel's boot line, for instance
# LPL_BOOT_OPTIONS='lpl.test.require=cartridge.*' for a debug image that must run the cartridge's tests.

# LPL_SCREEN_MODE asks GRUB for another screen than the 1024x768 of the kernel's Multiboot header, for instance
# LPL_SCREEN_MODE=1920x1080x32. The `multiboot` command puts the header's mode in gfxpayload, so the line that
# replaces it comes after that command. 1024x768x32 stays the second choice: `auto` alone can hand a 24-bit screen,
# which the driver does not draw on.
SCREEN_MODE_ENTRY=""
if [ -n "${LPL_SCREEN_MODE:-}" ]; then
    SCREEN_MODE_ENTRY="    set gfxpayload=${LPL_SCREEN_MODE},1024x768x32,auto"
    [ "$GRAPHICS_MODE" = "1" ] || echo "[iso] LPL_SCREEN_MODE is ignored: a text profile has no screen mode to ask for"
fi

# The cartridge. GRUB loads it as a multiboot module, so the kernel receives a
# game as bytes without needing a filesystem — a console loads a cartridge, it
# does not mount a disk. Baked from the authored .lplscene when the host tool is
# available; an ISO without one still boots on the built-in reference pack.
CARTRIDGE_SCENE="${LPLPLUGIN_ROOT:-../LplPlugin}/assets/games/parity.lplscene"
# Build the baker from THIS tree before using it.
#
# Without this the ISO takes whichever lpl-bake happens to be lying in the build
# directory, and a stale one is not a loud failure: it writes a structurally valid
# pack whose recipe section is the size the OLD RecipeV1 had. The kernel then
# rejects it correctly (P7 reports pack_ok=0) and the viewer falls back to its
# compiled recipe, so the ISO boots, shows a world, and quietly ignores the
# cartridge it is carrying. The tool that writes the cartridge has to come from
# the same tree as the kernel that reads it.
#
# A subshell that CHANGES DIRECTORY, and with the cross-compiler variables
# cleared: xmake resolves its configuration from the working directory, and this
# script runs with CC/CXX pointing at i686-elf — so building a HOST tool from
# here otherwise hands it the kernel's own toolchain and fails with "cannot find
# known tool script for i686-elf-g++".
#
# `cd`, and not `-P` from here: xmake remembers the project a directory last built
# (.xmake/<plat>/<arch>/cache/project), so `xmake build -P ../LplPlugin` run from
# this repository records LplPlugin as THIS directory's project, and the next plain
# `xmake` here builds LplPlugin while saying "build ok". When LplPlugin was nested
# inside LplKernel, `cd` had the opposite problem (it resolved the parent project,
# and the ISO shipped a lpl-bake four days stale); a sibling has neither.
if command -v xmake >/dev/null 2>&1 && [ -f "${LPLPLUGIN_ROOT:-../LplPlugin}/xmake.lua" ]; then
    BAKER_LOG="$(mktemp)"
    if ! ( cd "${LPLPLUGIN_ROOT:-../LplPlugin}" &&
           env -u CC -u CXX -u AR -u AS -u LD -u RANLIB \
               -u CFLAGS -u CXXFLAGS -u LDFLAGS -u ASFLAGS -u SYSROOT -u DESTDIR \
               xmake build -y lpl-bake ) >"$BAKER_LOG" 2>&1; then
        echo "[iso] warning: could not rebuild lpl-bake, using whatever is present"
        # The failure is PRINTED. Swallowing it is how a stale baker survives.
        tail -20 "$BAKER_LOG" | sed 's/^/[iso]   /'
    fi
    rm -f "$BAKER_LOG"
fi

# Whichever candidate is NEWEST wins, not whichever is listed first. Two build
# trees can hold a lpl-bake (LplPlugin's, and a leftover in this repository's own
# from the time LplPlugin was nested here), and "first in the list" silently
# prefers one of them forever.
CARTRIDGE_BAKER="$(command -v lpl-bake || true)"
for candidate in build/*/*/debug/lpl-bake build/*/*/release/lpl-bake \
                 "${LPLPLUGIN_ROOT:-../LplPlugin}"/build/*/*/debug/lpl-bake \
                 "${LPLPLUGIN_ROOT:-../LplPlugin}"/build/*/*/release/lpl-bake; do
    [ -x "$candidate" ] || continue
    if [ -z "$CARTRIDGE_BAKER" ] || [ "$candidate" -nt "$CARTRIDGE_BAKER" ]; then
        CARTRIDGE_BAKER="$candidate"
    fi
done
[ -n "$CARTRIDGE_BAKER" ] && echo "[iso] baker: $CARTRIDGE_BAKER"

# The world the graphical profile DRAWS, which is a different question from the
# world the parity gate FOLDS. Two cartridges rather than one: the gate boots
# game.lplpak and compares the fold against an oracle that baked that same scene,
# so handing it a richer world instead would compare the kernel against something
# nobody baked. The viewer takes world.lplpak and ignores the other.
VIEWER_SCENE="${LPLPLUGIN_ROOT:-../LplPlugin}/assets/games/worldview.lplscene"

rm -f iso/boot/game.lplpak iso/boot/world.lplpak
if [ -n "$CARTRIDGE_BAKER" ] && [ -f "$CARTRIDGE_SCENE" ]; then
    "$CARTRIDGE_BAKER" "$CARTRIDGE_SCENE" iso/boot/game.lplpak
    echo "[iso] cartridge (parity gate): iso/boot/game.lplpak"
else
    echo "[iso] no cartridge baked (lpl-bake or $CARTRIDGE_SCENE missing) — kernel will use its built-in pack"
fi
# --ecc on the viewer cartridge and NOT on the parity one, deliberately.
#
# The viewer's world is the one that gets stored, shipped and read off a disc, so it
# is the one a bad sector can reach: it gets a transversal Reed-Solomon section and
# the ring-0 reader repairs it instead of falling back. The parity cartridge is the
# gate's own reference, compared byte for byte against a freshly baked oracle — adding
# bytes to it would only mean comparing a different image.
if [ -n "$CARTRIDGE_BAKER" ] && [ -f "$VIEWER_SCENE" ]; then
    "$CARTRIDGE_BAKER" --ecc "$VIEWER_SCENE" iso/boot/world.lplpak
    echo "[iso] cartridge (world viewer, parity attached): iso/boot/world.lplpak"
fi

# GRUB needs the module line only when a cartridge exists; an empty variable
# leaves a blank line in the menu entry, which grub.cfg tolerates.
CARTRIDGE_ENTRY=""
if [ -f iso/boot/game.lplpak ]; then
    CARTRIDGE_ENTRY="    module /boot/game.lplpak game.lplpak"
fi
if [ -f iso/boot/world.lplpak ]; then
    CARTRIDGE_ENTRY="${CARTRIDGE_ENTRY}
    module /boot/world.lplpak world.lplpak"
fi

if [ "$GRAPHICS_MODE" = "1" ]; then
    cat > iso/boot/grub/grub.cfg << EOF
set timeout=0
set default=0

# Graphics mode configuration
insmod all_video
insmod gfxterm

# Set graphics mode BEFORE menu appears
set gfxmode=1024x768x32,800x600x32,auto
terminal_output gfxterm

menuentry "lpl" {
    # Force graphics payload to kernel
    set gfxpayload=keep
    multiboot /boot/lpl.kernel ${LPL_BOOT_OPTIONS:-}
${SCREEN_MODE_ENTRY}
${CARTRIDGE_ENTRY}
    boot
}
EOF
    GRUB_MODULES="normal multiboot all_video gfxterm"
else
    cat > iso/boot/grub/grub.cfg << EOF
set timeout=0
set default=0

menuentry "lpl" {
    multiboot /boot/lpl.kernel ${LPL_BOOT_OPTIONS:-}
${CARTRIDGE_ENTRY}
    boot
}
EOF
    GRUB_MODULES="normal multiboot"
fi

# `normal` reads grub.cfg. The image holds no module file, so GRUB starts with these modules alone: for BIOS
# `multiboot` brings `normal` with it, for UEFI it does not, and a PC that starts by UEFI stopped at `grub rescue>`.
# grub-mkrescue makes the image start by each firmware GRUB is installed for: grub-pc-bin for BIOS,
# grub-efi-amd64-bin and mtools for UEFI.
grub-mkrescue -o lpl.iso iso --install-modules="" \
  --modules="$GRUB_MODULES" \
  --fonts="" --themes="" --locales=""
