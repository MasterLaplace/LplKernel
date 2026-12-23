#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOT'
Usage: tools/boot-usb-stick.sh <image>...

Boots each release image under QEMU as a PC does from a USB stick it was written to, once by BIOS
and once by UEFI, beside a SATA disk and an NVMe disk full of random bytes. An image passes when
its engine starts, still runs 5 seconds later, holds no shell, and left both disks byte for byte as
they were.

  BOOT_TIMEOUT  seconds an image has to start its engine (default: 120)
  OVMF          directory of the UEFI firmware OVMF_CODE_4M.fd and OVMF_VARS_4M.fd
                (default: /usr/share/OVMF, where Debian's and Ubuntu's ovmf package puts them)

Exit status: 0 when every image passes by both firmwares, 1 when one does not, 2 on a usage error.
EOT
}

readonly SMALLEST_STICK=64M DISK_SIZE=16M
readonly ENGINE_STARTED='Engine: authoritative tick is' NO_SHELL='[LPLTLM] console present=0 '
readonly BOOT_TIMEOUT="${BOOT_TIMEOUT:-120}" OVMF="${OVMF:-/usr/share/OVMF}"

case "${1:-}" in
    -h | --help) usage; exit 0 ;;
    '' | -*) usage >&2; exit 2 ;;
esac
for image in "$@"; do
    [ -f "$image" ] || { echo "$image: no such file" >&2; exit 2; }
done
for firmware in "$OVMF/OVMF_CODE_4M.fd" "$OVMF/OVMF_VARS_4M.fd"; do
    [ -f "$firmware" ] || { echo "$firmware: no such file, install ovmf or set OVMF" >&2; exit 2; }
done

work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
head -c "$DISK_SIZE" /dev/urandom > "$work/disk"

# boot <image> <BIOS|UEFI> <directory>: one boot, whose verdict is the exit status and one line.
boot() {
    local image="$1" firmware="$2" run="$3" uefi=() emulator started=0 verdict=""
    mkdir "$run"
    cp "$image" "$run/stick"
    truncate -s ">$SMALLEST_STICK" "$run/stick"
    cp "$work/disk" "$run/sata"
    cp "$work/disk" "$run/nvme"
    : > "$run/serial.log"
    if [ "$firmware" = UEFI ]; then
        cp "$OVMF/OVMF_VARS_4M.fd" "$run/variables"
        uefi=(-drive "if=pflash,format=raw,unit=0,readonly=on,file=$OVMF/OVMF_CODE_4M.fd"
            -drive "if=pflash,format=raw,unit=1,file=$run/variables")
    fi

    qemu-system-x86_64 -machine q35 "${uefi[@]}" -m 512M -smp 2 -vga std -display none -no-reboot -nic none \
        -serial "file:$run/serial.log" -device qemu-xhci \
        -drive "if=none,id=stick,format=raw,file=$run/stick" -device usb-storage,drive=stick,bootindex=0 \
        -drive "if=none,id=sata,format=raw,file=$run/sata" -device ide-hd,drive=sata \
        -drive "if=none,id=nvme,format=raw,file=$run/nvme" -device nvme,drive=nvme,serial=lpl \
        > "$run/qemu.log" 2>&1 &
    emulator=$!
    local start=$SECONDS
    while kill -0 "$emulator" 2> /dev/null && [ $((SECONDS - start)) -lt "$BOOT_TIMEOUT" ]; do
        if grep -aq "$ENGINE_STARTED" "$run/serial.log"; then
            started=1
            break
        fi
        sleep 0.5
    done
    local waited=$((SECONDS - start))
    if [ "$started" -eq 1 ]; then sleep 5; else verdict="its engine did not start in $waited s"; fi
    if ! kill "$emulator" 2> /dev/null; then verdict="${verdict:-QEMU stopped after the engine started}"; fi
    wait "$emulator" 2> /dev/null || true

    if grep -aq 'KERNEL PANIC' "$run/serial.log"; then verdict="the kernel panicked"; fi
    if [ -z "$verdict" ] && ! grep -aqF "$NO_SHELL" "$run/serial.log"; then
        verdict="it does not report that it holds no shell, build it with KERNEL_CONSOLE=0"
    fi
    for disk in sata nvme; do
        cmp -s "$work/disk" "$run/$disk" || verdict="${verdict:+$verdict, and }its run changed the $disk disk"
    done
    if [ -n "$verdict" ]; then
        echo "not ok - $image by $firmware: $verdict"
        tail -n 15 "$run/qemu.log" "$run/serial.log" | sed -E 's/\x1b\[[0-9;=?]*[a-zA-Z]//g; s/^/    /'
        echo
        return 1
    fi
    echo "ok - $image by $firmware: its engine started in $waited s, both disks unchanged"
}

boots=()
number=0
for image in "$@"; do
    for firmware in BIOS UEFI; do
        number=$((number + 1))
        boot "$image" "$firmware" "$work/$number" > "$work/$number.verdict" 2>&1 &
        boots+=("$!:$number")
    done
done
failed=0
for entry in "${boots[@]}"; do
    wait "${entry%%:*}" || failed=1
    cat "$work/${entry##*:}.verdict"
done
exit "$failed"
