#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dvbstreamer5::media::hardware_ci::transport {
using Bytes=std::vector<std::uint8_t>;
enum Tag : std::uint8_t { Status=0x80, Receive=0x81, Create=0x82, Created=0x83,
    Delete=0x84, Deleted=0x85, Request=0x86, New=0x87, Error=0x88,
    Last=0xa0, More=0xa1 };
inline constexpr std::size_t kFragment=1024, kMessage=65535, kFrame=4096;
struct Object {std::uint8_t tag=0;Bytes data;};
inline bool readLength(const Bytes& b,std::size_t& pos,std::size_t& n){
    if(pos>=b.size())return false;
    const auto x=b[pos++];
    if(x<128){n=x;return true;}
    const unsigned count=x&127;
    if(count==0||count>2||count>b.size()-pos)return false;
    n=0;
    for(unsigned i=0;i<count;++i)n=(n<<8)|b[pos++];
    return n>=128&&(count==1||n>=256);
}
inline void length(Bytes& out,std::size_t n){
    if(n<128)out.push_back(static_cast<std::uint8_t>(n));
    else if(n<256){out.push_back(0x81);out.push_back(static_cast<std::uint8_t>(n));}
    else{out.push_back(0x82);out.push_back(static_cast<std::uint8_t>(n>>8));out.push_back(static_cast<std::uint8_t>(n));}
}
// Linux CA link-level record: slot, transport connection ID, TPDU(s).
// TPDU BER length includes the transport connection ID inside the object.
inline Bytes encode(std::uint8_t slot,std::uint8_t tc,std::uint8_t tag,const Bytes& data={}){
    if(tc==0||data.size()>kFragment)return {};
    Bytes out{slot,tc,tag};length(out,data.size()+1);out.push_back(tc);
    out.insert(out.end(),data.begin(),data.end());return out;
}
inline bool decode(const Bytes& record,std::uint8_t slot,std::uint8_t tc,std::vector<Object>& out){
    out.clear();
    if(!tc||record.size()<5||record.size()>kFrame||record[0]!=slot||record[1]!=tc)return false;
    std::vector<Object> parsed;
    for(std::size_t pos=2;pos<record.size();){
        const auto tag=record[pos++];std::size_t n=0;
        if(!readLength(record,pos,n)||n<1||n>record.size()-pos||record[pos]!=tc)return false;
        if(parsed.size()>=4)return false;
        parsed.push_back({tag,Bytes(record.begin()+pos+1,record.begin()+pos+n)});
        pos+=n;
    }
    out=std::move(parsed);return true;
}
enum class State {Idle,Creating,Active,Deleting,Failed};
struct Result {Bytes write;Bytes message;bool messageReady=false;std::string error;};
class Connection {
public:
    explicit Connection(std::uint8_t slot,std::uint8_t tc=1):slot_(slot),tc_(tc){}
    State state()const{return state_;}
    bool pending()const{return waiting_;}
    bool canSend()const{return state_==State::Active&&!waiting_&&!available_&&incoming_.empty()&&outgoing_.empty();}
    Result start(std::uint64_t now){
        if(state_!=State::Idle||!tc_)return rejected("cannot create connection");
        state_=State::Creating;return request(Create,{},now);
    }
    Result close(std::uint64_t now){
        if(state_!=State::Active||waiting_||available_||!incoming_.empty()||!outgoing_.empty())return rejected("connection busy");
        state_=State::Deleting;return request(Delete,{},now);
    }
    Result send(const Bytes& pdu,std::uint64_t now){
        if(state_!=State::Active||waiting_||!incoming_.empty()||!outgoing_.empty()||available_)
            return rejected("connection busy");
        if(pdu.empty()||pdu.size()>kMessage)return rejected("invalid PDU length");
        outgoing_=pdu;offset_=0;return nextFragment(now);
    }
    Result tick(std::uint64_t now){
        if(waiting_){
            if(now>=sentAt_&&now-sentAt_>=5000)return fail("CAM reply timeout");
            return {};
        }
        if(state_!=State::Active)return {};
        if(available_)return request(Receive,{},now);
        if(!outgoing_.empty())return nextFragment(now);
        if(now>=lastAt_&&now-lastAt_>=100)return request(Last,{},now);
        return {};
    }
    // One record may contain a response followed by a status object.
    // Reject malformed records atomically before exposing a session payload.
    Result receive(const Bytes& frame,std::uint64_t now){
        if(!waiting_)return fail("unsolicited TPDU");
        if(now>=sentAt_&&now-sentAt_>=5000)return fail("CAM reply timeout");
        std::vector<Object> objects;
        if(!decode(frame,slot_,tc_,objects))return fail("malformed or foreign TPDU");
        if(objects.empty()||objects.size()>2||(objects.size()==2&&(objects[1].tag!=Status||objects[0].tag==Status)))
            return fail("unexpected TPDU sequence");
        const auto& o=objects[0];
        for(const auto& item:objects)if(item.tag==Status&&item.data.size()!=1)return fail("invalid status byte");
        waiting_=false;lastAt_=now;Result result;
        if(state_==State::Creating){
            if(o.tag!=Created||!o.data.empty())return fail("expected create reply");
            state_=State::Active;
        }else if(state_==State::Deleting){
            if(o.tag!=Deleted||!o.data.empty())return fail("expected delete reply");
            reset();return result;
        }else if(state_==State::Active){
            switch(o.tag){
                case Status:
                    if(lastTag_==Receive)return fail("receive returned no data");
                    break;
                case More:case Last:
                    if(lastTag_!=Receive)return fail("unexpected data");
                    if(o.data.size()>kMessage-incoming_.size())return fail("CAM message too large");
                    if(o.tag==More&&o.data.empty())return fail("empty continuation");
                    incoming_.insert(incoming_.end(),o.data.begin(),o.data.end());
                    if(o.tag==Last){result.message=std::move(incoming_);incoming_.clear();result.messageReady=!result.message.empty();}
                    break;
                case Delete:
                    if(!o.data.empty())return fail("invalid delete request");
                    reset();result.write=encode(slot_,tc_,Deleted);return result;
                case Request: // single-TC implementation; do not allocate extra connections
                    return fail("additional CAM transport connection unsupported");
                case Error:return fail("CAM transport error");
                default:return fail("unexpected TPDU tag");
            }
        }else return fail("invalid connection state");
        for(const auto& item:objects)if(item.tag==Status)available_=(item.data[0]&0x80)!=0;
        // Continue only after the prior request was acknowledged. A pending
        // CAM receive takes priority over the next outbound fragment.
        if(state_==State::Active){
            if(available_){auto r=request(Receive,{},now);result.write=std::move(r.write);}
            else if(!outgoing_.empty()){auto r=nextFragment(now);result.write=std::move(r.write);}
        }
        return result;
    }
    void reset(){state_=State::Idle;waiting_=false;available_=false;incoming_.clear();outgoing_.clear();offset_=0;}
private:
    std::uint8_t slot_,tc_,lastTag_=0;
    State state_=State::Idle;bool waiting_=false,available_=false;
    std::uint64_t sentAt_=0,lastAt_=0;Bytes incoming_,outgoing_;std::size_t offset_=0;
    Result rejected(const char* msg){Result r;r.error=msg;return r;}
    Result fail(const char* msg){reset();state_=State::Failed;return rejected(msg);}
    Result request(std::uint8_t tag,const Bytes& payload,std::uint64_t now){
        Result r;r.write=encode(slot_,tc_,tag,payload);
        if(r.write.empty())return fail("cannot encode TPDU");
        waiting_=true;sentAt_=now;lastAt_=now;lastTag_=tag;
        if(tag==Receive)available_=false;
        return r;
    }
    Result nextFragment(std::uint64_t now){
        const auto count=std::min(kFragment,outgoing_.size()-offset_);
        Bytes fragment(outgoing_.begin()+offset_,outgoing_.begin()+offset_+count);
        offset_+=count;const bool last=offset_==outgoing_.size();
        if(last){outgoing_.clear();offset_=0;}
        return request(last?Last:More,fragment,now);
    }
};
} // namespace
