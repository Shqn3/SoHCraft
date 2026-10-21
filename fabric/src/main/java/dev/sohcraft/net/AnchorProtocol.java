package dev.sohcraft.net;

import com.google.gson.*;
import java.nio.charset.StandardCharsets;
import java.util.Set;

/** Anchor progress packets travel inside the existing authenticated Fabric connection. */
public final class AnchorProtocol {
    public static final int MAX_BYTES=262144;
    private static final Set<String> TYPES=Set.of("UPDATE_CLIENT_STATE","ALL_CLIENT_STATE","REQUEST_TEAM_STATE","UPDATE_TEAM_STATE",
        "SET_FLAG","UNSET_FLAG","GIVE_ITEM","UPDATE_DUNGEON_ITEMS","UPDATE_BEANS_COUNT","GAME_COMPLETE","SET_CHECK_STATUS","ENTRANCE_DISCOVERED","PLAYER_UPDATE");
    public static boolean validKey(String key){return key!=null&&key.matches("[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}");}
    public static JsonObject parse(String data){
        if(data==null||data.getBytes(StandardCharsets.UTF_8).length>MAX_BYTES)return null;
        try{var value=JsonParser.parseString(data);if(!value.isJsonObject())return null;
            var object=value.getAsJsonObject();var t=object.get("type");
            if(t==null||!t.isJsonPrimitive()||!t.getAsJsonPrimitive().isString()||!TYPES.contains(t.getAsString()))return null;
            return !t.getAsString().equals("PLAYER_UPDATE")||validPlayer(object)?object:null;
        }catch(RuntimeException ex){return null;}
    }
    public static JsonObject stamp(JsonObject input,String key,int clientId){
        var copy=input.deepCopy();copy.addProperty("clientId",clientId);copy.addProperty("sohcraftSession",key);
        copy.remove("targetClientId");copy.remove("targetTeamId");copy.remove("queue");return copy;
    }
    public static boolean nonceMatches(JsonObject packet,int nonce){
        try{return packet.has("sohcraftNonce")&&packet.get("sohcraftNonce").isJsonPrimitive()
            &&packet.get("sohcraftNonce").getAsJsonPrimitive().isNumber()&&packet.get("sohcraftNonce").getAsBigDecimal().longValueExact()==nonce;}
        catch(RuntimeException ex){return false;}
    }
    public static boolean compatible(JsonObject host,JsonObject guest){
        try{return validState(host)&&validState(guest)&&host.get("isSaveLoaded").getAsBoolean()&&guest.get("isSaveLoaded").getAsBoolean()
            &&host.get("seed").getAsLong()==guest.get("seed").getAsLong()
            &&host.get("sohcraftQuest").getAsInt()==guest.get("sohcraftQuest").getAsInt();}
        catch(RuntimeException ex){return false;}
    }
    public static boolean validState(JsonObject state){
        try{
            if(!integer(state,"seed",0,0xffffffffL)||!integer(state,"sohcraftQuest",0,2)
                ||!state.get("isSaveLoaded").getAsJsonPrimitive().isBoolean())return false;
            if(state.has("clientVersion")&&(!state.get("clientVersion").getAsJsonPrimitive().isString()||state.get("clientVersion").getAsString().length()>128))return false;
            for(String flag:new String[]{"online","isGameComplete"})if(state.has(flag)&&!state.get(flag).getAsJsonPrimitive().isBoolean())return false;
            for(String field:new String[]{"sceneNum","entranceIndex"})if(state.has(field)&&!integer(state,field,0,32767))return false;
            if(state.has("color")){var color=state.getAsJsonObject("color");for(String channel:new String[]{"r","g","b"})if(!integer(color,channel,0,255))return false;}
            return true;
        }catch(RuntimeException ex){return false;}
    }
    private static boolean integer(JsonObject object,String field,long low,long high){
        var primitive=object.get(field).getAsJsonPrimitive();if(!primitive.isNumber())return false;
        long value=primitive.getAsBigDecimal().longValueExact();return value>=low&&value<=high;
    }
    private static boolean vector(JsonObject object,String field,boolean rotation){
        var v=object.getAsJsonObject(field);
        for(String axis:new String[]{"x","y","z"}){
            if(rotation){if(!integer(v,axis,-32768,32767))return false;}
            else if(!number(v,axis,1000000))return false;
        }
        return true;
    }
    private static boolean number(JsonObject object,String field,double limit){
        var v=object.get(field).getAsJsonPrimitive();double n=v.getAsDouble();
        return v.isNumber()&&Double.isFinite(n)&&Math.abs(n)<=limit;
    }
    public static boolean validPlayer(JsonObject p){
        try{
            if(!integer(p,"clientId",1,Integer.MAX_VALUE)||!integer(p,"sceneNum",0,123)||!integer(p,"entranceIndex",0,0x614)
                ||!integer(p,"linkAge",0,1)||!integer(p,"sohcraftWorld",0,0xffffffffL)
                ||!p.get("sohcraftSteve").getAsJsonPrimitive().isBoolean()
                ||!vector(p.getAsJsonObject("posRot"),"pos",false)||!vector(p.getAsJsonObject("posRot"),"rot",true)
                ||!vector(p,"prevTransl",true)||!vector(p,"upperLimbRot",true))return false;
            var joints=p.getAsJsonArray("jointTable");if(joints.size()!=72)return false;
            for(var j:joints){var v=j.getAsJsonPrimitive();if(!v.isNumber())return false;long n=v.getAsBigDecimal().longValueExact();if(n<-32768||n>32767)return false;}
            for(String f:new String[]{"stateFlags1","stateFlags2"})if(!integer(p,f,0,0xffffffffL))return false;
            for(String f:new String[]{"itemAction","heldItemAction"})if(!integer(p,f,-1,66))return false;
            return integer(p,"movementFlags",0,255)&&integer(p,"currentBoots",0,5)&&integer(p,"currentShield",0,3)
                &&integer(p,"currentTunic",0,2)&&integer(p,"modelGroup",0,15)&&integer(p,"buttonItem0",0,255)
                &&integer(p,"invincibilityTimer",-128,127)&&integer(p,"unk_862",-32768,32767)
                &&integer(p,"actionVar1",-128,127)&&number(p,"unk_85C",999999);
        }catch(RuntimeException ex){return false;}
    }
}
