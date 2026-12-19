#include "universal_layout.h"
#include <algorithm>
#include <cstring>
#include <utility>

namespace singleapp {
namespace {
bool aligned(uint32_t n,uint32_t a) { return n % a == 0; }
bool ota(const Part& p) { return p.type==0 && p.subtype>=0x10 && p.subtype<=0x1f; }
bool fs(const Part& p) {
    return p.type==1 && (p.subtype==0x81 || p.subtype==0x82 || p.subtype==0x83 || (p.subtype==0x02 && p.label=="nvs"));
}
bool labelOk(const std::string& name) {
    return !name.empty() && name.size()<=15 && name.find('\0')==std::string::npos;
}
bool sameLabel(const std::vector<Part>& parts,const std::string& label) {
    return std::any_of(parts.begin(),parts.end(),[&](const Part& p){return p.label==label;});
}
bool valid(uint32_t flash,const std::vector<Part>& parts) {
    auto sorted=parts;
    std::sort(sorted.begin(),sorted.end(),[](const Part& a,const Part& b){return a.offset<b.offset;});
    uint32_t end=FirstPartition;
    std::vector<std::string> labels;
    for(const auto& p: sorted) {
        if (!labelOk(p.label) || p.size==0 || p.offset<end ||
            !aligned(p.offset,p.type==0?AppAlignment:Sector) ||
            !aligned(p.size,Sector) || p.offset>flash || p.size>flash-p.offset ||
            std::find(labels.begin(),labels.end(),p.label)!=labels.end()) return false;
        labels.push_back(p.label);
        end=p.offset+p.size;
    }
    return true;
}
uint32_t align(uint32_t n,uint32_t a) {return static_cast<uint32_t>((uint64_t(n)+a-1)/a*a);}
bool place(uint32_t flash,std::vector<Part>& parts,const Request& r,Part& created) {
    auto sorted=parts;
    sorted.push_back({"<end>",0xff,0xff,flash,0,0});
    std::sort(sorted.begin(),sorted.end(),[](const Part&a,const Part&b){return a.offset<b.offset;});
    uint32_t end=FirstPartition;
    const uint32_t alignment=r.type==0?AppAlignment:Sector;
    for(const auto& p:sorted) {
        const uint32_t start=align(end,alignment);
        if (start>=end && start<=p.offset && r.size<=p.offset-start) {
            created={r.label,r.type,r.subtype,start,r.size,r.flags};
            parts.push_back(created);
            return true;
        }
        end=std::max(end,p.offset+p.size);
    }
    return false;
}
}

bool buildPlan(uint32_t flash,const std::vector<Part>& current,
               const std::vector<std::string>& appOwnedData,
               const std::vector<Request>& incoming,Plan& result,std::string& error) {
    result={}; error.clear();
    auto fail=[&](const char* why){error=why;return false;};
    if(flash<FirstPartition || !valid(flash,current)) return fail("Invalid existing flash layout");
    Plan candidate;
    bool launcher=false, selector=false;
    const bool isolated=std::any_of(current.begin(),current.end(),[](const Part&p){return p.label=="lnvs" && p.type==1 && p.subtype==2 && p.offset==0x9000 && p.size==0x5000;});
    for(const auto& p:current) {
        if(p.type==0 && (p.subtype==0 || p.subtype==0x20)) launcher=true;
        if(p.type==1 && p.subtype==0 && p.label=="otadata" && p.size>=Sector*2) selector=true;
        const bool owned=std::find(appOwnedData.begin(),appOwnedData.end(),p.label)!=appOwnedData.end();
        // Only replace application OTA slots and positively identified app-owned filesystem data.
        // Unknown partitions, NVS, OTA selector, and coredump stay unchanged.
        if(ota(p) || (owned && fs(p))) candidate.released.push_back(p);
        else candidate.retained.push_back(p);
    }
    if(!launcher || !selector) return fail("Launcher or OTA selector missing");
    for(const auto& label:appOwnedData) {
        auto it=std::find_if(current.begin(),current.end(),[&](const Part&p){return p.label==label;});
        if(it==current.end() || !fs(*it) || (it->subtype==2 && !isolated)) return fail("Invalid data ownership");
    }
    unsigned apps=0;
    std::vector<std::string> labels;
    for(const auto& r:incoming) {
        if(!labelOk(r.label) || !r.size || !aligned(r.size,Sector) || r.payloadSize>r.size ||
           sameLabel(candidate.retained,r.label) ||
           std::find(labels.begin(),labels.end(),r.label)!=labels.end()) return fail("Invalid or conflicting request");
        if(r.flags!=0) return fail("Unsupported encrypted/flagged partition");
        if(r.type==1 && r.subtype==0x02 && (!isolated || r.size<3*Sector)) return fail("NVS partition too small");
        labels.push_back(r.label);
        if(r.type==0 && r.subtype==0x10) {
            ++apps;
            if(!r.payloadSize) return fail("Missing app payload");
        } else if(!(r.type==1 && (r.subtype==0x81 || r.subtype==0x82 || r.subtype==0x83 || (r.subtype==0x02 && r.label=="nvs")))) {
            return fail("Unsupported partition request");
        }
    }
    if(apps!=1) return fail("Exactly one executable OTA slot is required");
    // First try the executable first; if gaps prevent it, try largest request first.
    // On the Cardputer reference layout this is a contiguous pool. More complicated
    // fragmented layouts may need a future searching allocator; fail safely for now.
    for(unsigned attempt=0;attempt<2;++attempt) {
        auto requests=incoming;
        std::stable_sort(requests.begin(),requests.end(),[&](const Request&a,const Request&b){
            if(attempt==0 && a.type!=b.type) return a.type<b.type;
            return a.size>b.size;
        });
        auto parts=candidate.retained;
        auto planned=candidate;
        bool ok=true;
        for(const auto& r:requests) {
            Part p;
            if(!place(flash,parts,r,p)) {ok=false;break;}
            planned.allocated.push_back(p);
        }
        if(!ok || !valid(flash,parts)) continue;
        uint64_t used=FirstPartition;
        for(const auto& p:parts) used+=p.size;
        if(used>flash) continue;
        planned.unused=flash-static_cast<uint32_t>(used);
        result=std::move(planned);
        return true;
    }
    return fail("Insufficient contiguous flash for declared application and data");
}
}
