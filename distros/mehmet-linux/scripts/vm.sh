#!/usr/bin/env bash
# Manage the "mehmet-linux" virtual machine in libvirt / virt-manager.
#
#   scripts/vm.sh create   create the VM (ISO attached permanently) and start it
#   scripts/vm.sh open     open its screen in virt-manager
#   scripts/vm.sh delete   remove the VM (the ISO file is kept)
#
#   Lesson 4, a VM to INSTALL Mehmet Linux on, like a new PC:
#   scripts/vm.sh create-install   VM "mehmet-linux-install": an EMPTY hard
#                                  disk + the ISO. Boots the ISO (live);
#                                  type `install vda` in it.
#   scripts/vm.sh eject            remove the ISO after installing
#   scripts/vm.sh open-install / delete-install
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
INST_NAME=mehmet-linux-install
INST_HDD=$PWD/build/vm-hdd.img
INST_HDD_MB=512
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
create-install)
    [ -f "$ISO" ] || { echo "No ISO yet: run 'make iso' first"; exit 1; }
    if virsh dominfo "$INST_NAME" >/dev/null 2>&1; then
        echo "VM '$INST_NAME' already exists. Delete it first: scripts/vm.sh delete-install"
        exit 1
    fi
    rm -f "$INST_HDD"
    truncate -s ${INST_HDD_MB}M "$INST_HDD"       # a brand-new, empty disk
    # Boot order: the ISO first (like a USB stick), then the disk. After
    # `install`, the ISO's menu boots the installed disk by default; or
    # run `scripts/vm.sh eject` to take the ISO out. The disk is listed
    # first, so Linux calls it vda (the ISO is vdb).
    virt-install --connect "$CONN" \
        --name "$INST_NAME" \
        --memory 256 --vcpus 1 \
        --osinfo generic \
        --disk "path=$INST_HDD,device=disk,bus=virtio,format=raw,boot.order=2" \
        --disk "path=$ISO,device=disk,bus=virtio,format=raw,readonly=on,boot.order=1" \
        --import \
        --network none \
        --graphics spice \
        --noautoconsole
    echo "OK: VM '$INST_NAME' started: empty disk vda + ISO vdb. In it, type: install vda"
    ;;
eject)
    # take the ISO (second disk, vdb) out of the VM, for the next start
    virsh detach-disk "$INST_NAME" vdb --config
    echo "OK: ISO removed from '$INST_NAME'. Start it again: it boots from its own disk."
    ;;
open-install)
    virt-manager --connect "$CONN" --show-domain-console "$INST_NAME"
    ;;
delete-install)
    virsh destroy "$INST_NAME" >/dev/null 2>&1 || true
    virsh undefine "$INST_NAME"
    rm -f "$INST_HDD"
    echo "OK: VM '$INST_NAME' and its disk deleted (ISO kept)"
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
    sed -n '2,14p' "$0" | sed 's/^# \{0,1\}//'
    exit 1
    ;;
esac
