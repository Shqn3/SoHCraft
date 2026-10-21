package dev.sohcraft.item;

/** Fast3D tile addressing and colour combiners, matching libultraship's interpreter.
 * Static material colours are baked locally; scene lighting remains the renderer's job. */
public final class OotMaterial {
    private OotMaterial() {}
    public enum Alpha { OPAQUE, CUTOUT, BLEND }
    public record Tile(int tmem,int cms,int cmt,int masks,int maskt,int shifts,int shiftt,
                       int uls,int ult,int lrs,int lrt) {
        public static final Tile DEFAULT=new Tile(0,2,2,0,0,0,0,0,0,0,0);
        public Tile size(int s,int t,int r,int b) {return new Tile(tmem,cms,cmt,masks,maskt,shifts,shiftt,s,t,r,b);}
        public float s(float raw) {return shift(raw,shifts)-uls/4f;}
        public float t(float raw) {return shift(raw,shiftt)-ult/4f;}
        public float rawS(float s) {return unshift(s+uls/4f,shifts);}
        public float rawT(float t) {return unshift(t+ult/4f,shiftt);}
        public boolean clampS(){return (cms&2)!=0 || masks==0;}
        public boolean clampT(){return (cmt&2)!=0 || maskt==0;}
        public int width(int imageWidth){return clampS()?Math.min(imageWidth,Math.max(1,(lrs-uls)/4+1)):1<<masks;}
        public int height(int imageHeight){return clampT()?Math.min(imageHeight,Math.max(1,(lrt-ult)/4+1)):1<<maskt;}
        public int periodS(int imageWidth){return width(imageWidth)*(!clampS()&&(cms&1)!=0?2:1);}
        public int periodT(int imageHeight){return height(imageHeight)*(!clampT()&&(cmt&1)!=0?2:1);}
    }
    private static float shift(float value,int bits) {
        if(bits<0)return value*(1<<-bits);
        return bits<=10?value/(1<<bits):value*(1<<(16-bits));
    }
    private static float unshift(float value,int bits){return bits<=10?value*(1<<bits):value/(1<<(16-bits));}
    public static float generated(float normal,boolean linear,int scale) {
        float dot=Math.max(-1,Math.min(1,normal));
        return (int)((linear?Math.acos(-dot)/(2*Math.PI):(dot+1)/4)*scale)/32f;
    }
    public static int otherMode(int previous,int command,int data) {
        int length=(command&255)+1,shift=32-((command>>>8)&255)-length;
        if(shift<0||shift>31||length>32)return previous;
        int mask=length==32?-1:((1<<length)-1)<<shift;
        return (previous&~mask)|(data&mask);
    }
    public static Alpha alpha(int mode) {
        if((mode&0x1000)!=0 || (mode&3)==1)return Alpha.CUTOUT;
        boolean blend=(((mode>>>20)&3)==1&&((mode>>>16)&3)==0)
            || (((mode>>>22)&3)==1&&((mode>>>18)&3)==0);
        return blend?Alpha.BLEND:Alpha.OPAQUE;
    }
    public record Surface(String texture0,String texture1,Tile tile0,Tile tile1,long combine,
                          int primitive,int environment,int lod,boolean twoCycle,Alpha alpha,
                          boolean filtered,int width,int height,boolean cullBack,boolean decal) {
        public Surface(String texture0,String texture1,Tile tile0,Tile tile1,long combine,
                       int primitive,int environment,int lod,boolean twoCycle,Alpha alpha,boolean filtered,int width,int height) {
            this(texture0,texture1,tile0,tile1,combine,primitive,environment,lod,twoCycle,alpha,filtered,width,height,false,false);
        }
        public String key(){return "material:"+this;}
        public float u(float s){return tile0.s(s)/width;}
        public float v(float t){return tile0.t(t)/height;}
        public boolean clampS(){return tile0.clampS();}
        public boolean clampT(){return tile0.clampT();}
    }
    /** One-pixel borders let clamp samplers filter repeated/mirrored seams on both renderers. */
    public static OotArchive.Pixels bake(Surface surface,OotArchive.Pixels tex0,OotArchive.Pixels tex1) {
        int w=surface.width,h=surface.height;
        int[] pixels=new int[(w+2)*(h+2)];
        for(int y=-1;y<=h;y++)for(int x=-1;x<=w;x++) {
            float rawS=surface.tile0.rawS(x),rawT=surface.tile0.rawT(y);
            int a=sample(tex0,surface.tile0,rawS,rawT),b=sample(tex1,surface.tile1,rawS,rawT);
            int color=combine(surface.combine,a,b,surface.primitive,surface.environment,-1,surface.lod,surface.twoCycle);
            if(surface.alpha==Alpha.OPAQUE)color|=0xff000000;
            pixels[x+1+(y+1)*(w+2)]=color;
        }
        return new OotArchive.Pixels(w+2,h+2,pixels);
    }
    private static int sample(OotArchive.Pixels image,Tile tile,float s,float t) {
        if(image==null)return -1;
        int x=address((int)Math.floor(tile.s(s)),tile.cms,tile.masks,tile.width(image.width()),image.width());
        int y=address((int)Math.floor(tile.t(t)),tile.cmt,tile.maskt,tile.height(image.height()),image.height());
        return image.argb()[x+y*image.width()];
    }
    public static int address(int value,int mode,int mask,int extent,int imageExtent) {
        if((mode&2)!=0||mask==0)value=Math.max(0,Math.min(extent-1,value));
        else {int period=1<<mask,cell=Math.floorDiv(value,period);value=Math.floorMod(value,period);if((mode&1)!=0&&(cell&1)!=0)value=period-1-value;}
        return Math.floorMod(value,imageExtent);
    }
    /** Evaluates the original (A-B)*C+D RGB and alpha muxes for each cycle. */
    public static int combine(long mux,int tex0,int tex1,int primitive,int environment,int shade,int lod,boolean twoCycle) {
        int hi=(int)(mux>>>32),lo=(int)mux;float[] combined=new float[4];
        float[][] values={combined,channels(tex0),channels(tex1),channels(primitive),channels(shade),channels(environment)};
        for(int cycle=0;cycle<(twoCycle?2:1);cycle++) {
            // The RDP's second cycle swaps the names TEXEL0 and TEXEL1.
            if(cycle==1){float[] first=values[1];values[1]=values[2];values[2]=first;}
            int a=cycle==0?(hi>>>20)&15:(hi>>>5)&15,b=cycle==0?(lo>>>28)&15:(lo>>>24)&15;
            int c=cycle==0?(hi>>>15)&31:hi&31,d=cycle==0?(lo>>>15)&7:(lo>>>6)&7;
            int aa=cycle==0?(hi>>>12)&7:(lo>>>21)&7,ab=cycle==0?(lo>>>12)&7:(lo>>>3)&7;
            int ac=cycle==0?(hi>>>9)&7:(lo>>>18)&7,ad=cycle==0?(lo>>>9)&7:lo&7;
            float[] next=new float[4];
            for(int k=0;k<3;k++)next[k]=clamp((rgb(a,0,k,values,lod)-rgb(b,1,k,values,lod))*rgb(c,2,k,values,lod)+rgb(d,3,k,values,lod));
            next[3]=clamp((alphaValue(aa,false,values,lod)-alphaValue(ab,false,values,lod))*alphaValue(ac,true,values,lod)+alphaValue(ad,false,values,lod));
            combined=next;values[0]=next;
        }
        return Math.round(combined[3]*255)<<24|Math.round(combined[0]*255)<<16|Math.round(combined[1]*255)<<8|Math.round(combined[2]*255);
    }
    private static float rgb(int index,int input,int channel,float[][] v,int lod) {
        if(index<6)return v[index][channel];
        if(index==6)return input==1||input==2?0:1;
        if(input==2) {
            if(index>=7&&index<=12)return v[index-7][3];
            if(index==13||index==14)return lod/255f;
        }
        return 0;
    }
    private static float alphaValue(int index,boolean multiplier,float[][] v,int lod) {
        if(index==0)return multiplier?lod/255f:v[0][3];
        if(index<6)return v[index][3];
        if(index==6)return multiplier?lod/255f:1;
        return 0;
    }
    private static float clamp(float n){return Math.max(0,Math.min(1,n));}
    private static float[] channels(int c){return new float[]{((c>>>16)&255)/255f,((c>>>8)&255)/255f,(c&255)/255f,(c>>>24)/255f};}
}
