#!/usr/bin/env bash
# Manage the "mehmet-linux" virtual machine in libvirt / virt-manager.
#
#   scripts/vm.sh create   create the VM (ISO attached permanently) and start it
#   scripts/vm.sh open     open its screen in virt-manager
#   scripts/vm.sh delete   remove the VM (the ISO file is kept)
#   scripts/vm.sh create-disk / open-disk / delete-disk
#                          the same for "mehmet-linux-disk", a VM that boots
#                          from the INSTALLED disk build/mehmet-disk.img
#
# Why not the virt-manager "New VM" wizard? The wizard treats the ISO as an
# *installer* and removes it from the VM after the first boot, expecting the
# OS to be on a hard disk by then. Mehmet Linux runs from the image every
# time, so we create the VM in "import" mode with the image as a permanent,
# read-only virtio DISK. Our ISO is a hybrid image, so no CD drive needed.
set -euo pipefail
cd "$(dirname "$0")/.."

NAME=mehmet-linux
ISO=$PWD/build/mehmet-linux.iso
DISK_NAME=mehmet-linux-disk
HDD=$PWD/build/mehmet-disk.img
CONN=qemu:///system

# Newly added to the libvirt group but not logged in again yet? Re-run
# this script with the group active.
if ! id -nG | tr ' ' '\n' | grep -qx libvirt && getent group libvirt | grep -qw "$USER"; then
    exec sg libvirt -c "$(printf '%q ' "$0" "$@")"
fi

virsh() { command virsh -c "$CONN" "$@"; }

case "${1:-}" in
create)
    [ -f "$ISO" ] || { echo "No ISO yet: run 'make iso' first"; exit 1; }
    if virsh dominfo "$NAME" >/dev/null 2>&1; then
        echo "VM '$NAME' already exists. Delete it first: scripts/vm.sh delete"
        exit 1
    fi
    virt-install --connect "$CONN" \
        --name "$NAME" \
        --memory 256 --vcpus 1 \
        --osinfo generic \
        --disk "path=$ISO,device=disk,bus=virtio,format=raw,readonly=on" \
        --boot hd \
        --import \
        --network none \
        --graphics spice \
        --noautoconsole
    echo "OK: VM '$NAME' created and started. The image is attached as a disk."
    ;;
create-disk)
    [ -f "$HDD" ] || { echo "No disk yet: run 'make disk' first"; exit 1; }
    if virsh dominfo "$DISK_NAME" >/dev/null 2>&1; then
        echo "VM '$DISK_NAME' already exists. Delete it first: scripts/vm.sh delete-disk"
        exit 1
    fi
    # A normal, writable hard disk. No CD, no ISO: like an installed PC.
    virt-install --connect "$CONN" \
        --name "$DISK_NAME" \
        --memory 256 --vcpus 1 \
        --osinfo generic \
        --disk "path=$HDD,device=disk,bus=virtio,format=raw" \
        --boot hd \
        --import \
        --network none \
        --graphics spice \
        --noautoconsole
    echo "OK: VM '$DISK_NAME' created and started from the installed disk."
    ;;
open-disk)
    virt-manager --connect "$CONN" --show-domain-console "$DISK_NAME"
    ;;
delete-disk)
    virsh destroy "$DISK_NAME" >/dev/null 2>&1 || true
    virsh undefine "$DISK_NAME"
    echo "OK: VM '$DISK_NAME' deleted (disk image kept)"
    ;;
open)
    virt-manager --connect "$CONN" --show-domain-console "$NAME"
    ;;
delete)
    virsh destroy "$NAME" >/dev/null 2>&1 || true
    virsh undefine "$NAME"
    echo "OK: VM '$NAME' deleted (ISO kept)"
    ;;
*)
    sed -n '2,10p' "$0" | sed 's/^# \{0,1\}//'
    exit 1
    ;;
esac
