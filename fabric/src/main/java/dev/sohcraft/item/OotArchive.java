package dev.sohcraft.item;

import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Path;
import java.util.*;
import java.util.zip.ZipFile;

/** Reads the original Fast3D asset data without a ROM, game asset downloads or a resource pack. */
public final class OotArchive implements AutoCloseable {
    public record Pixels(int width,int height,int[] argb) {}
    public record Vertex(float x,float y,float z,float u,float v,float nx,float ny,float nz,int color,int texGen,int scaleS,int scaleT) {
        public Vertex(float x,float y,float z,float u,float v,float nx,float ny,float nz,int color){this(x,y,z,u,v,nx,ny,nz,color,0,65535,65535);}
    }
    public record Batch(String texture,List<Vertex> vertices,OotMaterial.Surface surface) {}
    public record Mesh(List<Batch> batches,boolean original3d) {}
    private final List<ZipFile> archives=new ArrayList<>();
    private final Map<String,ZipFile> files=new HashMap<>();
    private final Map<Long,String> hashes=new HashMap<>();
    private final Map<String,Pixels> decoded=new HashMap<>();
    private final Map<String,byte[]> resources=new HashMap<>();
    public OotArchive(Path directory) throws IOException {
        for(String name:List.of("soh.o2r","oot.o2r","oot-mq.o2r")) {
            Path p=directory.resolve(name);if(!java.nio.file.Files.isRegularFile(p)) continue;
            ZipFile zip=new ZipFile(p.toFile());archives.add(zip);
            zip.stream().filter(e->!e.isDirectory()).forEach(e->{files.put(e.getName(),zip);hashes.put(crc64(e.getName()),e.getName());});
        }
        if(archives.isEmpty()) throw new IOException("No local o2r archives in "+directory);
    }
    public static long crc64(String text) {
        long crc=-1L;
        for(byte b:text.getBytes(java.nio.charset.StandardCharsets.UTF_8)) {
            crc^=(long)(b&255)<<56;
            for(int i=0;i<8;i++) crc=(crc<<1)^((crc<0)?0x42f0e1eba9ea3693L:0);
        }
        return crc;
    }
    private byte[] bytes(String path) throws IOException {
        byte[] known=resources.get(path);if(known!=null)return known;
        ZipFile zip=files.get(path);if(zip==null) throw new IOException("Missing local asset "+path);
        try(var in=zip.getInputStream(zip.getEntry(path))) { byte[] result=in.readAllBytes();resources.put(path,result);return result; }
    }
    private static ByteBuffer buffer(byte[] bytes) { return ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN); }
    public Pixels texture(String path) throws IOException {
        Pixels cached=decoded.get(path);if(cached!=null) return cached;
        int separator=path.indexOf("|");
        String asset=separator<0?path:path.substring(0,separator),palettePath=separator<0?"":path.substring(separator+1);
        ByteBuffer b=buffer(bytes(asset));int version=b.getInt(8),type=b.getInt(64),w=b.getInt(68),h=b.getInt(72);
        if(w<1||h<1||w>2048||h>2048) throw new IOException("Invalid texture dimensions");
        int start=version==0?80:92;
        Pixels palette=palettePath.isEmpty()?null:texture(palettePath);
        int[] pixels=new int[w*h];
        for(int i=0;i<pixels.length;i++) {
            int r=255,g=255,bl=255,a=255;
            switch(type) {
                case 1 -> {int o=start+4*i;r=b.get(o)&255;g=b.get(o+1)&255;bl=b.get(o+2)&255;a=b.get(o+3)&255;}
                case 2 -> {int o=start+2*i,c=((b.get(o)&255)<<8)|(b.get(o+1)&255);r=((c>>11)&31)*255/31;g=((c>>6)&31)*255/31;bl=((c>>1)&31)*255/31;a=(c&1)*255;}
                case 3,4 -> {
                    if(palette==null)throw new IOException("Missing CI texture palette: "+asset);
                    int index=type==3?(b.get(start+i/2)>>((i&1)==0?4:0))&15:b.get(start+i)&255;
                    if(index>=palette.argb.length)throw new IOException("Invalid texture palette index");
                    pixels[i]=palette.argb[index];continue;
                }
                case 5,7 -> {int c=(b.get(start+i/2)>>((i&1)==0?4:0))&15;if(type==5)r=g=bl=a=c*17;else {r=g=bl=(c>>1)*255/7;a=(c&1)*255;}}
                case 6 -> r=g=bl=a=b.get(start+i)&255;
                case 8 -> {int c=b.get(start+i)&255;r=g=bl=(c>>4)*17;a=(c&15)*17;}
                case 9 -> {r=g=bl=b.get(start+2*i)&255;a=b.get(start+2*i+1)&255;}
                default -> throw new IOException("Unsupported palette texture "+path+" ("+type+")");
            }
            pixels[i]=(a<<24)|(r<<16)|(g<<8)|bl;
        }
        Pixels result=new Pixels(w,h,pixels);decoded.put(path,result);return result;
    }
    private static final class State {
        Vertex[] vertices=new Vertex[80];List<Batch> batches=new ArrayList<>();
        String source="",palette="";String[] loaded={"",""};OotMaterial.Tile[] tiles=new OotMaterial.Tile[8];
        int prim=-1,env=-1,lod=0,scaleS=65535,scaleT=65535,firstTile=0,geom=0x20000;
        int modeH=0x102000,modeL=0x0c192078;long combine=0x127e24fffffdfeL;
        State(){Arrays.fill(tiles,OotMaterial.Tile.DEFAULT);}
    }
    public Pixels materialPixels(Batch batch) throws IOException {
        if(batch.surface==null)return texture(batch.texture);
        Pixels known=decoded.get(batch.texture);if(known!=null)return known;
        var surface=batch.surface;
        Pixels result=OotMaterial.bake(surface,surface.texture0().isEmpty()?null:texture(surface.texture0()),
            surface.texture1().isEmpty()?null:texture(surface.texture1()));
        decoded.put(batch.texture,result);return result;
    }
    public Mesh model(ItemDefinition item) throws IOException {
        State state=new State();
        for(String dl:item.displayLists()) displayList(dl,state,0,new HashSet<>());
        if(state.batches.stream().mapToInt(b->b.vertices.size()).sum()==0) {
            if(item.icon().isEmpty()) return new Mesh(List.of(),false);
            Pixels icon=texture(item.icon());
            List<Vertex> v=new ArrayList<>();
            float[][] xyz={{0,0,0.5f},{1,0,0.5f},{1,1,0.5f},{0,1,0.5f}};
            for(int k:new int[]{0,1,2,0,2,3}) {float[] p=xyz[k];v.add(new Vertex(p[0],p[1],p[2],p[0],1-p[1],0,0,1,-1));}
            return new Mesh(List.of(new Batch(item.icon(),v,null)),false);
        }
        float minX=Float.MAX_VALUE,minY=minX,minZ=minX,maxX=-minX,maxY=-minX,maxZ=-minX;
        for(Batch batch:state.batches) for(Vertex v:batch.vertices) {
            minX=Math.min(minX,v.x);minY=Math.min(minY,v.y);minZ=Math.min(minZ,v.z);
            maxX=Math.max(maxX,v.x);maxY=Math.max(maxY,v.y);maxZ=Math.max(maxZ,v.z);
        }
        float scale=0.95f/Math.max(0.001f,Math.max(maxX-minX,Math.max(maxY-minY,maxZ-minZ)));
        float cx=(maxX+minX)/2,cy=(maxY+minY)/2,cz=(maxZ+minZ)/2;
        List<Batch> batches=new ArrayList<>();
        for(var batch:state.batches) {
            // Some native held-item lists also draw Link's body. Recipes omit only
            // those materials; keep the original bounds so saved view poses do not move.
            String texture=batch.surface.texture0();int palette=texture.indexOf('|');
            if(item.excludedTextures().contains(palette<0?texture:texture.substring(0,palette)))continue;
            List<Vertex> vs=new ArrayList<>();
            for(Vertex v:batch.vertices) vs.add(new Vertex((v.x-cx)*scale+0.5f,(v.y-cy)*scale+0.5f,(v.z-cz)*scale+0.5f,v.u,v.v,v.nx,v.ny,v.nz,v.color,v.texGen,v.scaleS,v.scaleT));
            batches.add(new Batch(batch.texture,List.copyOf(vs),batch.surface));
        }
        return new Mesh(List.copyOf(batches),true);
    }
    private void displayList(String path,State s,int depth,Set<String> stack) throws IOException {
        if(depth>24||!stack.add(path)) throw new IOException("Recursive model display list");
        ByteBuffer b=buffer(bytes(path));
        for(int pos=72,commands=0;pos+8<=b.limit()&&commands++<20000;pos+=8) {
            int w0=b.getInt(pos),w1=b.getInt(pos+4),op=w0>>>24;
            long hash=0;
            if(op==0x20||op==0x31||op==0x32||op==0x33||op==0x35||op==0x36||op==0x37) {
                if(pos+16>b.limit()) throw new IOException("Truncated model command");
                hash=(Integer.toUnsignedLong(b.getInt(pos+8))<<32)|Integer.toUnsignedLong(b.getInt(pos+12));pos+=8;
            }
            switch(op) {
                case 0xDF -> {stack.remove(path);return;}
                case 0x31 -> {String child=hashes.get(hash);if(child!=null)displayList(child,s,depth+1,stack);if((w0&0x10000)!=0){stack.remove(path);return;}}
                case 0x32 -> {
                    String verts=hashes.get(hash);if(verts==null)throw new IOException("Missing model vertices");
                    ByteBuffer vb=buffer(bytes(verts));int n=(w0>>12)&255,first=((w0>>1)&127)-n,offset=w1;
                    int start=vb.getInt(64)==25?72:68;
                    for(int j=0;j<n;j++) {
                        int o=start+offset+j*16;if(o+16>vb.limit()||first+j<0||first+j>=80)throw new IOException("Model vertex range");
                        int color=(vb.get(o+15)&255)<<24|(vb.get(o+12)&255)<<16|(vb.get(o+13)&255)<<8|(vb.get(o+14)&255);
                        float nx=vb.get(o+12)/127f,ny=vb.get(o+13)/127f,nz=vb.get(o+14)/127f;
                        boolean lit=(s.geom&0x20000)!=0;
                        int gen=lit&&(s.geom&0x40000)!=0?((s.geom&0x80000)!=0?2:1):0;
                        s.vertices[first+j]=new Vertex(vb.getShort(o),vb.getShort(o+2),vb.getShort(o+4),
                            (short)((vb.getShort(o+8)*s.scaleS)>>16)/32f,(short)((vb.getShort(o+10)*s.scaleT)>>16)/32f,
                            nx,ny,nz,lit?(color|0xffffff):color,gen,s.scaleS,s.scaleT);
                    }
                }
                case 0x05,0x26 -> triangle(s,(w0>>16)&255,(w0>>8)&255,w0&255);
                case 0x06 -> {triangle(s,(w0>>16)&255,(w0>>8)&255,w0&255);triangle(s,(w1>>16)&255,(w1>>8)&255,w1&255);}
                case 0x20 -> s.source=hashes.getOrDefault(hash,"");
                case 0xF3,0xF4 -> s.loaded[s.tiles[(w1>>>24)&7].tmem()==0?0:1]=s.source;
                case 0xF0 -> s.palette=s.source;
                case 0xF5 -> s.tiles[(w1>>>24)&7]=new OotMaterial.Tile(w0&511,(w1>>>8)&3,(w1>>>18)&3,(w1>>>4)&15,(w1>>>14)&15,w1&15,(w1>>>10)&15,0,0,0,0);
                case 0xF2 -> {int tile=(w1>>>24)&7;s.tiles[tile]=s.tiles[tile].size((w0>>>12)&4095,w0&4095,(w1>>>12)&4095,w1&4095);}
                case 0xD7 -> {s.scaleS=(w1>>>16)&65535;s.scaleT=w1&65535;s.firstTile=(w0>>>8)&7;}
                case 0xD9 -> s.geom=(s.geom&(w0&0xFFFFFF))|w1;
                case 0xFA -> {s.prim=rgba(w1);s.lod=w0&255;}
                case 0xFB -> s.env=rgba(w1);
                case 0xFC -> s.combine=(Integer.toUnsignedLong(w0&0xFFFFFF)<<32)|Integer.toUnsignedLong(w1);
                case 0xE2 -> s.modeL=OotMaterial.otherMode(s.modeL,w0,w1);
                case 0xE3 -> s.modeH=OotMaterial.otherMode(s.modeH,w0,w1);
                default -> { }
            }
        }
        stack.remove(path);
    }
    private static int rgba(int c) { return (c>>>8)|(c<<24); }
    private void triangle(State s,int a,int b,int c) throws IOException {
        Vertex va=s.vertices[a/2],vb=s.vertices[b/2],vc=s.vertices[c/2];if(va==null||vb==null||vc==null)throw new IOException("Uninitialized model vertex");
        var tile0=s.tiles[s.firstTile];var tile1=s.tiles[(s.firstTile+1)&7];
        String tex0=paletteTexture(s.loaded[tile0.tmem()==0?0:1],s.palette),tex1=paletteTexture(s.loaded[tile1.tmem()==0?0:1],s.palette);
        Pixels image0=tex0.isEmpty()?null:texture(tex0);
        int w=image0==null?1:tile0.periodS(image0.width()),h=image0==null?1:tile0.periodT(image0.height());
        if(w>2048||h>2048)throw new IOException("Invalid item texture period");
        var surface=new OotMaterial.Surface(tex0,tex1,tile0,tile1,s.combine,s.prim,s.env,s.lod,
            ((s.modeH>>>20)&3)==1,OotMaterial.alpha(s.modeL),((s.modeH>>>12)&3)!=0,w,h,(s.geom&0x400)!=0,(s.modeL&0xc00)==0xc00);
        String key=surface.key();Batch last=s.batches.isEmpty()?null:s.batches.getLast();
        if(last==null||!last.texture.equals(key)){last=new Batch(key,new ArrayList<>(),surface);s.batches.add(last);}
        List<Vertex> out=last.vertices;
        float ux=vb.x-va.x,uy=vb.y-va.y,uz=vb.z-va.z,vx=vc.x-va.x,vy=vc.y-va.y,vz=vc.z-va.z;
        float nx=uy*vz-uz*vy,ny=uz*vx-ux*vz,nz=ux*vy-uy*vx,len=(float)Math.sqrt(nx*nx+ny*ny+nz*nz);if(len>0){nx/=len;ny/=len;nz/=len;}
        for(Vertex v:List.of(va,vb,vc)) {
            // Primitive/environment colours belong to the combiner, never the lighting normals.
            boolean lit=(s.geom&0x20000)!=0;
            int color=surface.alpha()==OotMaterial.Alpha.OPAQUE?v.color|0xff000000:v.color;
            out.add(new Vertex(v.x,v.y,v.z,v.u,v.v,lit?v.nx:nx,lit?v.ny:ny,lit?v.nz:nz,color,v.texGen,v.scaleS,v.scaleT));
        }
    }
    private String paletteTexture(String asset,String palette) throws IOException {
        if(asset.isEmpty())return asset;
        int type=buffer(bytes(asset)).getInt(64);
        return type==3||type==4?asset+"|"+palette:asset;
    }
    @Override public void close() throws IOException { for(ZipFile zip:archives)zip.close(); }
}
