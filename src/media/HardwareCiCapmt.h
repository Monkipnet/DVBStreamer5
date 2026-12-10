#pragma once
#include <cstdint>
#include <algorithm>
#include <cstddef>
#include <vector>
#include <string>
namespace dvbstreamer5::media::hardware_ci {
using Bytes=std::vector<std::uint8_t>;
inline std::uint32_t mpegCrc(const std::uint8_t* data,std::size_t n){
    std::uint32_t crc=0xffffffffU;
    for(std::size_t i=0;i<n;++i){
        crc^=std::uint32_t(data[i])<<24;
        for(int j=0;j<8;++j)crc=(crc<<1)^((crc&0x80000000U)?0x04c11db7U:0U);
    }
    return crc;
}
// Build EN 50221 CA_PMT APDU from a complete, CRC-valid current PMT section.
// No access keys, software descrambling, hardware I/O or session management.
// Initial only/add/update commands: list management 0x03/0x04/0x05.
// Command 0x01 = ok_descrambling (a request to an authorized physical CAM).
inline bool caPmt(const Bytes& pmt,std::uint8_t management,std::uint8_t command,
                  Bytes& apdu,std::string& error,const std::vector<std::uint16_t>* allowed=nullptr){
    apdu.clear();error="Invalid PMT";
    if(management<3||management>5||command<1||command>4)return false;
    if(pmt.size()<16||pmt.size()>1024||pmt[0]!=0x02||
       (pmt[1]&0xf0)!=0xb0||
       (std::size_t(pmt[1]&15)<<8|pmt[2])+3!=pmt.size()||
       !(pmt[5]&1)||pmt[6]!=0||pmt[7]!=0||
       (pmt[3]==0&&pmt[4]==0)||mpegCrc(pmt.data(),pmt.size())!=0)return false;
    const std::size_t end=pmt.size()-4;
    Bytes payload{management,pmt[3],pmt[4],pmt[5]};
    bool hasCA=false;
    auto descriptors=[&](std::size_t start,std::size_t length)->bool{
        if(start>end||length>end-start)return false;
        Bytes ca;
        for(std::size_t i=start;i<start+length;){
            if(start+length-i<2)return false;
            const auto n=std::size_t(pmt[i+1])+2;
            if(n>start+length-i)return false;
            if(pmt[i]==0x09){
                if(n<6)return false;
                const auto caid=static_cast<std::uint16_t>((pmt[i+2]<<8)|pmt[i+3]);
                if(!allowed||std::find(allowed->begin(),allowed->end(),caid)!=allowed->end()){
                    ca.insert(ca.end(),pmt.begin()+i,pmt.begin()+i+n);hasCA=true;
                }
            }
            i+=n;
        }
        // No command byte in an empty CA info loop.
        const auto n=ca.empty()?0:ca.size()+1;
        if(n>4095)return false;
        payload.push_back(static_cast<std::uint8_t>(0xf0|(n>>8)));
        payload.push_back(static_cast<std::uint8_t>(n));
        if(n){payload.push_back(command);payload.insert(payload.end(),ca.begin(),ca.end());}
        return true;
    };
    std::size_t n=(std::size_t(pmt[10]&15)<<8)|pmt[11];
    if(!descriptors(12,n))return false;
    for(std::size_t i=12+n;i<end;){
        if(end-i<5)return false;
        n=(std::size_t(pmt[i+3]&15)<<8)|pmt[i+4];
        payload.push_back(pmt[i]);payload.push_back(pmt[i+1]);payload.push_back(pmt[i+2]);
        if(!descriptors(i+5,n))return false;
        i+=5+n;
    }
    if(!hasCA){error="PMT contains no compatible CA descriptors";return false;}
    apdu={0x9f,0x80,0x32};
    n=payload.size();
    if(n<128)apdu.push_back(static_cast<std::uint8_t>(n));
    else if(n<256){apdu.push_back(0x81);apdu.push_back(static_cast<std::uint8_t>(n));}
    else{apdu.push_back(0x82);apdu.push_back(static_cast<std::uint8_t>(n>>8));apdu.push_back(static_cast<std::uint8_t>(n));}
    apdu.insert(apdu.end(),payload.begin(),payload.end());error.clear();return true;
}
} // namespace
