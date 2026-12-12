#pragma once
#include "media/HardwareCiSession.h"
#include <jsoncpp/json/json.h>
namespace dvbstreamer5::media::hardware_ci {
// Read-only evidence from a normal EN50221 profile. No authentication,
// additional resource negotiation, or alteration of content protection.
inline Json::Value auditCamProfile(const session::Info& info,bool ready,bool mmiEnabled){
    Json::Value v(Json::objectValue);
    v["profile_received"]=info.profileReceived;
    v["application_received"]=info.application.received;
    v["ca_info_received"]=info.caReceived;
    v["legacy_session_ready"]=ready;
    v["ci_plus_supported"]=false;
    v["ci_plus_authentication_implemented"]=false;
    v["ci_plus_module_identification"]="unverified";
    v["protected_content_path_verified"]=false;
    v["module_resources"]=Json::Value(Json::arrayValue);
    v["host_resources"]=Json::Value(Json::arrayValue);
    v["unimplemented_module_resources"]=Json::Value(Json::arrayValue);
    for(auto id:session::resources)v["host_resources"].append(Json::UInt(id));
    if(mmiEnabled)v["host_resources"].append(Json::UInt(session::MmiResource));
    if(info.profileReceived){
        auto ids=info.moduleResources;
        std::sort(ids.begin(),ids.end());ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
        for(auto id:ids){
            v["module_resources"].append(Json::UInt(id));
            if(std::find(session::resources.begin(),session::resources.end(),id)==session::resources.end()&&!(mmiEnabled&&id==session::MmiResource))
                v["unimplemented_module_resources"].append(Json::UInt(id));
        }
    }
    v["assessment"]=!info.profileReceived?"profile_not_observed":!ready?"legacy_session_not_ready":
        v["unimplemented_module_resources"].empty()?"legacy_session_ready":"legacy_session_ready_with_unimplemented_resources";
    v["caids"]=Json::Value(Json::arrayValue);
    if(info.caReceived)for(auto id:info.caids)v["caids"].append(Json::UInt(id));
    if(info.application.received){
        v["manufacturer_id"]=Json::UInt(info.application.manufacturer);
        v["manufacturer_code"]=Json::UInt(info.application.code);
        v["application_type"]=Json::UInt(info.application.type);
    }
    return v;
}
}
