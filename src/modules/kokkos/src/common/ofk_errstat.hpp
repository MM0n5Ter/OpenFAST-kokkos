// NWTC's (ErrStat, ErrMsg) pair and SetErrStat (pin NWTC_Base.f90:92) for C++ glue: the same
// status and the same text as the Fortran routine gives, including the truncation to the length
// of the Fortran character variable. Checked against the Fortran by tests/ad-glue/errstat_test.
#ifndef OFK_ERRSTAT_HPP
#define OFK_ERRSTAT_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

namespace ofk {

// Fortran TRIM of a character variable of n characters.
inline std::string rtrim(const char* p, std::size_t n) {
  while (n > 0 && p[n - 1] == ' ') --n;
  return std::string(p, n);
}

// msg is the value of the Fortran variable without its trailing blanks; cap is its length.
struct Err {
  std::int32_t stat = 0;
  std::string msg;
  std::size_t cap;
  explicit Err(std::size_t cap_) : cap(cap_) {}
  void clear() {  // ErrStat = ErrID_None; ErrMsg = ""
    stat = 0;
    msg.clear();
  }
  // call SetErrStat(lcl%stat, lcl%msg, stat, msg, routine)
  void set(const Err& lcl, const char* routine, std::int32_t ErrID_None = 0) {
    if (lcl.stat == ErrID_None) return;
    if (stat != ErrID_None)
      msg = msg + '\n' + routine + ':' + lcl.msg;
    else
      msg = std::string(routine) + ':' + lcl.msg;
    if (msg.size() > cap) msg.resize(cap);
    msg = rtrim(msg.data(), msg.size());
    stat = std::max(stat, lcl.stat);
  }
};

}  // namespace ofk

#endif
