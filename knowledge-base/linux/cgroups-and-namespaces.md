---
id: kb-cgroups-and-namespaces
title: "cgroups and namespaces"
type: note
domain: linux
tags: [linux, containers, cgroups, namespaces]
difficulty: 3
status: draft
prerequisites: [kb-processes-and-threads]
next: [kb-linux-scheduling]
verified: false
updated: 2026-12-23
aliases: [control groups, containers]
sources: [tb-6-16-docker-and-containers]
---

# cgroups and namespaces

These two kernel features are what containers are built from. A **namespace** limits what a process can **see**: it gets its own view of a global resource. A **control group** (cgroup) limits and accounts for what a group of processes can **use**. A container shares the host kernel; it is not a virtual machine.

| Namespace | Isolates |
|---|---|
| mount (`mnt`) | mount points, hence the visible filesystem tree |
| `pid` | process IDs; the first process inside is PID 1 |
| `net` | interfaces, addresses, routes, ports, firewall rules |
| `uts` | hostname and domain name |
| `ipc` | System V IPC and POSIX message queues |
| `user` | user and group IDs; root inside can be unprivileged outside |
| `cgroup` | view of the cgroup hierarchy |
| `time` | monotonic and boot-time clock offsets |

cgroup version 2 is a single tree under `/sys/fs/cgroup`; each directory is a group:

| File | Effect |
|---|---|
| `cgroup.procs` | member PIDs; write a PID to move it in |
| `memory.max` | hard memory limit; exceeding it can invoke the out-of-memory killer in the group |
| `cpu.max` | `quota period` in microseconds; `50000 100000` is half of one CPU |
| `pids.max` | maximum number of tasks |

```bash
ls -l /proc/$$/ns                     # namespaces of this shell
cat /proc/$$/cgroup                   # its cgroup
sudo unshare --fork --pid --mount-proc ps ax   # new PID namespace
sudo systemd-run --scope -p MemoryMax=200M -p CPUQuota=50% ./job
docker run --rm --memory=200m --cpus=0.5 ubuntu true
systemd-cgtop                         # usage per group
```

Where possible let systemd or the container engine manage groups; do not edit their directories by hand.

## Pitfalls

- Treating a container as a security boundary by default. A process running as root without a user namespace is root against the shared kernel.
- Running `--privileged` or mounting the container engine's socket inside a container, which gives control of the host.
- A program sizing thread pools or caches from the host's CPU count and memory while its cgroup allows far less.
- PID 1 in a container that neither forwards `SIGTERM` nor reaps children.
- Blaming random kills on bugs without checking `memory.events` or the kernel log for out-of-memory kills.

## Related

- [[systemd-units]]
- [[linux-scheduling]]
- [[permissions-and-capabilities]]
- [[kernel-vs-user-space]]
- [[processes-and-threads]]
