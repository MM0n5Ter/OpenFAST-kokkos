// The captured R4 deck alone cannot distinguish the two rounding locations.
#include <cmath>
#include <iostream>
#include <stdexcept>

extern "C" float ofk_output_blade_power_r4(const double*,const float*,float) noexcept;

int main() {
  const double dcm[9]={0.6,-0.8,0,0.8,0.6,0,0,0,1};
  const float moment[3]={1,2,0};
  const double dot=dcm[0]*moment[0]+dcm[3]*moment[1];
  const float expected=3.0f*static_cast<float>(dot);
  const float late=static_cast<float>(3.0*dot);
  const float actual=ofk_output_blade_power_r4(dcm,moment,3.0f);
  if (actual!=expected || std::nextafter(late,expected)!=expected || late==expected)
    throw std::runtime_error("incorrect ReKi rounding or ineffective negative control");
  std::cout<<std::hexfloat<<"expected "<<expected<<" actual "<<actual<<" delayed "<<late<<'\n';
}
