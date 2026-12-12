/* Unit rotor-outputs, L0: capture of NWTC_IO's WrScr (linked with -Wl,--wrap=__nwtc_io_MOD_wrscr), so that L0
 * compares the cavitation messages of RotCavtCrit (text and order) between the pin and the port: an FNV-1a hash
 * and the byte count of every message since ro_cap_reset(). Echoed to the screen only with OFK_L0_ECHO set. */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

void __real___nwtc_io_MOD_wrscr(const char* s, size_t n);

static uint64_t g_hash = 1469598103934665603ULL;
static long long g_len = 0;

void __wrap___nwtc_io_MOD_wrscr(const char* s, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    g_hash ^= (unsigned char)s[i];
    g_hash *= 1099511628211ULL;
  }
  g_hash ^= 0xffu;
  g_hash *= 1099511628211ULL;
  g_len += (long long)n + 1;
  if (getenv("OFK_L0_ECHO")) __real___nwtc_io_MOD_wrscr(s, n);
}
void ro_cap_reset(void) {
  g_hash = 1469598103934665603ULL;
  g_len = 0;
}
long long ro_cap_hash(void) { return (long long)g_hash; }
long long ro_cap_len(void) { return g_len; }
