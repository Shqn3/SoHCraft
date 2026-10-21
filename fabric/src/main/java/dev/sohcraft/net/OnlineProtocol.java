package dev.sohcraft.net;

import dev.sohcraft.link.Proto;

/** Rules shared by the host relay and each client for the ShipwrightOnline co-op session. */
public final class OnlineProtocol {
    /** Bytes per relayed stream message; matches OOTSteamLink's chunking. */
    public static final int MAX_CHUNK=16000;
    public static final int MAX_STREAMS_PER_PLAYER=8;
    public static final int OPEN=0, DATA=1, CLOSE=2;
    public static boolean validKey(String key){return key!=null&&key.matches("[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}");}
    public static boolean validMode(int mode){return mode==Proto.COOP_STORY||mode==Proto.COOP_MMO;}
    public static boolean validPort(int port){return port>=0&&port<65536;}
    public static boolean validStream(int id,int op,byte[] data){
        if(id<=0||data==null)return false;
        return switch(op){
            case OPEN,CLOSE->data.length==0;
            case DATA->data.length>0&&data.length<=MAX_CHUNK;
            default->false;
        };
    }
    /** "story" (the default) or "mmo"; anything else is rejected. */
    public static int parseMode(String text){
        if(text==null||text.isBlank()||text.equalsIgnoreCase("story"))return Proto.COOP_STORY;
        return text.equalsIgnoreCase("mmo")?Proto.COOP_MMO:0;
    }
    public static String describe(int mode){
        return mode==Proto.COOP_MMO?"MMO (own saves, shared live world)":"Story Co-op (shared progress and time travel)";
    }
}
