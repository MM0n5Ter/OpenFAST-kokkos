// SPDX-License-Identifier: Apache-2.0
#ifndef OPENFAST_AA_ARCHIVE_HPP
#define OPENFAST_AA_ARCHIVE_HPP
#include <AeroAcousticsTypes.hpp>
#include <fstream>
namespace openfast::aeroacoustics {
struct ArchiveWriter {
 std::vector<uint8_t> bytes;
 template<class T> void value(const T& x) {
  if constexpr(std::is_arithmetic_v<T>) {
   static_assert(sizeof(T)==4||sizeof(T)==8||sizeof(T)==1);
   using Bits=std::conditional_t<sizeof(T)==8,uint64_t,std::conditional_t<sizeof(T)==4,uint32_t,uint8_t>>;Bits bits=0;
   std::memcpy(&bits,&x,sizeof(T));for(size_t i=0;i<sizeof(T);++i)bytes.push_back(uint8_t(bits>>(8*i)));
  }else x.visit([this](const char*,const auto& field){value(field);});
 }
 template<size_t N> void value(const FixedString<N>& x) {bytes.insert(bytes.end(),x.bytes.begin(),x.bytes.end());}
 template<class T,size_t R> void value(const FortranArray<T,R>& x) {
  value(uint8_t(x.allocated));for(auto n:x.shape)value(n);for(auto n:x.lower)value(n);
  if(x.allocated)for(const auto& item:x.values)value(item);
 }
};
struct ArchiveReader {
 const std::vector<uint8_t>& bytes;size_t position=0;
 void require(size_t n) {if(position>bytes.size()||n>bytes.size()-position)throw std::runtime_error("Truncated checkpoint");}
 template<class T> void value(T& x) {
  if constexpr(std::is_arithmetic_v<T>) {
   using Bits=std::conditional_t<sizeof(T)==8,uint64_t,std::conditional_t<sizeof(T)==4,uint32_t,uint8_t>>;
   require(sizeof(T));Bits bits=0;for(size_t i=0;i<sizeof(T);++i)bits|=Bits(uint64_t(bytes[position++])<<(8*i));
   std::memcpy(&x,&bits,sizeof(T));
  }else x.visit([this](const char*,auto& field){value(field);});
 }
 template<size_t N> void value(FixedString<N>& x) {require(N);std::copy_n(bytes.data()+position,N,x.bytes.data());position+=N;}
 template<class T,size_t R> void value(FortranArray<T,R>& x) {
  uint8_t allocated;value(allocated);if(allocated>1)throw std::runtime_error("Invalid checkpoint allocation flag");
  std::array<int64_t,R> shape,lower;for(auto& n:shape)value(n);for(auto& n:lower)value(n);
  size_t count=1;for(auto n:shape) {
   if(n<0||size_t(n)>100000000/std::max(size_t(1),count))throw std::runtime_error("Invalid checkpoint extent");count*=size_t(n);
  }
  if(!allocated) {x.reset();return;}
  // Primitive/string arrays are bounded by remaining input before allocation.
  if constexpr(std::is_arithmetic_v<T>)require(count*sizeof(T));
  x.allocate(shape,lower);for(auto& item:x.values)value(item);
 }
};
inline uint64_t archive_checksum(const std::vector<uint8_t>& bytes) {
 uint64_t hash=1469598103934665603ULL;for(auto b:bytes){hash^=b;hash*=1099511628211ULL;}return hash;
}
template<class T> std::vector<uint8_t> pack(const T& source) {ArchiveWriter out;out.value(source);return out.bytes;}
template<class T> void unpack(const std::vector<uint8_t>& bytes,T& destination) {
 T candidate;ArchiveReader in{bytes};in.value(candidate);
 if(in.position!=bytes.size())throw std::runtime_error("Unexpected checkpoint payload");destination=std::move(candidate);
}
template<class T> void save_checkpoint(const std::string& path,const T& state) {
 auto bytes=pack(state);ArchiveWriter header;header.value(uint64_t(0x31414153544b464fULL));
 header.value(AA_REGISTRY_FINGERPRINT);
 header.value(uint64_t(bytes.size()));header.value(archive_checksum(bytes));
 std::ofstream stream(path,std::ios::binary|std::ios::trunc);if(!stream)throw std::runtime_error("Cannot create checkpoint");
 stream.write(reinterpret_cast<const char*>(header.bytes.data()),std::streamsize(header.bytes.size()));
 stream.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
 if(!stream)throw std::runtime_error("Checkpoint write failed");
}
template<class T> void load_checkpoint(const std::string& path,T& state) {
 std::ifstream stream(path,std::ios::binary);if(!stream)throw std::runtime_error("Cannot open checkpoint");
 std::vector<uint8_t> all((std::istreambuf_iterator<char>(stream)),{});ArchiveReader reader{all};uint64_t magic,schema,size,checksum;
 reader.value(magic);reader.value(schema);reader.value(size);reader.value(checksum);
 if(magic!=0x31414153544b464fULL||schema!=AA_REGISTRY_FINGERPRINT||size!=all.size()-reader.position)throw std::runtime_error("Checkpoint schema/length mismatch");
 std::vector<uint8_t> body(all.begin()+reader.position,all.end());
 if(archive_checksum(body)!=checksum)throw std::runtime_error("Checkpoint checksum mismatch");unpack(body,state);
}
} // namespace openfast::aeroacoustics
#endif
