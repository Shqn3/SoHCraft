package dev.sohcraft.item;

import java.util.*;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class OotMaterialTest {
    private OotMaterial.Tile tile(int mode,int mask,int shift){return new OotMaterial.Tile(0,mode,mode,mask,mask,shift,shift,0,0,124,124);}
    @Test void originalTextureGenerationUsesNormalsAndOriginalScale() {
        assertEquals(0,OotMaterial.generated(-1,true,4000));
        assertEquals(31.25,OotMaterial.generated(0,true,4000),1e-6);
        assertEquals(62.5,OotMaterial.generated(1,true,4000),1e-6);
        assertEquals(23.4375,OotMaterial.generated(0,false,3000),1e-6);
        assertEquals(OotMaterial.generated(1,true,3000),OotMaterial.generated(2,true,3000));
    }
    @Test void tileShiftsOffsetsAndInverseMatchTheRdp() {
        var t=tile(0,5,2).size(8,12,132,136);
        assertEquals(2,t.s(16));assertEquals(1,t.t(16));assertEquals(16,t.rawS(2));assertEquals(16,t.rawT(1));
        assertEquals(16,tile(0,5,15).s(8));assertEquals(8,tile(0,5,15).rawS(16));
    }
    @Test void repeatMirrorAndClampIncludeNegativeCoordinates() {
        assertEquals(31,OotMaterial.address(-1,0,5,32,32));assertEquals(0,OotMaterial.address(32,0,5,32,32));
        assertEquals(31,OotMaterial.address(32,1,5,32,32));assertEquals(0,OotMaterial.address(63,1,5,32,32));
        assertEquals(0,OotMaterial.address(-1,1,5,32,32));assertEquals(0,OotMaterial.address(-1,2,5,32,32));
        assertEquals(31,OotMaterial.address(100,2,5,32,32));assertEquals(64,tile(1,5,0).periodS(32));
    }
    @Test void primitiveEnvironmentBlendPreservesBrownInsteadOfTintingWhite() {
        long blend=0x30ec045fdaedf6L;
        int dark=OotMaterial.combine(blend,0xff000000,-1,0xffa06428,0xff280a00,-1,0,true);
        int bright=OotMaterial.combine(blend,-1,-1,0xffa06428,0xff280a00,-1,0,true);
        assertEquals(0xff280a00,dark);assertEquals(0xffa06428,bright);
        int middle=OotMaterial.combine(blend,0xff808080,-1,0xffa06428,0xff280a00,-1,0,true);
        assertEquals(0xff643714,middle);
    }
    @Test void cycleTwoAndTexelOneAreEvaluated() {
        long mirror=0x276c6035d8ed76L;
        int a=OotMaterial.combine(mirror,0xff808080,0xff000000,0xaaffffff,0xff005078,-1,128,true);
        int b=OotMaterial.combine(mirror,0xff808080,-1,0xaaffffff,0xff005078,-1,128,true);
        assertNotEquals(a,b);assertNotEquals(a,OotMaterial.combine(mirror,0xff808080,0xff000000,0xaaffffff,0xff005078,-1,128,false));
    }
    @Test void rgbAlphaInputsUseTheirCorrectMuxNumbers() {
        // TEXEL0 RGB * TEXEL0 alpha, with independent opaque output alpha.
        assertEquals(0xff800000,OotMaterial.combine(0x140000f0038c00L,0x80ff0000,-1,-1,-1,-1,0,false));
        // A direct second-cycle TEXEL0 reads the second tile, as the native shader does.
        long mux=0x00003f0f018640L;
        assertEquals(0x00ff0000,OotMaterial.combine(mux,0xff0000ff,0xffff0000,-1,-1,-1,0,true)&0xffffff);
    }
    @Test void otherModeWritesChangeOnlyTheirSelectedBits() {
        assertEquals(0x100000,OotMaterial.otherMode(0x10c000,0xe3001001,0));
        assertEquals(0x12345678,OotMaterial.otherMode(-1,0xe200001f,0x12345678));
        assertEquals(OotMaterial.Alpha.OPAQUE,OotMaterial.alpha(0x0c192078));
        assertEquals(OotMaterial.Alpha.CUTOUT,OotMaterial.alpha(0x0c193078));
        assertEquals(OotMaterial.Alpha.BLEND,OotMaterial.alpha(0x005049d8));
    }
    @Test void opaqueIntensityMaterialsNeverPunchTransparentHoles() {
        var t=tile(2,5,0);var s=new OotMaterial.Surface("a","",t,t,0x30ec045fdaedf6L,0xffa06428,0xff280a00,0,true,OotMaterial.Alpha.OPAQUE,true,32,32);
        var image=new OotArchive.Pixels(32,32,new int[1024]);var baked=OotMaterial.bake(s,image,null);
        assertEquals(34,baked.width());assertEquals(0xff280a00,baked.argb()[35]);
        for(int c:baked.argb())assertEquals(255,c>>>24);
    }
    private OotArchive.Vertex v(float x,float y,float u,float t){return new OotArchive.Vertex(x,y,0,u,t,0,0,1,-1);}
    @Test void trianglesCrossingTileSeamsRetainGeometryAndFullResolutionMaterials() {
        var t=tile(0,5,0);var s=new OotMaterial.Surface("a","",t,t,0,0,0,0,false,OotMaterial.Alpha.OPAQUE,true,32,32);
        var batch=new OotArchive.Batch("test",List.of(v(0,0,-16,0),v(1,0,48,0),v(0,1,-16,32)),s);
        var out=OotGeometry.posed(batch,v->new float[]{0,0});assertTrue(out.size()>3);double area=0;
        for(int i=0;i<out.size();i+=3) {
            var a=out.get(i);var b=out.get(i+1);var c=out.get(i+2);
            area+=Math.abs((b.x()-a.x())*(c.y()-a.y())-(b.y()-a.y())*(c.x()-a.x()))/2;
            float min=Float.MAX_VALUE,max=-min;
            for(var p:List.of(a,b,c)){assertTrue(p.u()>=0&&p.u()<=1);assertTrue(p.v()>=0&&p.v()<=1);min=Math.min(min,p.u());max=Math.max(max,p.u());}
            assertTrue(max-min<=1.001);
        }
        assertEquals(.5,area,1e-6);
    }
    @Test void wholeMaterialsDoNotSubdivideTrianglesAtAtlasCropBoundaries() {
        var t=new OotMaterial.Tile(0,2,2,0,0,0,0,0,0,508,252);
        var s=new OotMaterial.Surface("a","",t,t,0,0,0,0,false,OotMaterial.Alpha.OPAQUE,true,128,64);
        var batch=new OotArchive.Batch("test",List.of(v(0,0,0,0),v(1,0,128,0),v(0,1,0,64)),s);
        var out=OotGeometry.posed(batch,v->new float[]{0,0});
        assertEquals(3,out.size(),"a full material needs one original triangle, not a grid of 28-pixel crops");
        assertEquals((128+1.5f)/130,out.get(1).u(),1e-6);
    }
    @Test void generatedUvsChangeWithTheViewWhileExplicitUvsDoNot() {
        var t=tile(2,5,0);var s=new OotMaterial.Surface("a","",t,t,0,0,0,0,false,OotMaterial.Alpha.OPAQUE,true,32,32);
        var a=new OotArchive.Vertex(0,0,0,0,0,1,0,0,-1,2,1500,1500);
        var batch=new OotArchive.Batch("test",List.of(a,a,a),s);
        float u0=OotGeometry.posed(batch,v->new float[]{0,0}).getFirst().u();
        float u1=OotGeometry.posed(batch,v->new float[]{1,0}).getFirst().u();assertNotEquals(u0,u1);
        var fixed=new OotArchive.Batch("test",List.of(v(0,0,16,16),v(1,0,16,16),v(0,1,16,16)),s);
        assertEquals(OotGeometry.posed(fixed,v->new float[]{0,0}),OotGeometry.posed(fixed,v->new float[]{1,1}));
    }
}
