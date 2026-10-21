package dev.sohcraft.net;

import com.google.gson.JsonObject;
import java.util.*;

/** Representation belongs to the authenticated connection and expires with its live pose. */
public final class RemotePlayers {
    private record View(int world,boolean steve,long received) {}
    private final Map<UUID,View> views=new HashMap<>();
    public void clear(){views.clear();}
    public void accept(JsonObject packet,long now){
        if(!AnchorProtocol.validPlayer(packet)||!packet.has("sohcraftUuid"))return;
        try{UUID id=UUID.fromString(packet.get("sohcraftUuid").getAsString());
            if(views.size()<64||views.containsKey(id))views.put(id,new View((int)packet.get("sohcraftWorld").getAsLong(),packet.get("sohcraftSteve").getAsBoolean(),now));
        }catch(RuntimeException ignored){}
    }
    public boolean nativeLink(UUID id,int world,long now){
        var view=views.get(id);if(view==null)return false;
        if(now-view.received>3000){views.remove(id);return false;}
        return !view.steve&&view.world==world;
    }
}
