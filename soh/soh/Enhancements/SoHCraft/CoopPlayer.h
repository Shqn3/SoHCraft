#pragma once
#include <nlohmann/json.hpp>
#include <cmath>
namespace sohcraft {
inline bool CoopInteger(const nlohmann::json& p,const char* field,long long low,long long high) {
    if(!p.contains(field)||!p[field].is_number_integer())return false;
    auto value=p[field].get<long long>();return value>=low&&value<=high;
}
inline bool CoopVector(const nlohmann::json& p,const char* field,bool rotation) {
    if(!p.contains(field)||!p[field].is_object())return false;
    for(auto axis:{"x","y","z"}) {
        if(rotation){if(!CoopInteger(p[field],axis,-32768,32767))return false;}
        else if(!p[field].contains(axis)||!p[field][axis].is_number()||!std::isfinite(p[field][axis].get<double>())
                ||std::abs(p[field][axis].get<double>())>1000000)return false;
    }
    return true;
}
inline bool ValidCoopPlayer(const nlohmann::json& p) {
    if(!CoopInteger(p,"clientId",1,0x7fffffff)||!CoopInteger(p,"sceneNum",0,123)
        ||!CoopInteger(p,"entranceIndex",0,0x614)||!CoopInteger(p,"linkAge",0,1)
        ||!CoopInteger(p,"sohcraftWorld",0,0xffffffffLL)||!p.contains("sohcraftSteve")||!p["sohcraftSteve"].is_boolean()
        ||!p.contains("posRot")||!CoopVector(p["posRot"],"pos",false)||!CoopVector(p["posRot"],"rot",true)
        ||!CoopVector(p,"prevTransl",true)||!CoopVector(p,"upperLimbRot",true)
        ||!p.contains("jointTable")||!p["jointTable"].is_array()||p["jointTable"].size()!=72)return false;
    for(const auto& joint:p["jointTable"])if(!joint.is_number_integer()||joint.get<long long>()<-32768||joint.get<long long>()>32767)return false;
    for(auto field:{"itemAction","heldItemAction"})if(!CoopInteger(p,field,-1,66))return false;
    for(auto field:{"stateFlags1","stateFlags2"})if(!CoopInteger(p,field,0,0xffffffffLL))return false;
    return CoopInteger(p,"movementFlags",0,255)&&CoopInteger(p,"currentBoots",0,5)
        &&CoopInteger(p,"currentShield",0,3)&&CoopInteger(p,"currentTunic",0,2)
        &&CoopInteger(p,"modelGroup",0,15)&&CoopInteger(p,"buttonItem0",0,255)
        &&CoopInteger(p,"invincibilityTimer",-128,127)&&CoopInteger(p,"unk_862",-32768,32767)
        &&CoopInteger(p,"actionVar1",-128,127)&&p.contains("unk_85C")&&p["unk_85C"].is_number()
        &&std::isfinite(p["unk_85C"].get<double>())&&std::abs(p["unk_85C"].get<double>())<1000000;
}
}
