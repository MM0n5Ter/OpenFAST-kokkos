// Direct ABI checks for one-based IDs, early sentinels and guarded buffers.
#include <array>
#include <climits>
#include <cstdio>

extern "C" void ofk_nodal_all_nodes(int, int*) noexcept;
extern "C" void ofk_nodal_check_nodes(int, const int*, int, int, int*, int*) noexcept;

int main() {
  constexpr int stop = -9999;
  constexpr std::array<int, 8> ids{INT_MIN, stop, -1, 0, 1, 3, 4, INT_MAX};
  std::array<int, 100003> output{};
  output.front() = output.back() = 9988;
  ofk_nodal_all_nodes(100001, output.data()+1);
  if (output.front()!=9988 || output.back()!=9988) return 1;
  for (int i=1; i<=100001; ++i)
    if (output[i]!=i) return 2;
  int probes = 0;
  for (int x : ids) for (int y : ids) for (int z : ids) for (int partial : {0,1}) {
    std::array<int,5> request{77,x,y,z,88};
    const auto saved = request;
    int used = -1, invalid = -1;
    ofk_nodal_check_nodes(3,request.data()+1,partial,stop,&used,&invalid);
    int length = 3;
    if (partial)
      for (int j=0; j<3; ++j)
        if (saved[j+1]==stop) { length=j; break; }
    bool error = false;
    for (int j=0; j<length; ++j)
      if (saved[j+1]<1 || saved[j+1]>3) { error=true; break; }
    if (request!=saved || used!=length || invalid!=static_cast<int>(error)) return 3;
    ++probes;
  }
  std::printf("PASS 100001 one-based IDs and %d prefix/range combinations\n",probes);
}
