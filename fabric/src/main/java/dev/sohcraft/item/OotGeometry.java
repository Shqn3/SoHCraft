package dev.sohcraft.item;

import java.util.*;
import java.util.function.Function;

/** Resolves reflection UVs at the current pose, then splits at tile seams.
 * Whole material textures need splits only at addressing seams, not at native atlas crop boundaries. */
public final class OotGeometry {
    private OotGeometry() {}
    public static List<OotArchive.Vertex> posed(OotArchive.Batch batch,Function<OotArchive.Vertex,float[]> viewNormal) {
        if(batch.surface()==null)return batch.vertices();
        var surface=batch.surface();List<OotArchive.Vertex> result=new ArrayList<>();
        var source=batch.vertices();
        for(int i=0;i+2<source.size();i+=3) {
            List<OotArchive.Vertex> triangle=new ArrayList<>();
            for(int k=0;k<3;k++) {
                var v=source.get(i+k);float s=v.u(),t=v.v();
                if(v.texGen()!=0) {
                    float[] normal=viewNormal.apply(v);
                    s=OotMaterial.generated(normal[0],v.texGen()==2,v.scaleS());
                    t=OotMaterial.generated(normal[1],v.texGen()==2,v.scaleT());
                }
                triangle.add(uv(v,surface.u(s),surface.v(t)));
            }
            List<List<OotArchive.Vertex>> polygons=new ArrayList<>();polygons.add(triangle);
            boolean whole=surface.width()+2<=1020 && surface.height()+2<=1020;
            polygons=split(polygons,true,surface.clampS(),whole?1:Math.max(1,(surface.width()+27)/28));
            polygons=split(polygons,false,surface.clampT(),whole?1:Math.max(1,(surface.height()+27)/28));
            for(var polygon:polygons) {
                float middleU=0,middleV=0;for(var v:polygon){middleU+=v.u();middleV+=v.v();}
                int cellU=(int)Math.floor(middleU/polygon.size()),cellV=(int)Math.floor(middleV/polygon.size());
                List<OotArchive.Vertex> mapped=new ArrayList<>();
                for(var v:polygon) {
                    float u=surface.clampS()?clamp(v.u()):clamp(v.u()-cellU);
                    float t=surface.clampT()?clamp(v.v()):clamp(v.v()-cellV);
                    float center=surface.filtered()?1.5f:1f;
                    mapped.add(uv(v,(u*surface.width()+center)/(surface.width()+2),
                        (t*surface.height()+center)/(surface.height()+2)));
                }
                for(int k=1;k+1<mapped.size();k++){result.add(mapped.getFirst());result.add(mapped.get(k));result.add(mapped.get(k+1));}
            }
        }
        return result;
    }
    private static float clamp(float x){return Math.max(0,Math.min(1,x));}
    private static List<List<OotArchive.Vertex>> split(List<List<OotArchive.Vertex>> polygons,boolean u,boolean clamp,int divisions) {
        float min=Float.MAX_VALUE,max=-min;
        for(var polygon:polygons)for(var v:polygon){float value=u?v.u():v.v();min=Math.min(min,value);max=Math.max(max,value);}
        if(!Float.isFinite(min)||!Float.isFinite(max)||max-min>64)throw new IllegalArgumentException("Invalid item UV span");
        int first=(int)Math.floor(min*divisions)+1,last=(int)Math.ceil(max*divisions)-1;
        if(clamp){first=Math.max(first,0);last=Math.min(last,divisions);}
        for(int cut=first;cut<=last;cut++) {
            float line=(float)cut/divisions;List<List<OotArchive.Vertex>> next=new ArrayList<>();
            for(var polygon:polygons) {
                var low=clip(polygon,u,line,true);var high=clip(polygon,u,line,false);
                if(low.size()>=3)next.add(low);if(high.size()>=3)next.add(high);
            }
            polygons=next;
        }
        return polygons;
    }
    private static List<OotArchive.Vertex> clip(List<OotArchive.Vertex> polygon,boolean u,float line,boolean low) {
        List<OotArchive.Vertex> out=new ArrayList<>();var previous=polygon.getLast();float p=u?previous.u():previous.v();
        boolean inside=low?p<=line:p>line;
        for(var vertex:polygon) {
            float value=u?vertex.u():vertex.v();boolean next=low?value<=line:value>line;
            if(inside!=next)out.add(interpolate(previous,vertex,(line-p)/(value-p)));
            if(next)out.add(vertex);
            previous=vertex;p=value;inside=next;
        }
        return out;
    }
    private static OotArchive.Vertex uv(OotArchive.Vertex v,float u,float t) {
        return new OotArchive.Vertex(v.x(),v.y(),v.z(),u,t,v.nx(),v.ny(),v.nz(),v.color());
    }
    private static OotArchive.Vertex interpolate(OotArchive.Vertex a,OotArchive.Vertex b,float t) {
        int color=0;for(int shift:new int[]{0,8,16,24})color|=Math.round(mix((a.color()>>>shift)&255,(b.color()>>>shift)&255,t))<<shift;
        return new OotArchive.Vertex(mix(a.x(),b.x(),t),mix(a.y(),b.y(),t),mix(a.z(),b.z(),t),mix(a.u(),b.u(),t),mix(a.v(),b.v(),t),
            mix(a.nx(),b.nx(),t),mix(a.ny(),b.ny(),t),mix(a.nz(),b.nz(),t),color);
    }
    private static float mix(float a,float b,float t){return a+(b-a)*t;}
}
