#pragma once
#include "PalmNativeProfiles.h"
#include "PalmTrueDoubleJump107Profiles.generated.h"
#include "PalmNative3732Profiles.generated.h"
#include "PalmNative3840Profiles.generated.h"
#include "CurrentPalmLayout.generated.h"
#include "PalmTdj110Openings.generated.h"
#include "native-trace/TracePolicy.h"
#include <algorithm>
#include <array>
#include <cstring>
namespace superjump::palm::binding {
using Reader=motiontrace::Reader;using Snapshot=motiontrace::Snapshot;using Slot=motiontrace::Slot;
enum class Reason{Snapshot,NoProfile,Slot,Metadata,Package,Record,Clip,Changed,Valid};
enum class RecordFailure { None, Index, Descriptor, Ownership, Header, Content };
struct ProbeDetail {
 Action candidate=Action::Unknown;
 native::Lane lane=native::Lane::Upper;
 RecordFailure record=RecordFailure::None;
 bool tdj_candidate=false;
 bool operator==(const ProbeDetail&) const = default;
};
struct Result{bool valid=false;Action action=Action::Unknown;Reason reason=Reason::Snapshot;uint32_t hash=0;ProbeDetail detail{};};
inline bool Span(uintptr_t at,size_t size){return size&&at>=0x10000&&at<0x800000000000ULL&&size<=0x800000000000ULL-at;}
inline bool Equals(const Reader&r,uintptr_t at,const uint8_t*expected,size_t size,bool* unreadable=nullptr){
 if(unreadable)*unreadable=true;
 if(!expected||!Span(at,size))return false;
 std::array<uint8_t,256>actual{};
 for(size_t i=0;i<size;){
  const auto n=(size-i)<actual.size()?size-i:actual.size();
  if(!r.Bytes(at+i,actual.data(),n))return false;
  if(memcmp(actual.data(),expected+i,n)){if(unreadable)*unreadable=false;return false;}
  i+=n;
 }
 if(unreadable)*unreadable=false;
 return true;
}
struct Ownership{uintptr_t package=0,metadata_array=0,records=0,strings=0,offsets=0;uint16_t metadata_count=0;uint32_t record_count=0,string_count=0;Slot slot{};std::array<uintptr_t,2>record{},header{},record_package{};std::array<uint32_t,2>string_offset{};bool operator==(const Ownership&)const=default;};
inline bool Probe(const Reader&r,const Slot&captured,const native::Profile&p,Ownership&out,Reason&reason,
                  bool currentLayout=false, RecordFailure* detail=nullptr){
 if(detail)*detail=RecordFailure::None;
 reason=Reason::Slot;if(!captured.present||!captured.effective||captured.suppressed||!motiontrace::ReadSlot(r,captured.pointer,out.slot)||out.slot!=captured)return false;
 const auto metadata=currentLayout?current_game::kActionMetadata:0x238;
 const auto metadataCount=currentLayout?current_game::kActionMetadataCount:0x2b0;
 const auto records=currentLayout?current_game::kActionRecords:0x248;
 const auto recordCount=currentLayout?current_game::kActionRecordCount:0x250;
 out.package=captured.second;
 reason=Reason::Package;
 if(!Span(out.package,metadataCount+sizeof(out.metadata_count))||
    !r.Get(out.package+metadata,out.metadata_array)||!r.Get(out.package+metadataCount,out.metadata_count)||
    p.index>=out.metadata_count||
    !Span(out.metadata_array,size_t(out.metadata_count)*288)||
    captured.metadata!=out.metadata_array+size_t(p.index)*288||
    !r.Get(out.package+records,out.records)||!r.Get(out.package+recordCount,out.record_count)||
    !Span(out.records,size_t(out.record_count)*8)||
    !r.Get(out.package+0x38,out.strings)||!r.Get(out.package+0x40,out.offsets)||
    !r.Get(out.package+0x48,out.string_count)||
    !Span(out.offsets,size_t(out.string_count)*4)||out.strings<0x10000)return false;
 // Age of Magic adds six casting states, 31 motion nodes and two clips to
 // basic_lower. Accept the complete shape only. Jump rows, TDJ/stock node
 // bytes, ownership and clip identity still have to match on both reads.
 const bool original=out.metadata_count==p.metadata_count&&out.record_count==p.record_count&&
                     out.string_count==p.animation_count;
 const bool castingLower=currentLayout&&p.lane==native::Lane::Lower&&p.action==Action::InitialJump&&
                         p.metadata_count==340&&p.record_count==658&&p.animation_count==400&&
                         out.metadata_count==346&&out.record_count==689&&out.string_count==402;
 const bool extendedFist=currentLayout&&p.lane==native::Lane::Upper&&p.action!=Action::InitialJump&&
                         out.metadata_count>=p.metadata_count&&out.record_count>=p.record_count&&
                         out.string_count>=p.animation_count;
 if(!original&&!castingLower&&!extendedFist)return false;
 reason=Reason::Metadata;if(!Equals(r,captured.metadata,p.metadata,288)||p.variants.empty()||p.variants.size()>2)return false;
 unsigned i=0;for(const auto&v:p.variants){
  reason=Reason::Record;
  if(detail)*detail=RecordFailure::Index;
  if(v.index>=out.record_count||!v.bytes||v.size<0xa8||v.size>65536)return false;
  if(detail)*detail=RecordFailure::Descriptor;
  if(!r.Get(out.records+size_t(v.index)*8,out.record[i])||!Span(out.record[i],0x40))return false;
  if(detail)*detail=RecordFailure::Ownership;
  if(!r.Get(out.record[i]+0x10,out.record_package[i])||out.record_package[i]!=out.package)return false;
  if(detail)*detail=RecordFailure::Header;
  if(!r.Get(out.record[i]+0x28,out.header[i]))return false;
  bool unreadable=false;
  if(!Equals(r,out.header[i],v.bytes,v.size,&unreadable)){
   if(detail&&!unreadable)*detail=RecordFailure::Content;
   return false;
  }
  if(detail)*detail=RecordFailure::None;
  reason=Reason::Clip;uint16_t clip=0;if(!r.Get(out.header[i]+0x9e,clip)||clip!=v.clip||clip>=out.string_count||!r.Get(out.offsets+size_t(clip)*4,out.string_offset[i])||out.string_offset[i]>0x1000000||!v.name||!v.name_size||v.name_size>512||!Span(out.strings,size_t(out.string_offset[i])+v.name_size)||!Equals(r,out.strings+out.string_offset[i],reinterpret_cast<const uint8_t*>(v.name),v.name_size))return false;++i;
 }
 Slot after{};reason=Reason::Changed;return motiontrace::ReadSlot(r,captured.pointer,after)&&after==captured;
}
// Read-only selector grouping for diagnostics, independent of slot eligibility.
inline bool KnownOpeningSelector(const Slot& slot, native::Lane lane, bool currentLayout) {
 if(!slot.present)return false;
 const auto match=[&](const auto& profiles) {
  return std::any_of(std::begin(profiles),std::end(profiles),[&](const native::Profile&p) {
   return p.lane==lane&&p.action==Action::InitialJump&&slot.skill_key==p.key&&slot.name_hash==p.hash;
  });
 };
 return currentLayout?match(native::verified_records::kProfiles):match(native::kProfiles);
}
inline Result Classify(const Reader&r,const Snapshot&s,bool currentLayout=false){
 Result result{};if(!s.valid||s.hero!=motiontrace::Hero::Kliff||s.hero_key!=1)return result;result.reason=Reason::NoProfile;
 const auto match=[&](const auto& profiles,bool tdj=false){
  for(const auto& p:profiles){
   const auto& slot=p.lane==native::Lane::Upper?s.upper:s.lower;
   if(!slot.present||!slot.effective||slot.suppressed||slot.skill_key!=p.key||slot.name_hash!=p.hash)continue;
   result.detail={p.action,p.lane,RecordFailure::None,tdj};
   Ownership first{},second{};
   if(!Probe(r,slot,p,first,result.reason,currentLayout,&result.detail.record)||
      !Probe(r,slot,p,second,result.reason,currentLayout,&result.detail.record))return false;
   if(first!=second){result.reason=Reason::Changed;return false;}
   result={true,p.action,Reason::Valid,p.hash,result.detail};return true;
  }
  return false;
 };
 if(currentLayout){
  if(match(native::verified_records::kProfiles))return result;
  if(result.reason==Reason::Record)match(native::tdj110::kProfiles,true);
  return result;
 }
 if(match(native::kProfiles))return result;
 // Only a stable record mismatch can select the exact replacement record.
 // An unreadable owner, altered metadata or a torn sample still refuses.
 if(result.reason==Reason::Record&&match(native::game_update::kProfiles))return result;
 if(result.reason==Reason::Record)match(native::kTrueDoubleJump107OpeningProfiles);
 return result;
}
}
