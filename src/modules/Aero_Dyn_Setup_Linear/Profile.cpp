// SPDX-License-Identifier: Apache-2.0
#include "Profile.hpp"
#include <array>
#include <cstdint>
#include <fstream>
#include <iomanip>
namespace openfast::aerodyn::setup {
namespace {struct Entry{std::uint64_t calls=0;double seconds=0;};std::array<Entry,6> entries;
const char* names[]={"descriptor_capture","descriptor_publish","binary_arithmetic","intrinsic_arithmetic","scalar_capture","array_capture"};}
void profile_record(unsigned id,double seconds){
 static bool registered=[](){std::atexit([](){const char* path=std::getenv("AD_JOB2_PROFILE");if(!path)return;
 std::ofstream out(path);out<<std::setprecision(17)<<"{\n";for(unsigned i=0;i<entries.size();++i)out<<"  \""<<names[i]<<"\": {\"calls\": "<<entries[i].calls<<", \"seconds\": "<<entries[i].seconds<<'}'<<(i+1==entries.size()?"\n":",\n");out<<"}\n";});return true;}();
 (void)registered;++entries.at(id).calls;entries[id].seconds+=seconds;
}
}
