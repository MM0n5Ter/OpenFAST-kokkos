/* Unit ad-setup-linear: -Wl,--wrap=__aerodyn_MOD_ad_init forwarder; dumps AD_Init's results after the call. */
#include <stddef.h>
typedef void* P;
void __real___aerodyn_MOD_ad_init(P,P,P,P,P,P,P,P,P,P,P,P,P,size_t);
void ofk_adsl_dump_(P,P,P,P,P,P,P,P,P,P,P,P,P,size_t);
void __wrap___aerodyn_MOD_ad_init(P a1,P a2,P a3,P a4,P a5,P a6,P a7,P a8,P a9,P a10,P a11,P a12,P a13,size_t n) {
  __real___aerodyn_MOD_ad_init(a1,a2,a3,a4,a5,a6,a7,a8,a9,a10,a11,a12,a13,n);
  ofk_adsl_dump_(a1,a2,a3,a4,a5,a6,a7,a8,a9,a10,a11,a12,a13,n);
}
