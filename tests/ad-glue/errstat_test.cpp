// Unit ad-glue: C side of errstat_test.f90. One ofk::Err (common/ofk_errstat.hpp) driven by Fortran.
#include <cstring>

#include "common/ofk_errstat.hpp"

namespace {
ofk::Err g(0);
}

extern "C" {
// ErrStat = stat; ErrMsg = msg (a Fortran variable of cap characters)
void ofk_et_init(int stat, const char* msg, int cap) {
  g = ofk::Err(static_cast<std::size_t>(cap));
  g.stat = stat;
  g.msg = ofk::rtrim(msg, static_cast<std::size_t>(cap));
}
// call SetErrStat(lclStat, lclMsg, ErrStat, ErrMsg, routine); lclMsg has lenLcl characters, routine is TRIMmed
void ofk_et_set(int lclStat, const char* lclMsg, int lenLcl, const char* routine, int lenR) {
  ofk::Err l(static_cast<std::size_t>(lenLcl));
  l.stat = lclStat;
  l.msg = ofk::rtrim(lclMsg, static_cast<std::size_t>(lenLcl));
  g.set(l, std::string(routine, static_cast<std::size_t>(lenR)).c_str());
}
void ofk_et_get(int* stat, char* msg, int cap) {
  *stat = g.stat;
  const std::size_t L = static_cast<std::size_t>(cap), n = g.msg.size() < L ? g.msg.size() : L;
  std::memcpy(msg, g.msg.data(), n);
  std::memset(msg + n, ' ', L - n);
}
}
