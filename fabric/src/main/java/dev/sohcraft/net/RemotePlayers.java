package dev.sohcraft.net;

import java.util.*;

/** Representation belongs to the authenticated connection and expires with its live view. */
public final class RemotePlayers {
    private static final long EXPIRY_MS=3000;
    private record View(String name,int world,boolean steve,long received) {}
    private final Map<UUID,View> views=new HashMap<>();
    public void clear(){views.clear();}
    public void accept(UUID id,String name,boolean steve,int world,long now){
        if(id==null||name==null||name.isEmpty())return;
        if(views.size()<64||views.containsKey(id))views.put(id,new View(name,world,steve,now));
    }
    /** True while this player plays as native Link in the given world; their ShipwrightOnline puppet shows them. */
    public boolean nativeLink(UUID id,int world,long now){
        var view=views.get(id);if(view==null)return false;
        if(now-view.received>EXPIRY_MS){views.remove(id);return false;}
        return !view.steve&&view.world==world;
    }
    /** Online nicknames of the players Minecraft currently draws as Steve. */
    public List<String> steveNames(long now){
        views.values().removeIf(view->now-view.received>EXPIRY_MS);
        var names=new ArrayList<String>();
        for(var view:views.values())if(view.steve)names.add(view.name);
        return names;
    }
}
