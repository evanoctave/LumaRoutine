---
id: kb-systemd-units
title: "systemd units"
type: note
domain: linux
tags: [linux, systemd, service, journal]
difficulty: 2
status: draft
prerequisites: [kb-processes-and-threads]
next: [kb-cgroups-and-namespaces]
verified: false
updated: 2026-12-23
aliases: [service file, systemctl, journalctl]
sources: [tb-6-15-systemd-and-service-management]
---

# systemd units

**systemd** is the init system (process 1) and service manager on most Linux distributions. It is configured with **units**: text files describing services (`.service`), timers, sockets, mounts and targets (named groups). Each service runs in its own control group, so systemd can track and stop all its processes.

A minimal service, `/etc/systemd/system/sensor-logger.service`:

```ini
[Unit]
Description=Sensor logger
Wants=network-online.target
After=network-online.target

[Service]
ExecStart=/usr/local/bin/sensor-logger --config /etc/sensor-logger.conf
User=sensor
Restart=on-failure
RestartSec=2

[Install]
WantedBy=multi-user.target
```

| Directive | Meaning |
|---|---|
| `Wants=` / `Requires=` | pull another unit in (weak / strong) |
| `After=` / `Before=` | ordering only; does not pull anything in |
| `Type=simple` | default: considered started once the process is forked |
| `Type=exec` | started once the program has been executed |
| `Type=notify` | started when the program reports readiness (`sd_notify`) |
| `Type=oneshot` | runs to completion, for setup tasks |
| `WantedBy=` | what `enable` hooks the unit onto |

```bash
sudo systemctl daemon-reload              # after editing unit files
sudo systemctl enable --now sensor-logger # start now and at boot
systemctl status sensor-logger
journalctl -u sensor-logger -f            # follow its log
journalctl -b -p err                      # errors since this boot
sudo systemctl edit sensor-logger         # drop-in override
systemd-analyze verify /etc/systemd/system/sensor-logger.service
```

Output written to stdout and stderr goes to the journal. Stopping a service sends `SIGTERM`, then `SIGKILL` after a timeout.

## Pitfalls

- Using `Requires=` without `After=`: both units start in parallel.
- `enable` without `--now` does not start the service until the next boot.
- Writing shell syntax (pipes, redirections, `&&`) in `ExecStart=`; no shell is involved. Use a script or `/bin/sh -c`.
- A program that daemonises itself under `Type=simple`: systemd believes it exited. Run it in the foreground.
- Buffered stdout making log lines appear late; flush or set line buffering.
- Relying on your login environment or working directory; set `Environment=` and `WorkingDirectory=`.

## Related

- [[signals]]
- [[cgroups-and-namespaces]]
- [[linux-boot-process]]
- [[udev-rules]]
- [[permissions-and-capabilities]]
- [[watchdog-timers]]
