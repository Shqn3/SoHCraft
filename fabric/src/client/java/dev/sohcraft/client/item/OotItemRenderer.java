package dev.sohcraft.client.item;

import com.mojang.blaze3d.platform.NativeImage;
import com.mojang.blaze3d.vertex.PoseStack;
import com.mojang.blaze3d.systems.RenderSystem;
import com.mojang.renderpearl.api.textures.FilterMode;
import com.mojang.serialization.MapCodec;
import com.mojang.serialization.codecs.RecordCodecBuilder;
import dev.sohcraft.SoHCraft;
import dev.sohcraft.item.*;
import java.nio.file.Path;
import java.util.*;
import java.util.function.Consumer;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.rendertype.RenderTypes;
import net.minecraft.client.renderer.special.SpecialModelRenderer;
import net.minecraft.client.renderer.special.SpecialModelRenderers;
import net.minecraft.client.renderer.texture.DynamicTexture;
import net.minecraft.resources.Identifier;
import net.minecraft.world.item.ItemStack;
import org.joml.Vector3f;
import org.joml.Vector3fc;
import org.joml.Matrix3f;

/** Original triangular meshes render in hands, inventory, third person and dropped-item views. */
public final class OotItemRenderer implements SpecialModelRenderer<Integer> {
    /** Native capture runs after GPU rendering, when RenderSystem's view stack is restored. */
    public interface ReflectionView { Matrix3f reflectionView(); }
    public record Unbaked(int item) implements SpecialModelRenderer.Unbaked<Integer> {
        public static final MapCodec<Unbaked> CODEC=RecordCodecBuilder.mapCodec(i->i.group(
            com.mojang.serialization.Codec.INT.fieldOf("item").forGetter(Unbaked::item)).apply(i,Unbaked::new));
        @Override public SpecialModelRenderer<Integer> bake(BakingContext context){return new OotItemRenderer(item);}
        @Override public MapCodec<Unbaked> type(){return CODEC;}
    }
    private record ReadyBatch(Identifier texture,OotArchive.Batch geometry,List<OotArchive.Vertex> fixed) {}
    private static final Map<Integer,List<ReadyBatch>> MODELS=new HashMap<>();
    private static final Map<String,Identifier> TEXTURES=new HashMap<>();
    private static final Map<Identifier,Integer> NATIVE_FLAGS=new HashMap<>();
    private static final Map<Identifier,net.minecraft.client.renderer.rendertype.RenderType> DECALS=new HashMap<>();
    private static OotArchive archive;
    private static String directory="";
    private static long retry;
    private final int item;
    public OotItemRenderer(int item){this.item=item;}
    public static void init(){SpecialModelRenderers.ID_MAPPER.put(Identifier.fromNamespaceAndPath("sohcraft","oot"),Unbaked.CODEC);}
    @Override public Integer extractArgument(ItemStack stack){return item;}
    @Override public void getExtents(Consumer<Vector3fc> bounds){bounds.accept(new Vector3f(0,0,0));bounds.accept(new Vector3f(1,1,1));}
    private static boolean open() {
        InventorySnapshot state=InventorySnapshot.read();if(state==null||state.assetDirectory().isBlank())return archive!=null;
        if(archive!=null && state.assetDirectory().equals(directory))return true;
        if(System.currentTimeMillis()<retry)return false;retry=System.currentTimeMillis()+5000;
        try {
            if(archive!=null)archive.close();archive=new OotArchive(Path.of(state.assetDirectory()));directory=state.assetDirectory();MODELS.clear();
            for(Identifier id:TEXTURES.values())Minecraft.getInstance().getTextureManager().release(id);TEXTURES.clear();NATIVE_FLAGS.clear();DECALS.clear();
            SoHCraft.LOG.info("SoHCraft: original Zelda item models use local archives in {}",directory);return true;
        } catch(Exception e){archive=null;SoHCraft.LOG.warn("SoHCraft: cannot open local Zelda assets: {}",e.toString());return false;}
    }
    /** -1 marks an ordinary Minecraft texture; bits match protocol RenVertex flags. */
    public static int nativeFlags(Identifier texture){return NATIVE_FLAGS.getOrDefault(texture,-1);}
    private static final class LocalTexture extends DynamicTexture {
        LocalTexture(String name,NativeImage pixels,boolean filtered){super(()->name,pixels);sampler=RenderSystem.getSamplerCache().getClampToEdge(filtered?FilterMode.LINEAR:FilterMode.NEAREST);}
    }
    private static Identifier texture(OotArchive.Batch batch) throws Exception {
        String path=batch.texture();
        Identifier found=TEXTURES.get(path);if(found!=null)return found;
        OotArchive.Pixels pixels=archive.materialPixels(batch);
        NativeImage image=new NativeImage(pixels.width(),pixels.height(),false);
        for(int y=0;y<pixels.height();y++)for(int x=0;x<pixels.width();x++)image.setPixel(x,y,pixels.argb()[x+y*pixels.width()]);
        Identifier id=Identifier.fromNamespaceAndPath("sohcraft","oot_runtime/"+Long.toUnsignedString(OotArchive.crc64(path),16));
        var surface=batch.surface();boolean filtered=surface!=null&&surface.filtered();
        int alpha=surface==null?1:switch(surface.alpha()){case OPAQUE->0;case CUTOUT->1;case BLEND->2;};
        NATIVE_FLAGS.put(id,alpha|(filtered?4:0)|8|(7<<4)|128|(surface!=null&&surface.decal()?256:0)|(surface!=null&&surface.cullBack()?512:0));
        Minecraft.getInstance().getTextureManager().register(id,new LocalTexture("Local Zelda material",image,filtered));TEXTURES.put(path,id);return id;
    }
    private static List<ReadyBatch> model(int item) {
        if(!open())return List.of();List<ReadyBatch> known=MODELS.get(item);if(known!=null)return known;
        List<ReadyBatch> ready=new ArrayList<>();ItemDefinition def=item==-1?new ItemDefinition(-1,"projectile_arrow","OoT arrow",List.of("objects/gameplay_keep/gArrowNearDL"),""):
            item==-2?new ItemDefinition(-2,"projectile_seed","Deku seed",List.of("objects/gameplay_keep/gEffSparklesDL"),""):
            item==-3?new ItemDefinition(-3,"projectile_hook","Hookshot tip",List.of("objects/object_link_boy/gLinkAdultHookshotTipDL"),""):
            item==-4?new ItemDefinition(-4,"projectile_boomerang","Boomerang",List.of("objects/gameplay_keep/gBoomerangDL"),""):ItemDefinition.byId(item);if(def==null)return List.of();
        try { OotArchive.Mesh mesh=archive.model(def);for(OotArchive.Batch batch:mesh.batches()) {
            var fixed=batch.vertices().stream().anyMatch(v->v.texGen()!=0)?null:List.copyOf(OotGeometry.posed(batch,v->new float[]{0,0}));
            ready.add(new ReadyBatch(texture(batch),batch,fixed));
        } }
        catch(Exception e){SoHCraft.LOG.warn("SoHCraft: original model {} could not load: {}",def.name(),e.toString());}
        ready=List.copyOf(ready);MODELS.put(item,ready);return ready;
    }
    @Override public void submit(Integer argument,PoseStack pose,SubmitNodeCollector collector,int light,int overlay,boolean foil,int outline) {
        Matrix3f view=collector instanceof ReflectionView capture?capture.reflectionView():new Matrix3f(RenderSystem.getModelViewMatrixCopy());
        for(ReadyBatch batch:model(item)) {
            var surface=batch.geometry.surface();
            boolean cull=surface!=null&&surface.cullBack();
            var type=surface!=null&&surface.decal()?DECALS.computeIfAbsent(batch.texture,id->
                net.minecraft.client.renderer.rendertype.RenderType.create("sohcraft_original_decal",
                    net.minecraft.client.renderer.rendertype.RenderSetup.builder(cull?net.minecraft.client.renderer.RenderPipelines.ENTITY_TRANSLUCENT_CULL:net.minecraft.client.renderer.RenderPipelines.ENTITY_TRANSLUCENT)
                        .setOitPipelines(cull?net.minecraft.client.renderer.RenderPipelines.OIT_ENTITY_CULL:net.minecraft.client.renderer.RenderPipelines.OIT_ENTITY)
                        .withTexture("Sampler0",id).useLightmap().useOverlay().sortOnUpload()
                        .setLayeringTransform(net.minecraft.client.renderer.rendertype.LayeringTransform.VIEW_OFFSET_Z_LAYERING)
                        .createRenderSetup())):
                surface!=null&&surface.alpha()==OotMaterial.Alpha.BLEND?(cull?RenderTypes.entityTranslucentCull(batch.texture):RenderTypes.entityTranslucent(batch.texture)):
                cull?RenderTypes.entityCutoutCull(batch.texture):RenderTypes.entityCutout(batch.texture);
            collector.submitCustomGeometry(pose,type, (p,buffer)->{
            Matrix3f normalMatrix=new Matrix3f(view).mul(p.normal());
            List<OotArchive.Vertex> vertices=batch.fixed!=null?batch.fixed:OotGeometry.posed(batch.geometry,v->{
                Vector3f n=normalMatrix.transform(new Vector3f(v.nx(),v.ny(),v.nz()));
                if(n.lengthSquared()>1e-8f)n.normalize();
                return new float[]{n.x,n.y};
            });
            // Minecraft consumes quads; a repeated third vertex preserves each original triangle.
            for(int i=0;i+2<vertices.size();i+=3)for(int k:new int[]{0,1,2,2}) {
                OotArchive.Vertex v=vertices.get(i+k);
                buffer.addVertex(p,v.x(),v.y(),v.z()).setColor(v.color()).setUv(v.u(),v.v())
                    .setOverlay(overlay).setLight(light).setNormal(p,v.nx(),v.ny(),v.nz());
            }
            });
        }
    }
}
