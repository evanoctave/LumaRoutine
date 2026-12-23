/**
 * @file endpoint.h
 * @brief Split a "host[:port]" specification.
 */
#ifndef ENDPOINT_H
#define ENDPOINT_H

/**
 * Split "host" or "host:port" into its two parts, in place.
 *
 * No memory is allocated: when a port is present, the ':' in @p spec is overwritten with a
 * NUL so that @p spec itself becomes the host string. The caller therefore passes a buffer
 * it owns and may modify, and @p *host stays valid exactly as long as that buffer does.
 *
 * The host is a DNS name or a dotted IPv4 address (bracketed IPv6 literals are not
 * supported).
 *
 * @param spec          Writable, NUL-terminated specification. Modified as described.
 * @param host          Receives a pointer to the host name (inside @p spec).
 * @param port          Receives the port number.
 * @param default_port  Port to report when @p spec has none.
 * @return 0 on success; -1 when the host is empty or the port is not a decimal number in
 *         1..65535 (then @p *host and @p *port are not written).
 */
int endpoint_split(char *spec, const char **host, int *port, int default_port);

#endif /* ENDPOINT_H */
