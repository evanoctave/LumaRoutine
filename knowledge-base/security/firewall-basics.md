---
id: kb-firewall-basics
title: "Firewall basics"
type: note
domain: security
tags: [security, networking, linux, firewall]
difficulty: 2
status: draft
prerequisites: [kb-tcp, kb-udp]
next: [kb-linux-hardening-checklist]
verified: false
updated: 2026-12-23
aliases: [nftables, ufw, packet filter]
sources: [tb-6-18-security-fundamentals, tb-6-11-tcp-ip-networking]
---

# Firewall basics

A host firewall filters packets by rules on interface, address, protocol, port and connection state. The sound default is **deny inbound, allow outbound, then open only what you serve**. It limits exposure; it does not fix a vulnerable service you have opened.

On Linux the kernel filter is netfilter; `nft` (nftables) configures it, and `ufw` (Uncomplicated Firewall) is a front end on Ubuntu.

```sh
sudo ufw default deny incoming
sudo ufw default allow outgoing
sudo ufw allow 22/tcp        # BEFORE enable, or you lock yourself out
sudo ufw enable
sudo ufw status verbose
```

The same policy as an nftables ruleset:

```text
table inet filter {
    chain input {
        type filter hook input priority 0; policy drop;
        ct state established,related accept
        ct state invalid drop
        iif "lo" accept
        meta l4proto { icmp, ipv6-icmp } accept
        tcp dport 22 accept
    }
    chain forward {
        type filter hook forward priority 0; policy drop;
    }
}
```

Check a file with `sudo nft -c -f file`. The `forward` drop will break routing and container networking on a host that needs them.

Verify from **another machine** (for example `nc -vz host port`), and compare with what is listening: `sudo ss -tulpn`. A timeout usually means dropped; "connection refused" means the packet arrived and nothing listens (or a reject rule).

## Pitfalls

- Ports published by Docker (`-p 8080:80`) are handled by Docker's own rules and can bypass ufw. Bind to `127.0.0.1:8080:80` when only local access is wanted.
- Filtering IPv4 and forgetting IPv6 (the `inet` family covers both).
- Blocking all ICMPv6, which breaks IPv6 neighbour discovery.
- Rules that vanish on reboot because they were never saved.
- Assuming the home router's network address translation is a firewall policy for every path ([[nat]]).

## Related

- [[ssh-hardening]]
- [[linux-hardening-checklist]]
- [[tcp]]
- [[nat]]
- [[procedure-debug-network-connectivity]]
