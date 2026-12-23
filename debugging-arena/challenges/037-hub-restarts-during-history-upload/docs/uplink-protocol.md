# Sensor uplink protocol

Transport: one TCP connection per sensor. The byte stream carries frames separated by the flag
byte `0x7E`. Between two flags, each body byte equal to `0x7E` or `0x7D` is sent as `0x7D`
followed by the byte XOR `0x20`. No other byte may follow `0x7D`. Two flags in a row are idle fill.

## Body (before stuffing)

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | type: 1 reading, 2 status, 3 history, 4 ping |
| 1 | 1 | sequence number, wraps |
| 2 | 2 | payload length `n`, big-endian, 0..65535 |
| 4 | n | payload |
| 4+n | 2 | CRC-16/CCITT-FALSE over bytes 0..3+n, big-endian |

A frame whose length field disagrees with the number of bytes received, or whose CRC is wrong, is
dropped. The connection stays usable.

## Payloads

| Type | Payload |
|---|---|
| reading | sensor id u16, temperature i16 (0.1 degC), humidity u16 (0.1 %), battery u16 (mV) |
| status | uptime u32 (s), firmware major u8, minor u8 |
| history | opaque stored measurements, 0..65535 bytes, forwarded to the archive |
| ping | empty |

All multi-byte fields are big-endian. A sensor may send history chunks of any legal length.
