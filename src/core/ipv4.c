#include "ipv4.h"

#include <stdio.h>

bool ipv4Parse(const char *text, uint32_t *out) {
  if (text == NULL || out == NULL) {
    return false;
  }
  uint32_t address = 0;
  for (int part = 0; part < 4; part++) {
    uint32_t value = 0;
    int digits = 0;
    while (*text >= '0' && *text <= '9' && digits < 3) {
      value = value * 10 + (uint32_t)(*text - '0');
      text++;
      digits++;
    }
    if (digits == 0 || value > 255 || *text != (part < 3 ? '.' : '\0')) {
      return false;
    }
    if (part < 3) {
      text++;
    }
    address = (address << 8) | value;
  }
  *out = address;
  return true;
}

void ipv4Format(uint32_t address, char *out, size_t cap) {
  if (out == NULL || cap == 0) {
    return;
  }
  if (address == 0) {
    out[0] = '\0';
    return;
  }
  snprintf(out, cap, "%u.%u.%u.%u", (unsigned)(address >> 24),
           (unsigned)((address >> 16) & 0xFF),
           (unsigned)((address >> 8) & 0xFF), (unsigned)(address & 0xFF));
}

bool ipv4DnsUsable(uint32_t address) {
  const uint32_t first = address >> 24;
  return address == 0 || (first != 0 && first != 127 && first < 224);
}

bool ipv4SetUsable(uint32_t address, uint32_t mask, uint32_t gateway) {
  const uint32_t hosts = ~mask;
  /* Ones then zeros leaves a host part one short of a power of two. A mask
   * shorter than eight bits is one the network library reads as something
   * else. */
  if ((mask >> 24) != 0xFF || (hosts & (hosts + 1U)) != 0 || hosts < 3) {
    return false;
  }
  const uint32_t first = address >> 24;
  /* 0, the loop back and everything from multicast up are no host's. */
  if (first == 0 || first == 127 || first >= 224) {
    return false;
  }
  if ((address & hosts) == 0 || (address & hosts) == hosts) {
    return false;
  }
  return gateway != address && (gateway & mask) == (address & mask) &&
         (gateway & hosts) != 0 && (gateway & hosts) != hosts;
}
