#pragma once
#include <string>

namespace singleapp {
// Match only official Cardputer ADV factory packages, without searching arbitrary
// files or other hardware targets. Preserve directory and exact release suffix.
inline std::string cardputerLittleFsPath(const std::string &path) {
    const auto slash=path.find_last_of('/');
    const auto start=slash==std::string::npos?0:slash+1;
    const auto name=path.substr(start);
    const std::string prefix="firmware-m5stack-cardputer-adv-";
    const std::string suffix=".factory.bin";
    if(name.size()<=prefix.size()+suffix.size() ||
       name.compare(0,prefix.size(),prefix)!=0 ||
       name.compare(name.size()-suffix.size(),suffix.size(),suffix)!=0)
        return {};
    return path.substr(0,start)+"littlefs-"+name.substr(9,name.size()-9-suffix.size())+".bin";
}
}
