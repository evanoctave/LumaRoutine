# Test only inside a virtual machine

A module runs with full kernel privilege. A bad pointer can freeze the machine or damage its file
systems. Never `insmod` your work-in-progress on a computer whose data or uptime you care about.

## Set up

1. Create a VM (virt-manager, QEMU, Multipass, VirtualBox or UTM) running the distribution you
   target. Take a snapshot.
2. In the guest: `sudo apt-get install build-essential "linux-headers-$(uname -r)"`.
3. Copy the project into the guest and run `make` there, so headers and kernel match.

## Run

```sh
sudo ./scripts/vm-test.sh --i-am-in-a-disposable-vm
```

By hand:

```sh
sudo insmod {{project_slug}}.ko buffer_size=128
cat /sys/module/$(echo {{project_slug}} | tr - _)/parameters/buffer_size
echo hi | sudo tee /dev/{{project_slug}} >/dev/null
sudo cat /dev/{{project_slug}}
sudo dmesg | tail
sudo rmmod {{project_slug}}
```

## When it goes wrong

- Read the whole oops in `dmesg`; the first one matters. The `RIP`/`pc` line names the function.
- After an oops, restore the snapshot or reboot; the kernel state is no longer trustworthy.
- Capture output of a hang with a serial console (QEMU: `-serial mon:stdio`, `console=ttyS0`).
- For deeper checks, run a guest kernel built with KASAN, lockdep (`CONFIG_PROVE_LOCKING`) and
  kmemleak, and load and unload in a loop.
- With Secure Boot enabled an unsigned module is refused; in a test VM, turn Secure Boot off or
  sign the module (`Documentation/admin-guide/module-signing.rst`).
