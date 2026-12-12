// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <chrono>
#include <cstdlib>
namespace openfast::aerodyn::setup {
inline bool profiling(){static const bool on=std::getenv("AD_JOB2_PROFILE")!=nullptr;return on;}
void profile_record(unsigned,double);
struct ProfileScope {
 unsigned id;std::chrono::steady_clock::time_point start;
 explicit ProfileScope(unsigned index):id(index){if(profiling())start=std::chrono::steady_clock::now();}
 ~ProfileScope(){if(profiling())profile_record(id,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());}
};
}
