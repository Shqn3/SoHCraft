package dev.sohcraft.link;

import java.lang.foreign.MemorySegment;
import java.lang.invoke.VarHandle;
import java.nio.charset.StandardCharsets;
import static java.lang.foreign.ValueLayout.*;

/** Protocol 25 append-only control and two bounded SPSC rings. Client thread only. */
public final class AnchorMemory {
    private static final VarHandle INT=JAVA_INT.varHandle(),LONG=JAVA_LONG.varHandle();
    public static void control(MemorySegment s,int role,int client,int epoch,String key,int nonce){
        long p=Proto.OFF_COOP_CONTROL;int seq=(int)INT.get(s,p);
        INT.setRelease(s,p,seq+1);s.set(JAVA_INT,p+4,role);s.set(JAVA_INT,p+8,client);s.set(JAVA_INT,p+12,epoch);
        s.asSlice(p+16,40).fill((byte)0);
        byte[] bytes=key.getBytes(StandardCharsets.UTF_8);if(bytes.length>36)throw new IllegalArgumentException("Invalid co-op key");
        MemorySegment.copy(bytes,0,s,JAVA_BYTE,p+16,bytes.length);s.set(JAVA_INT,p+56,nonce);INT.setRelease(s,p,seq+2);
    }
    public static int status(MemorySegment s,int epoch){
        long p=Proto.OFF_COOP_CONTROL+64;
        for(int i=0;i<3;i++){int seq=(int)INT.getAcquire(s,p);if((seq&1)!=0)continue;
            int e=s.get(JAVA_INT,p+4),state=s.get(JAVA_INT,p+8);
            if((int)INT.getAcquire(s,p)==seq)return e==epoch?state:1;}
        return 1;
    }
    public static boolean write(MemorySegment s,long ring,long bytes,String value){
        byte[] data=value.getBytes(StandardCharsets.UTF_8);long size=bytes-128;
        long h=(long)LONG.get(s,ring),t=(long)LONG.getAcquire(s,ring+64);
        long used=(8+data.length+7L)&~7L,at=h%size,remaining=size-at;
        if(data.length==0||data.length>262144||h<t||h-t>size||used>size)return false;
        long pad=remaining<used?remaining:0;
        if(size-(h-t)<used+pad){
            if(pad>0&&size-(h-t)>=pad){s.set(JAVA_INT,ring+128+at,0);LONG.setRelease(s,ring,h+pad);}
            return false;
        }
        if(pad>0){s.set(JAVA_INT,ring+128+at,0);h+=pad;at=0;}
        s.set(JAVA_INT,ring+128+at,data.length);MemorySegment.copy(data,0,s,JAVA_BYTE,ring+128+at+8,data.length);
        LONG.setRelease(s,ring,h+used);return true;
    }
    public static String read(MemorySegment s,long ring,long bytes){
        long size=bytes-128,h=(long)LONG.getAcquire(s,ring),t=(long)LONG.get(s,ring+64);
        if(h<t||h-t>size){LONG.setRelease(s,ring+64,h);return null;}
        while(t<h){long at=t%size,remaining=size-at;int n=s.get(JAVA_INT,ring+128+at);
            if(n==0){t+=remaining;LONG.setRelease(s,ring+64,t);continue;}
            long used=(8+n+7L)&~7L;
            if(n<0||n>262144||used>remaining||used>h-t){LONG.setRelease(s,ring+64,h);return null;}
            byte[] data=s.asSlice(ring+128+at+8,n).toArray(JAVA_BYTE);LONG.setRelease(s,ring+64,t+used);
            return new String(data,StandardCharsets.UTF_8);
        }return null;
    }
}
