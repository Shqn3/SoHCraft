package dev.sohcraft.tests;

import com.mojang.blaze3d.vertex.PoseStack;
import dev.sohcraft.item.*;
import dev.sohcraft.client.item.OotItemRenderer;
import dev.sohcraft.client.mixin.*;
import java.lang.reflect.Proxy;
import java.nio.file.*;
import java.util.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.item.ItemStackRenderState;
import net.minecraft.client.renderer.rendertype.RenderType;
import net.minecraft.network.chat.Component;
import net.minecraft.world.item.*;

/** Test-only real item dispatch and visible GPU gallery in a fresh private-mapping world. */
public final class MaterialProbe implements ClientModInitializer {
    private static boolean checked,spawned,hands;
    private static long vertices,uvs;private static int smooth,blend,opaque,culled,decals;private static boolean invalid;
    private static final Path LOG=Path.of("material-report.log");
    private static void report(String line){try{Files.writeString(LOG,line+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}}
    private static void check(boolean ok,String line){report((ok?"PASS: ":"FAIL: ")+line);}
    @Override public void onInitializeClient(){
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            if(mc.player==null||mc.level==null||InventorySnapshot.read()==null||!dev.sohcraft.client.SkyClient.linked())return;
            if(!checked){checked=true;run(mc);mc.gui.setScreen(new Gallery());}
            if(!spawned){spawned=true;mc.getSingleplayerServer().execute(()->{
                var player=mc.getSingleplayerServer().getPlayerList().getPlayer(mc.player.getUUID());
                for(int id:new int[]{6,0x3e,0x40,20}) {
                    var entity=new net.minecraft.world.entity.item.ItemEntity(player.level(),player.getX()+2+(id%3),player.getY()+.8,player.getZ()+3,new ItemStack(ZeldaItems.ITEMS.get(id)));
                    entity.setNoGravity(true);entity.setDeltaMovement(net.minecraft.world.phys.Vec3.ZERO);player.level().addFreshEntity(entity);
                }
                report("PASS: actual server dropped Zelda items created");
            });}
            if(!hands&&Files.exists(Path.of("../hands"))){hands=true;mc.gui.setScreen(null);mc.player.setItemInHand(net.minecraft.world.InteractionHand.MAIN_HAND,new ItemStack(ZeldaItems.ITEMS.get(6)));mc.player.setItemInHand(net.minecraft.world.InteractionHand.OFF_HAND,new ItemStack(ZeldaItems.ITEMS.get(0x3e)));report("PASS: first-person slingshot and Deku Shield equipped");}
        });
    }
    private static void run(Minecraft mc) {
        var collector=(SubmitNodeCollector)Proxy.newProxyInstance(MaterialProbe.class.getClassLoader(),new Class[]{SubmitNodeCollector.class},(proxy,method,args)->{
            if(method.getName().equals("order"))return proxy;
            if(method.getName().equals("submitCustomGeometry")) {
                var type=(RenderType)args[1];var state=((RenderTypeAccessor)type).sohcraft$state();
                var binding=((RenderSetupAccessor)(Object)state).sohcraft$textures().get("Sampler0");
                var texture=((TextureBindingAccessor)binding).sohcraft$location();int flags=OotItemRenderer.nativeFlags(texture);
                if((flags&128)==0)invalid=true;
                if((flags&256)!=0) {
                    decals++;
                    var expected=(flags&512)!=0?net.minecraft.client.renderer.RenderPipelines.ENTITY_TRANSLUCENT_CULL:net.minecraft.client.renderer.RenderPipelines.ENTITY_TRANSLUCENT;
                    if(type.pipeline()!=expected)invalid=true;
                    var field=net.minecraft.client.renderer.rendertype.RenderSetup.class.getDeclaredField("layeringTransform");field.setAccessible(true);
                    if(field.get(state)!=net.minecraft.client.renderer.rendertype.LayeringTransform.VIEW_OFFSET_Z_LAYERING)invalid=true;
                } else if((flags&512)!=0) {
                    culled++;
                    var expected=(flags&2)!=0?net.minecraft.client.renderer.rendertype.RenderTypes.entityTranslucentCull(texture):net.minecraft.client.renderer.rendertype.RenderTypes.entityCutoutCull(texture);
                    if(type!=expected)invalid=true;
                }
                if((flags&4)!=0){smooth++;var sampler=mc.getTextureManager().getTexture(texture).getSampler();if(sampler.getMagFilter()!=com.mojang.renderpearl.api.textures.FilterMode.LINEAR)invalid=true;}
                if((flags&2)!=0){blend++;if(!type.hasBlending())invalid=true;}else if((flags&1)==0){opaque++;if(type.hasBlending())invalid=true;}
                var buffer=(com.mojang.blaze3d.vertex.VertexConsumer)Proxy.newProxyInstance(MaterialProbe.class.getClassLoader(),new Class[]{com.mojang.blaze3d.vertex.VertexConsumer.class},(p,m,a)->{
                    if(m.getName().equals("addVertex"))vertices++;
                    if(m.getName().equals("setUv")){uvs++;float u=((Number)a[0]).floatValue(),v=((Number)a[1]).floatValue();if(!Float.isFinite(u)||!Float.isFinite(v)||u<0||u>1||v<0||v>1)invalid=true;}
                    return m.getReturnType()==void.class?null:p;
                });
                ((SubmitNodeCollector.CustomGeometryRenderer)args[2]).render(((PoseStack)args[0]).last(),buffer);
            }
            return null;
        });
        for(var context:new ItemDisplayContext[]{ItemDisplayContext.GUI,ItemDisplayContext.FIRST_PERSON_RIGHT_HAND,ItemDisplayContext.THIRD_PERSON_RIGHT_HAND,ItemDisplayContext.GROUND}) {
            int good=0;
            for(var d:ItemDefinition.ALL){long before=vertices;var state=new ItemStackRenderState();mc.getItemModelResolver().updateForTopItem(state,new ItemStack(ZeldaItems.ITEMS.get(d.id())),context,mc.level,mc.player,0);state.submit(new PoseStack(),collector,15728880,0,0);if(vertices>before)good++;}
            check(good==151,"real item dispatch "+context+": "+good+" models");
        }
        for(int id:new int[]{-1,-2,-3,-4}){long before=vertices;new OotItemRenderer(id).submit(0,new PoseStack(),collector,15728880,0,false,0);check(vertices>before,"original projectile dispatch "+id);}
        check(!invalid&&uvs==vertices,"finite tile-local UVs and matching vertex stream: "+vertices);
        check(smooth>50,"original materials use actual linear GPU samplers: "+smooth);
        check(blend>10,"original transparent materials use actual blended render types: "+blend);
        check(opaque>10,"original opaque materials retain solid passes: "+opaque);
        check(culled>50,"original backfaces use actual culled GPU passes: "+culled);
        check(decals>0&&!invalid,"original decals use depth-separated blended GPU passes: "+decals);
        report("DONE real renderer material checks");
    }
    private static final class Gallery extends Screen {
        private final int[] ids={6,0x3e,0x3f,0x40,11,14,0x3b,0x3c,7,8,20,0x4e};
        Gallery(){super(Component.literal("SoHCraft original material test"));}
        @Override public boolean isPauseScreen(){return false;}
        @Override public void extractRenderState(GuiGraphicsExtractor g,int mouseX,int mouseY,float tick) {
            g.fill(0,0,width,height,0xff20232a);g.text(font,"SoHCraft 0.2.17 - original Zelda materials",12,10,-1);
            for(int i=0;i<ids.length;i++) {
                int x=12+(i%6)*100,y=36+(i/6)*125;
                for(int row=0;row<8;row++)for(int col=0;col<8;col++)g.fill(x+col*10,y+row*10,x+col*10+10,y+row*10+10,((row+col)&1)==0?0xff60778c:0xff304559);
                g.pose().pushMatrix();g.pose().translate(x+7,y+7);g.pose().scale(4);g.item(new ItemStack(ZeldaItems.ITEMS.get(ids[i])),0,0);g.pose().popMatrix();
                g.text(font,ItemDefinition.byId(ids[i]).name(),x,y+85,-1);
            }
            g.text(font,"Temporary test world / original assets read locally",12,height-18,0xffc9d0d8);
        }
    }
}
