#!/usr/bin/env bash
# Load the module, run the userspace checks, unload. For a DISPOSABLE VIRTUAL MACHINE only:
# a bug in a kernel module can hang the machine or corrupt its disks.
set -euo pipefail
cd "$(dirname "$0")/.."

name={{project_slug}}

if [[ ${1:-} != --i-am-in-a-disposable-vm ]]; then
    echo "usage: sudo $0 --i-am-in-a-disposable-vm" >&2
    exit 2
fi
# A safety net, not proof: a cloud server is also a VM. Know which machine you are on.
virt=$(systemd-detect-virt --vm || true)
if [[ -z $virt || $virt == none ]]; then
    echo "refusing: no virtual machine detected" >&2
    exit 1
fi
if [[ $EUID -ne 0 ]]; then
    echo "refusing: insmod needs root" >&2
    exit 1
fi
if [[ ! -f $name.ko || ! -x build/$name-test ]]; then
    echo "run 'make' first" >&2
    exit 1
fi

insmod "$name.ko" buffer_size=64
trap 'rmmod "$name"; dmesg | tail -n 20' EXIT
# udev creates the node asynchronously.
for _ in {1..50}; do
    [[ -c /dev/$name ]] && break
    sleep 0.1
done
"build/$name-test" "/dev/$name"
