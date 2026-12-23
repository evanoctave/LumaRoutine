---
id: kb-network-troubleshooting-tools
title: "Network troubleshooting tools"
type: note
domain: networking
tags: [networking, debugging, linux]
difficulty: 2
status: draft
prerequisites: [kb-osi-and-tcp-ip-models]
next: [kb-procedure-debug-network-connectivity]
verified: false
updated: 2026-12-23
aliases: [network debugging commands]
sources: [tb-6-14-network-troubleshooting]
---

# Network troubleshooting tools

Network troubleshooting tools each observe one layer. Work from the bottom up (link, address, route, name, port, application) and stop at the first layer that fails, so that you do not debug [[tls-basics|TLS]] when the cable is unplugged.

## Layer by layer (Linux, with macOS equivalents)

| Question | Linux | macOS |
|---|---|---|
| Is the link up, what is my address? | `ip -br link`, `ip -br addr` | `ifconfig` |
| Which way do packets leave? | `ip route`, `ip route get 192.0.2.10` | `netstat -rn`, `route -n get 192.0.2.10` |
| Did [[arp|ARP]] resolve the neighbor? | `ip neigh` | `arp -a` |
| Is the host reachable? | `ping -c 4 host` | `ping -c 4 host` |
| Where does the path stop? | `traceroute host`, `mtr host` | `traceroute host` |
| Does the name resolve? | `dig name`, `getent hosts name` | `dig name`, `dscacheutil -q host -a name name` |
| Who is listening here? | `ss -tulnp` | `lsof -nP -iTCP -sTCP:LISTEN` |
| Is the remote TCP port open? | `nc -vz host 1883` | `nc -vz host 1883` |
| What does the application say? | `curl -v URL`, `openssl s_client -connect host:443` | same |
| How fast is the path? | `iperf3 -s` / `iperf3 -c host` | same |

Some tools need separate installation, and process names or captures usually need root.

## Packet capture

```sh
sudo tcpdump -i eth0 -nn 'host 192.0.2.10 and tcp port 1883'
sudo tcpdump -i eth0 -w capture.pcap 'udp port 53'    # open the file in Wireshark
```

`-nn` stops name lookups for addresses and ports. Capture filters (tcpdump syntax) differ from Wireshark display filters: `tcp port 1883` versus `tcp.port == 1883`.

## Reading a failed TCP connect

| Symptom | Usual meaning |
|---|---|
| Connection refused (RST returned) | Host reached; nothing listens on that port, or a firewall rejects |
| Timeout (SYN repeated, no answer) | Host down, wrong address, or a firewall drops silently |
| Network is unreachable | No route from this machine |
| Connects, then hangs | Application problem, or large packets lost (maximum transmission unit, MTU) |

## Pitfalls

- Treating a failed ping as "host down". [[icmp|ICMP]] echo is often filtered; test the real port.
- A server bound to `127.0.0.1` works locally and refuses every remote client. Check the address in `ss` output.
- Testing from the server itself, which bypasses the firewall and network you are trying to test ([[firewall-basics]]).
- `dig` queries DNS directly and ignores `/etc/hosts`; `getent` follows the system resolver.
- Capturing on the wrong interface, or expecting to see other hosts' traffic through a switch.
- Scanning or capturing on networks you are not authorized to test ([[authorized-testing-and-scope]]).

## Related

[[procedure-debug-network-connectivity]] · [[osi-and-tcp-ip-models]] · [[ip-addressing-and-subnetting]] · [[dns]] · [[icmp]] · [[tcp-handshake-and-teardown]] · [[sheet-linux-commands]] · [[moc-networking]]
