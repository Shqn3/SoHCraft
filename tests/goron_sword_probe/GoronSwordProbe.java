package dev.sohcraft.tests;

import com.mojang.blaze3d.vertex.PoseStack;
import dev.sohcraft.client.item.*;
import dev.sohcraft.item.*;
import java.lang.reflect.Proxy;
import java.nio.file.*;
import java.util.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.item.ItemStackRenderState;
import net.minecraft.world.item.*;

/** Temporary integration test against the real Minecraft resolver, baked models and mixins. */
public final class GoronSwordProbe implements ClientModInitializer {
    private static boolean checked;
    private static final Path LOG = Path.of("goron-sword-report.log");
    private static void report(String line) { try { Files.writeString(LOG, line + "\n", StandardOpenOption.CREATE, StandardOpenOption.APPEND); } catch(Exception e) { throw new RuntimeException(e); } }
    private static void check(boolean result, String name) { report((result ? "PASS: " : "FAIL: ") + name); if (!result) throw new AssertionError(name); }
    @Override public void onInitializeClient() {
        ClientTickEvents.END_CLIENT_TICK.register(mc -> {
            if (checked || mc.player == null || !dev.sohcraft.client.SkyClient.linked() || InventorySnapshot.read() == null) return;
            checked = true;
            try { run(mc); mc.gui.setScreen(new Gallery()); report("READY: actual intact/broken Goron sword GUI gallery"); }
            catch (Throwable error) { report("FAIL: " + error); error.printStackTrace(); }
        });
    }
    private static ItemStackRenderState state(Minecraft mc, ItemStack stack, ItemDisplayContext context) {
        var state = new ItemStackRenderState(); mc.getItemModelResolver().updateForTopItem(state, stack, context, mc.level, mc.player, 0); return state;
    }
    private static void run(Minecraft mc) throws Exception {
        try(var archive=new OotArchive(Path.of(InventorySnapshot.read().assetDirectory()))) {
            for(int id:new int[]{61,85,0x33}) {
            var definition=ItemDefinition.byId(id);var sword=archive.model(definition);
            int triangles=sword.batches().stream().mapToInt(b->b.vertices().size()/3).sum();int materials=sword.batches().size();
            check(sword.original3d()&&(id==0x33 ? triangles>2 : materials==3&&triangles==40),
                "actual local "+definition.name()+": original 3D model, "+triangles+" triangles / "+materials+" materials");
            Set<net.minecraft.resources.Identifier> expected=new HashSet<>();
            for(var b:sword.batches())expected.add(net.minecraft.resources.Identifier.fromNamespaceAndPath("sohcraft","oot_runtime/"+Long.toUnsignedString(OotArchive.crc64(b.texture()),16)));
            for(var context:new ItemDisplayContext[]{ItemDisplayContext.GUI,ItemDisplayContext.FIRST_PERSON_RIGHT_HAND,ItemDisplayContext.FIRST_PERSON_LEFT_HAND,ItemDisplayContext.THIRD_PERSON_RIGHT_HAND,ItemDisplayContext.THIRD_PERSON_LEFT_HAND,ItemDisplayContext.GROUND,ItemDisplayContext.FIXED,ItemDisplayContext.HEAD}) {
                Set<net.minecraft.resources.Identifier> drawn=new HashSet<>(); int[] counts={0,0,0}; boolean[] good={true};
                var collector=(SubmitNodeCollector)Proxy.newProxyInstance(GoronSwordProbe.class.getClassLoader(),new Class[]{SubmitNodeCollector.class},(proxy,method,args)->{
                    if(method.getName().equals("order"))return proxy;
                    if(method.getName().equals("submitCustomGeometry")) {
                        counts[0]++;var type=(net.minecraft.client.renderer.rendertype.RenderType)args[1];
                        var setup=((dev.sohcraft.client.mixin.RenderTypeAccessor)type).sohcraft$state();
                        var binding=((dev.sohcraft.client.mixin.RenderSetupAccessor)(Object)setup).sohcraft$textures().get("Sampler0");
                        var texture=((dev.sohcraft.client.mixin.TextureBindingAccessor)binding).sohcraft$location();drawn.add(texture);
                        int flags=OotItemRenderer.nativeFlags(texture);good[0]&=(flags&128)!=0;
                        var buffer=(com.mojang.blaze3d.vertex.VertexConsumer)Proxy.newProxyInstance(GoronSwordProbe.class.getClassLoader(),new Class[]{com.mojang.blaze3d.vertex.VertexConsumer.class},(pr,m,a)->{
                            if(m.getName().equals("addVertex"))counts[1]++;
                            if(m.getName().equals("setUv")){counts[2]++;float u=((Number)a[0]).floatValue(),v=((Number)a[1]).floatValue();good[0]&=Float.isFinite(u)&&Float.isFinite(v)&&u>=0&&u<=1&&v>=0&&v<=1;}
                            return m.getReturnType()==void.class?null:pr;
                        });
                        ((SubmitNodeCollector.CustomGeometryRenderer)args[2]).render(((PoseStack)args[0]).last(),buffer);
                    }
                    return null;
                });
                var item=state(mc,new ItemStack(ZeldaItems.ITEMS.get(id)),context);item.submit(new PoseStack(),collector,15728880,0,0);
                check(good[0]&&counts[0]==materials&&counts[1]>=triangles*4&&counts[1]==counts[2]&&drawn.equals(expected),
                    "actual "+definition.name()+" vertex/material dispatch "+context+": original sword passes and finite UVs");
            }
            }
            report("DONE Goron sword rendering");
        }
    }
    private static final class Gallery extends net.minecraft.client.gui.screens.Screen {
        Gallery(){super(net.minecraft.network.chat.Component.literal("Goron sword model check"));}
        @Override public boolean isPauseScreen(){return false;}
        @Override public void onClose(){minecraft.gui.setScreen(null);}
        @Override public void extractRenderState(net.minecraft.client.gui.GuiGraphicsExtractor g,int mouseX,int mouseY,float partial) {
            g.fill(0,0,width,height,0xff242b34);
            g.centeredText(font,net.minecraft.network.chat.Component.literal("SoHCraft 0.2.35 - original 3D Goron swords"),width/2,12,-1);
            int[] ids={61,85,0x33};
            for(int i=0;i<ids.length;i++) {
                int x=width/2-216+i*144,y=65;
                for(int row=0;row<12;row++)for(int col=0;col<12;col++)g.fill(x+col*10,y+row*10,x+col*10+10,y+row*10+10,((row+col)&1)==0?0xff60778c:0xff304559);
                g.pose().pushMatrix();g.pose().translate(x+12,y+12);g.pose().scale(6);g.item(new ItemStack(ZeldaItems.ITEMS.get(ids[i])),0,0);g.pose().popMatrix();
                g.text(font,ItemDefinition.byId(ids[i]).name(),x,y+125,-1);
            }
            g.centeredText(font,net.minecraft.network.chat.Component.literal("Intact Biggoron / intact Giant knife / broken trade item"),width/2,height-25,-1);
        }
    }
}
