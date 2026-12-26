#include <string.h>
#include <unity.h>

#include "core/ipv4.h"

void setUp(void) {}
void tearDown(void) {}

static void four_parts_are_read_and_written_back(void) {
  uint32_t a = 0;
  char text[IPV4_TEXT_LEN];
  TEST_ASSERT_TRUE(ipv4Parse("192.168.1.40", &a));
  TEST_ASSERT_EQUAL_HEX32(0xC0A80128, a);
  ipv4Format(a, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("192.168.1.40", text);
  ipv4Format(0, text, sizeof(text));
  TEST_ASSERT_EQUAL_STRING("", text);
  TEST_ASSERT_TRUE(ipv4Parse("255.255.255.0", &a));
  ipv4Format(1, NULL, 0);
}

static void anything_else_is_refused(void) {
  const char *bad[] = {"",         "1.2.3",   "1.2.3.4.5", "256.1.1.1",
                       "1.2.3.a",  "1..3.4",  "1.2.3.4 ",  "0001.2.3.4",
                       " 1.2.3.4", "1.2.3.-4"};
  uint32_t a = 0;
  for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
    TEST_ASSERT_FALSE_MESSAGE(ipv4Parse(bad[i], &a), bad[i]);
  }
  TEST_ASSERT_FALSE(ipv4Parse(NULL, &a));
  TEST_ASSERT_FALSE(ipv4Parse("1.2.3.4", NULL));
}

static uint32_t at(const char *text) {
  uint32_t a = 0;
  TEST_ASSERT_TRUE(ipv4Parse(text, &a));
  return a;
}

static bool usable(const char *ip, const char *mask, const char *gw) {
  return ipv4SetUsable(at(ip), at(mask), at(gw));
}

static void only_a_host_with_a_gateway_beside_it_is_usable(void) {
  TEST_ASSERT_TRUE(usable("192.168.1.40", "255.255.255.0", "192.168.1.1"));
  TEST_ASSERT_TRUE(usable("10.1.2.3", "255.0.0.0", "10.0.0.1"));
  TEST_ASSERT_TRUE(usable("192.168.1.1", "255.255.255.252", "192.168.1.2"));
  TEST_ASSERT_FALSE(usable("192.168.1.40", "255.0.255.0", "192.168.1.1"));
  TEST_ASSERT_FALSE(usable("192.168.1.40", "0.0.0.0", "192.168.1.1"));
  TEST_ASSERT_FALSE(usable("10.1.2.3", "254.0.0.0", "10.0.0.1"));
  TEST_ASSERT_FALSE(usable("192.168.1.1", "255.255.255.254", "192.168.1.0"));
  TEST_ASSERT_FALSE(usable("192.168.1.0", "255.255.255.0", "192.168.1.1"));
  TEST_ASSERT_FALSE(usable("192.168.1.255", "255.255.255.0", "192.168.1.1"));
  TEST_ASSERT_FALSE(usable("192.168.1.40", "255.255.255.0", "192.168.2.1"));
  TEST_ASSERT_FALSE(usable("192.168.1.40", "255.255.255.0", "192.168.1.40"));
  TEST_ASSERT_FALSE(usable("192.168.1.40", "255.255.255.0", "192.168.1.0"));
  TEST_ASSERT_FALSE(usable("192.168.1.40", "255.255.255.0", "192.168.1.255"));
  TEST_ASSERT_FALSE(usable("127.0.0.5", "255.0.0.0", "127.0.0.1"));
  TEST_ASSERT_FALSE(usable("224.0.0.5", "255.255.255.0", "224.0.0.1"));
  TEST_ASSERT_FALSE(usable("0.1.2.3", "255.0.0.0", "0.0.0.1"));
}

static void a_dns_server_is_a_host_or_left_to_the_gateway(void) {
  TEST_ASSERT_TRUE(ipv4DnsUsable(0));
  TEST_ASSERT_TRUE(ipv4DnsUsable(at("1.1.1.1")));
  TEST_ASSERT_TRUE(ipv4DnsUsable(at("223.5.5.5")));
  TEST_ASSERT_FALSE(ipv4DnsUsable(at("0.1.2.3")));
  TEST_ASSERT_FALSE(ipv4DnsUsable(at("127.0.0.1")));
  TEST_ASSERT_FALSE(ipv4DnsUsable(at("224.0.0.1")));
  TEST_ASSERT_FALSE(ipv4DnsUsable(at("255.255.255.255")));
}

int main(void) {
  UNITY_BEGIN();
  RUN_TEST(four_parts_are_read_and_written_back);
  RUN_TEST(anything_else_is_refused);
  RUN_TEST(only_a_host_with_a_gateway_beside_it_is_usable);
  RUN_TEST(a_dns_server_is_a_host_or_left_to_the_gateway);
  return UNITY_END();
}
