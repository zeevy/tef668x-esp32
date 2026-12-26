/*
 * IPv4 addresses as typed by a person, for a radio given a fixed address.
 *
 * An address is held as a number with the first part highest, so 192.168.1.40
 * is 0xC0A80128. 0 means none.
 */

#ifndef CORE_IPV4_H
#define CORE_IPV4_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define IPV4_TEXT_LEN 16

/* False unless `text` is four numbers of 0 to 255 with points between. */
bool ipv4Parse(const char *text, uint32_t *out);

/* Writes "a.b.c.d", or "" for 0. */
void ipv4Format(uint32_t address, char *out, size_t cap);

/*
 * Whether a radio can use these together: a mask of ones then zeros leaving
 * room for at least two hosts, an address that is neither the subnet's own
 * nor its broadcast, and a gateway that is another host in the same subnet.
 */
bool ipv4SetUsable(uint32_t address, uint32_t mask, uint32_t gateway);

/* Whether a DNS server can be stored: a host's address, or 0 for the
 * gateway. */
bool ipv4DnsUsable(uint32_t address);

#ifdef __cplusplus
}
#endif

#endif
