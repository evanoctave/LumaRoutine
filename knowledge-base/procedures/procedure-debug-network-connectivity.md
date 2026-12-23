---
id: kb-procedure-debug-network-connectivity
title: "Procedure: debug network connectivity"
type: procedure
domain: networking
tags: [procedure, networking, tcp, dns]
difficulty: 2
status: draft
prerequisites: []
next: []
verified: false
updated: 2026-12-23
aliases: [connection triage]
sources: [tb-6-14-network-troubleshooting, tb-6-11-tcp-ip-networking]
---

# Procedure: debug network connectivity

## When to use
One machine or device cannot reach another. Work from the bottom layer up; stop at the first failure.

## What you need
Shell on at least one end. Commands below are Linux; macOS uses `ifconfig`, `netstat -rn`, `arp -a`, `lsof -iTCP -sTCP:LISTEN`. Capture traffic only on networks you own or are authorised to test.

## Decision path
```mermaid
flowchart TD
  A["Cannot connect"] --> B{"Link up and has IP?"}
  B -->|no| C["Cable, Wi-Fi, DHCP"]
  B -->|yes| D{"Gateway answers?"}
  D -->|no| E["Subnet, VLAN, ARP"]
  D -->|yes| F{"Target reachable by IP?"}
  F -->|no| G["Routing, firewall"]
  F -->|yes| H{"Name resolves correctly?"}
  H -->|no| I["DNS"]
  H -->|yes| J{"Port open?"}
  J -->|no| K["Service, bind address, firewall"]
  J -->|yes| L["Application protocol, TLS"]
```

## Steps
1. **Link:** `ip -br link`, then `ip -br addr`. Healthy: interface `UP` with an address in the expected subnet. A `169.254.x.x` address means DHCP (Dynamic Host Configuration Protocol) failed.
2. **Route:** `ip route`, `ip route get <target>`. Healthy: a default route and the expected outgoing interface.
3. **Gateway:** `ping -c 3 <gateway>`, then `ip neigh`. Healthy: replies and a `REACHABLE` or `STALE` neighbour. `FAILED`: address resolution (ARP) is not answered.
4. **Target by address:** `ping`, then `traceroute` or `tracepath`. Ping may be filtered, so a failed ping alone proves little.
5. **Name:** `getent hosts name` (what programs see) and `dig name`. Healthy: the expected address. Check `/etc/hosts` and stale caches.
6. **Port:** `nc -vz host port`. "Connection refused" means the host answered and nothing listens (or a firewall rejects). A timeout means packets are dropped on the way or back.
7. **On the server:** `ss -ltnp` (`-lunp` for UDP). Healthy: listening on `0.0.0.0` or the right address, not only `127.0.0.1`. Check the firewall and container port mapping.
8. **Capture:** `sudo tcpdump -ni <if> host <peer> and port <port>` on both ends. SYN arrives, SYN-ACK leaves but the client never sees it: return path. No SYN arrives: the problem is before the server.
9. **Application:** `curl -v URL`, or `openssl s_client -connect host:443 -servername host` for TLS (Transport Layer Security).
10. **Embedded targets:** log the obtained IP, gateway and socket error numbers; test the same server from a laptop first.

## Common dead ends
- Rebooting everything, which destroys the evidence.
- Blaming DNS or the firewall without the matching test.

## Pitfalls
- Large transfers stall while pings work: suspect maximum transmission unit (MTU) along a tunnel. Test `ping -M do -s 1472 host` (1500-byte packet on Linux).
- Guest or client isolation on Wi-Fi blocks device-to-device traffic.

## Related
[[network-troubleshooting-tools]], [[osi-and-tcp-ip-models]], [[ip-addressing-and-subnetting]], [[arp]], [[dns]], [[dhcp]], [[tcp-handshake-and-teardown]], [[firewall-basics]]
