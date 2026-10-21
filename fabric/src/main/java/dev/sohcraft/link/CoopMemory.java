package dev.sohcraft.link;

import java.lang.foreign.MemorySegment;
import java.lang.invoke.VarHandle;
import java.nio.charset.StandardCharsets;
import java.util.List;
import static java.lang.foreign.ValueLayout.*;

/** Protocol 38 ShipwrightOnline session blocks (see CoopControl/CoopStatus/CoopPlayers in Protocol.h). Client thread only. */
public final class CoopMemory {
    private static final VarHandle INT=JAVA_INT.varHandle();
    public record Status(int state,int serverPort) {}
    public static void control(MemorySegment s,int role,int port,int epoch,String key,int mode){
        long p=Proto.OFF_COOP_CONTROL;int seq=(int)INT.get(s,p);
        INT.setRelease(s,p,seq+1);s.set(JAVA_INT,p+4,role);s.set(JAVA_INT,p+8,port);s.set(JAVA_INT,p+12,epoch);
        s.asSlice(p+16,40).fill((byte)0);
        byte[] bytes=key.getBytes(StandardCharsets.UTF_8);if(bytes.length>36)throw new IllegalArgumentException("Invalid co-op key");
        MemorySegment.copy(bytes,0,s,JAVA_BYTE,p+16,bytes.length);s.set(JAVA_INT,p+56,mode);INT.setRelease(s,p,seq+2);
    }
    /** SoH's state for this epoch; an older epoch still reads as waiting. */
    public static Status status(MemorySegment s,int epoch){
        long p=Proto.OFF_COOP_STATUS;
        for(int i=0;i<3;i++){int seq=(int)INT.getAcquire(s,p);if((seq&1)!=0)continue;
            int e=s.get(JAVA_INT,p+4),state=s.get(JAVA_INT,p+8),port=s.get(JAVA_INT,p+12);
            if((int)INT.getAcquire(s,p)==seq)return e==epoch?new Status(state,port):new Status(Proto.COOP_WAITING_FOR_SAVE,0);}
        return new Status(Proto.COOP_WAITING_FOR_SAVE,0);
    }
    public static void players(MemorySegment s,String self,List<String> steve){
        long p=Proto.OFF_COOP_PLAYERS;int seq=(int)INT.get(s,p);int count=Math.min(steve.size(),Proto.MAX_COOP_NAMES);
        INT.setRelease(s,p,seq+1);s.set(JAVA_INT,p+4,count);
        name(s,p+8,self);
        for(int i=0;i<Proto.MAX_COOP_NAMES;i++)name(s,p+40+(long)i*Proto.COOP_NAME_BYTES,i<count?steve.get(i):"");
        INT.setRelease(s,p,seq+2);
    }
    static byte[] nameBytes(String name){
        byte[] bytes=name.getBytes(StandardCharsets.UTF_8);
        return bytes.length<=Proto.COOP_NAME_BYTES?bytes:java.util.Arrays.copyOf(bytes,Proto.COOP_NAME_BYTES);
    }
    private static void name(MemorySegment s,long at,String name){
        s.asSlice(at,Proto.COOP_NAME_BYTES).fill((byte)0);
        byte[] bytes=nameBytes(name);MemorySegment.copy(bytes,0,s,JAVA_BYTE,at,bytes.length);
    }
}
