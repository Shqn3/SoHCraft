package dev.sohcraft.world;

import static dev.sohcraft.link.Proto.*;
import static java.lang.foreign.ValueLayout.*;
import dev.sohcraft.link.SkyLink;
import java.lang.foreign.MemorySegment;
import java.lang.invoke.VarHandle;
import java.util.ArrayList;
import java.util.List;
import net.minecraft.world.phys.AABB;

/** Complete, frequently refreshed dynamic collision, independent of the static region queue. */
public final class DynamicPlatforms {
    public record Platform(int id,int flags,PlatformMotion.Transform transform,List<SkyTri> triangles) {}
    public record Snapshot(int generation,int seq,int world,int epoch,List<Platform> platforms) {
        public Platform find(int id) {for(Platform p:platforms)if(p.id==id)return p;return null;}
    }
    private static final Snapshot EMPTY=new Snapshot(-1,0,-1,-1,List.of());
    private static volatile Snapshot cached=EMPTY;
    private static final VarHandle INT=JAVA_INT.varHandle();
    private static final ThreadLocal<Integer> excluded=ThreadLocal.withInitial(()->0);
    private DynamicPlatforms() {}
    public static void excluding(int id,Runnable movement) {
        int previous=excluded.get();excluded.set(id);
        try {movement.run();}finally{excluded.set(previous);}
    }
    public static Snapshot snapshot() {
        var sky=new SkyLink.SkyState();
        if(!SkyLink.active() || !SkyLink.readSkyState(sky) || !sky.inGame() || sky.loading())return EMPTY;
        MemorySegment s=SkyLink.segment();int generation=SkyLink.generation();
        Snapshot old=cached;
        for(int attempt=0;attempt<3;attempt++) {
            int seq=(int)INT.getAcquire(s,OFF_PLATFORMS);
            if(seq==0)return EMPTY;
            if((seq&1)!=0)continue;
            if(old.generation==generation && old.seq==seq && old.world==sky.worldId && old.epoch==sky.collisionEpoch)return old;
            int world=s.get(JAVA_INT,OFF_PLATFORMS+4),epoch=s.get(JAVA_INT,OFF_PLATFORMS+8);
            int count=s.get(JAVA_INT,OFF_PLATFORMS+12),tris=s.get(JAVA_INT,OFF_PLATFORMS+16);
            if(world!=sky.worldId || epoch!=sky.collisionEpoch)return EMPTY;
            if(count<0 || count>MAX_PLATFORMS || tris<0 || tris>MAX_PLATFORM_TRIS)return EMPTY;
            List<Platform> platforms=new ArrayList<>(count);
            for(int j=0;j<count;j++) {
                long r=OFF_PLATFORMS+PLATFORM_RECORDS+(long)j*PLATFORM_RECORD_BYTES;
                int id=s.get(JAVA_INT,r),flags=s.get(JAVA_INT,r+4),first=s.get(JAVA_INT,r+8),size=s.get(JAVA_INT,r+12);
                if(id==0 || first<0 || size<0 || first>tris || size>tris-first)continue;
                double[] matrix=new double[9];for(int k=0;k<9;k++)matrix[k]=s.get(JAVA_FLOAT,r+40+4L*k);
                try {
                    var transform=new PlatformMotion.Transform(s.get(JAVA_DOUBLE,r+16),s.get(JAVA_DOUBLE,r+24),s.get(JAVA_DOUBLE,r+32),matrix);
                    List<SkyTri> triangles=new ArrayList<>(size);
                    for(int k=0;k<size;k++) {
                        long t=OFF_PLATFORMS+PLATFORM_TRIS+(long)(first+k)*COL_TRI_BYTES;
                        double[] vertices=new double[9];boolean valid=true;
                        for(int v=0;v<3;v++) {
                            double[] p=transform.world(s.get(JAVA_FLOAT,t+v*12L),s.get(JAVA_FLOAT,t+v*12L+4),s.get(JAVA_FLOAT,t+v*12L+8));
                            for(int c=0;c<3;c++){vertices[v*3+c]=p[c];valid&=Double.isFinite(p[c]);}
                        }
                        if(valid)triangles.add(new SkyTri(vertices,0,s.get(JAVA_INT,t+36)));
                    }
                    platforms.add(new Platform(id,flags,transform,List.copyOf(triangles)));
                }catch(IllegalArgumentException invalid) { /* Zero-scale actors have no usable collision. */ }
            }
            VarHandle.loadLoadFence();
            if((int)INT.getAcquire(s,OFF_PLATFORMS)==seq) {
                Snapshot next=new Snapshot(generation,seq,world,epoch,List.copyOf(platforms));cached=next;return next;
            }
        }
        return old.generation==generation && old.world==sky.worldId && old.epoch==sky.collisionEpoch?old:EMPTY;
    }
    public static void trianglesNear(AABB box,List<SkyTri> out) {
        int skip=excluded.get();
        for(Platform p:snapshot().platforms)if(p.id!=skip)for(SkyTri t:p.triangles)
            if(t.maxX>=box.minX && t.minX<=box.maxX && t.maxY>=box.minY && t.minY<=box.maxY && t.maxZ>=box.minZ && t.minZ<=box.maxZ)out.add(t);
    }
}
