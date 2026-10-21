package dev.sohcraft.item;

import java.nio.file.*;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.Assumptions;
import static org.junit.jupiter.api.Assertions.*;

class OotArchiveTest {
    private Path directory(){Path path=Path.of("../Game").toAbsolutePath();Assumptions.assumeTrue(Files.exists(path.resolve("oot.o2r")));return path;}
    @Test void usesShipwrightCrc64NotAnUnrelatedZipHash(){assertEquals(0x9e41a8b845a2c097L,OotArchive.crc64("objects/object_gi_hookshot/gGiHookshotDL"));}
    @Test void importsExactOriginalHookshotAndBoomerangTriangles() throws Exception {
        try(OotArchive archive=new OotArchive(directory())) {
            for(int id:new int[]{10,11,14,17,0x3B,0x3E,0x3F,0x40}) {
                OotArchive.Mesh mesh=archive.model(ItemDefinition.byId(id));
                assertTrue(mesh.original3d(),"original model "+id);assertTrue(mesh.batches().stream().mapToInt(b->b.vertices().size()).sum()>30);
                for(var batch:mesh.batches())for(var v:batch.vertices()) {
                    assertTrue(Float.isFinite(v.x())&&v.x()>=0&&v.x()<=1);assertTrue(Float.isFinite(v.u()));
                    assertTrue(v.y()>=0&&v.y()<=1);assertTrue(v.z()>=0&&v.z()<=1);
                }
            }
        }
    }
    @Test void importsAllCatalogAssetsAndReportsCoverage() throws Exception {
        try(OotArchive archive=new OotArchive(directory())) {
            int models=0,icons=0,empty=0;
            for(ItemDefinition item:ItemDefinition.ALL) {
                try {var mesh=archive.model(item);if(mesh.batches().isEmpty())empty++;else if(mesh.original3d())models++;else icons++;}
                catch(Exception e){System.out.println("ITEM IMPORT FAILURE "+item.name()+": "+e);throw e;}
            }
            System.out.println("ORIGINAL ITEM IMPORT: models="+models+", icons="+icons+", empty="+empty);
            assertEquals(0,empty);assertTrue(models>=130);
        }
    }
    @Test void shieldAndSlingshotKeepGeneratedAndExplicitUvsInSeparateMaterials() throws Exception {
        try(OotArchive archive=new OotArchive(directory())) {
            for(int id:new int[]{6,0x3e}) {
                var mesh=archive.model(ItemDefinition.byId(id));
                assertTrue(mesh.batches().stream().anyMatch(b->b.vertices().stream().anyMatch(v->v.texGen()==2)));
                assertTrue(mesh.batches().stream().anyMatch(b->b.vertices().stream().allMatch(v->v.texGen()==0)));
                assertTrue(mesh.batches().size()>=3);
                for(var batch:mesh.batches())for(var v:batch.vertices())assertEquals(0xffffff,v.color()&0xffffff,"normal is not a primitive RGB tint");
            }
        }
    }
    @Test void allCatalogMaterialsBakeFromLocalAssetsWithoutLosingTriangles() throws Exception {
        try(OotArchive archive=new OotArchive(directory())) {
            int materials=0,blended=0,generated=0;long triangles=0;
            for(var item:ItemDefinition.ALL) {
                for(var batch:archive.model(item).batches()) {
                    var pixels=archive.materialPixels(batch);assertTrue(pixels.width()>0&&pixels.height()>0);materials++;
                    if(batch.surface()!=null&&batch.surface().alpha()==OotMaterial.Alpha.BLEND)blended++;
                    if(batch.vertices().stream().anyMatch(v->v.texGen()!=0))generated++;
                    var posed=OotGeometry.posed(batch,v->new float[]{v.nx(),v.ny()});
                    assertFalse(posed.isEmpty(),item.name());assertEquals(0,posed.size()%3);
                    for(var v:posed){assertTrue(Float.isFinite(v.u())&&v.u()>=0&&v.u()<=1);assertTrue(Float.isFinite(v.v())&&v.v()>=0&&v.v()<=1);}
                    triangles+=posed.size()/3;
                }
            }
            System.out.println("LOCAL MATERIALS: batches="+materials+", blended="+blended+", generated="+generated+", posed triangles="+triangles);
            assertTrue(materials>300);assertTrue(blended>10);assertTrue(generated>50);
        }
    }
    @Test void mirrorShieldDecalAndLensBackfacesRetainNativeDepthAndCulling() throws Exception {
        try(OotArchive archive=new OotArchive(directory())) {
            var mirror=archive.model(ItemDefinition.byId(64));
            assertTrue(mirror.batches().stream().anyMatch(b->b.surface().decal()&&b.surface().alpha()==OotMaterial.Alpha.BLEND));
            var lens=archive.model(ItemDefinition.byId(15));
            assertTrue(lens.batches().stream().anyMatch(b->b.surface().cullBack()&&b.surface().alpha()==OotMaterial.Alpha.BLEND));
            assertTrue(lens.batches().stream().anyMatch(b->b.vertices().stream().anyMatch(v->v.texGen()!=0)));
        }
    }
    @Test void intactGoronSwordsUseOriginalHeldGeometryWithoutLinksHandOrBrokenIcon() throws Exception {
        try(OotArchive archive=new OotArchive(directory())) {
            var biggoron=ItemDefinition.byId(61);var knife=ItemDefinition.byId(85);
            var combined=archive.model(new ItemDefinition(biggoron.id(),biggoron.key(),biggoron.name(),biggoron.displayLists(),biggoron.icon()));
            var sword=archive.model(biggoron);
            assertTrue(sword.original3d());
            assertEquals(64,combined.batches().stream().mapToInt(b->b.vertices().size()/3).sum());
            assertEquals(40,sword.batches().stream().mapToInt(b->b.vertices().size()/3).sum());
            assertEquals(combined.batches().subList(0,3),sword.batches(),"original pommel, emblem and full blade retain every vertex, UV, material and native held pose");
            assertEquals(java.util.List.of("objects/object_link_boy/gLinkAdultSwordPommelTex",
                "objects/object_link_boy/gLinkAdultSwordEmblemTex", "objects/gameplay_keep/gHilite1Tex"),
                sword.batches().stream().map(b->b.surface().texture0().split("\\|",2)[0]).toList());
            var vertices=sword.batches().stream().flatMap(b->b.vertices().stream()).toList();
            for(var axis:java.util.List.<java.util.function.ToDoubleFunction<OotArchive.Vertex>>of(OotArchive.Vertex::x,OotArchive.Vertex::y,OotArchive.Vertex::z))
                assertTrue(vertices.stream().mapToDouble(axis).max().orElseThrow()-vertices.stream().mapToDouble(axis).min().orElseThrow()>.01,"sword has depth on every axis, not an icon plane");
            for(var batch:sword.batches()) {
                assertFalse(batch.surface().texture0().contains("Hand")||batch.surface().texture0().contains("Gauntlet"));
                assertTrue(archive.materialPixels(batch).argb().length>0);
            }
            assertEquals(sword,archive.model(knife),"intact Giant's Knife shares the full Biggoron blade, as in native SoH");
            assertEquals("textures/icon_item_static/gItemIconSwordBiggoronTex",knife.icon());
        }
    }
    @Test void brokenGiantsKnifeKeepsItsSeparateOriginalBrokenModel() throws Exception {
        try(OotArchive archive=new OotArchive(directory())) {
            var broken=ItemDefinition.byId(0x33);var mesh=archive.model(broken);
            assertTrue(mesh.original3d());
            assertTrue(broken.displayLists().contains("objects/object_gi_brokensword/gGiBrokenGoronSwordDL"));
            assertNotEquals(archive.model(ItemDefinition.byId(85)),mesh);
            assertTrue(broken.icon().contains("Broken"));
        }
    }
    @Test void masterSwordOmitsLinksHandButKeepsExactSwordMaterialsGeometryAndPlacement() throws Exception {
        try(OotArchive archive=new OotArchive(directory())) {
            var item=ItemDefinition.byId(60);
            var combined=archive.model(new ItemDefinition(item.id(),item.key(),item.name(),item.displayLists(),item.icon()));
            var sword=archive.model(item);
            assertTrue(sword.original3d());
            assertEquals(90,combined.batches().stream().mapToInt(b->b.vertices().size()/3).sum());
            assertEquals(66,sword.batches().stream().mapToInt(b->b.vertices().size()/3).sum());
            assertEquals(combined.batches().subList(0,4),sword.batches(),"blade, pommel, guard and emblem retain every original vertex/UV/material and their normalized hand pose");
            assertEquals(java.util.List.of("objects/gameplay_keep/gHilite1Tex",
                "objects/object_link_boy/gLinkAdultSwordPommelTex", "objects/object_link_boy/gLinkAdultSwordGuardTex",
                "objects/object_link_boy/gLinkAdultSwordEmblemTex"), sword.batches().stream().map(b->b.surface().texture0().split("\\|",2)[0]).toList());
            for(var batch:sword.batches())assertFalse(batch.surface().texture0().contains("Hand")||batch.surface().texture0().contains("Gauntlet"));
        }
    }
}
