package dev.sohcraft.tests;

import com.mojang.blaze3d.vertex.PoseStack;
import com.terraformersmc.modmenu.api.ModMenuApi;
import dev.sohcraft.client.item.*;
import dev.sohcraft.item.*;
import java.lang.reflect.Proxy;
import java.nio.file.*;
import java.util.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.loader.api.FabricLoader;
import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.item.ItemStackRenderState;
import net.minecraft.world.item.*;
import org.joml.Matrix4f;

/** Temporary integration test against the real Minecraft resolver, baked models and mixins. */
public final class MasterSwordProbe implements ClientModInitializer {
    private static boolean checked;
    private static final Path LOG = Path.of("master-sword-report.log");
    private static final ItemViewSettings.Transform FIRST = new ItemViewSettings.Transform(.5f, 1, -2, 3, 31, -53, 79), THIRD = new ItemViewSettings.Transform(1.75f, -4, 5, -6, -47, 103, -139);
    private static void report(String line) { try { Files.writeString(LOG, line + "\n", StandardOpenOption.CREATE, StandardOpenOption.APPEND); } catch(Exception e) { throw new RuntimeException(e); } }
    private static void check(boolean result, String name) { report((result ? "PASS: " : "FAIL: ") + name); if (!result) throw new AssertionError(name); }
    @Override public void onInitializeClient() {
        ClientTickEvents.END_CLIENT_TICK.register(mc -> {
            if (checked || mc.player == null || !dev.sohcraft.client.SkyClient.linked() || InventorySnapshot.read() == null) return;
            checked = true;
            try { run(mc); mc.gui.setScreen(new Gallery()); report("READY: actual Master Sword GUI gallery; Escape returns to held sword"); }
            catch (Throwable error) { report("FAIL: " + error); error.printStackTrace(); }
        });
    }
    private record Captured(ItemStackRenderState state, List<Matrix4f> matrices) {}
    private static List<Matrix4f> capture(ItemStackRenderState state) {
        List<Matrix4f> matrices = new ArrayList<>();
        var collector = (SubmitNodeCollector)Proxy.newProxyInstance(MasterSwordProbe.class.getClassLoader(), new Class[]{SubmitNodeCollector.class}, (proxy, method, args) -> {
            if (method.getName().equals("order")) return proxy;
            if (method.getName().equals("submitCustomGeometry") || method.getName().equals("submitItem")) matrices.add(new Matrix4f(((PoseStack)args[0]).last().pose()));
            return null;
        });
        PoseStack pose = new PoseStack(); state.submit(pose, collector, 15728880, 0, 0);
        if (!pose.last().pose().equals(new Matrix4f(), .000001f)) throw new AssertionError("Item pose leaked into following draws");
        return matrices;
    }
    private static boolean equal(List<Matrix4f> a, List<Matrix4f> b, Matrix4f transform) {
        if (a.size() != b.size() || a.isEmpty()) return false;
        for (int i=0; i<a.size(); i++) if (!new Matrix4f(transform).mul(a.get(i)).equals(b.get(i), .00002f)) return false;
        return true;
    }
    private static ItemStackRenderState state(Minecraft mc, ItemStack stack, ItemDisplayContext context) {
        var state = new ItemStackRenderState(); mc.getItemModelResolver().updateForTopItem(state, stack, context, mc.level, mc.player, 0); return state;
    }
    private static void run(Minecraft mc) throws Exception {
        check(FabricLoader.getInstance().getModContainer("modmenu").orElseThrow().getMetadata().getVersion().getFriendlyString().equals("21.0.0"), "supplied Mod Menu 21.0.0 loads");
        check(FabricLoader.getInstance().getModContainer("placeholder-api").orElseThrow().getMetadata().getVersion().getFriendlyString().equals("3.2.0+26.3"), "supplied Placeholder API resolves once, including Mod Menu nested dependency");
        check(FabricLoader.getInstance().getEntrypoints("modmenu", ModMenuApi.class).stream().anyMatch(api -> api instanceof SoHCraftModMenu), "Mod Menu discovers SoHCraft configuration factory");
        var original = ItemViewConfig.snapshot(); ItemViewConfig.save(new ItemViewSettings());
        var contexts = new ItemDisplayContext[]{ItemDisplayContext.FIRST_PERSON_RIGHT_HAND, ItemDisplayContext.FIRST_PERSON_LEFT_HAND, ItemDisplayContext.THIRD_PERSON_RIGHT_HAND, ItemDisplayContext.THIRD_PERSON_LEFT_HAND, ItemDisplayContext.GUI, ItemDisplayContext.GROUND, ItemDisplayContext.FIXED, ItemDisplayContext.HEAD};
        Map<ItemDisplayContext,List<Captured>> baseline = new LinkedHashMap<>();
        for (var context : contexts) {
            List<Captured> captures = new ArrayList<>();
            for (var item : ItemDefinition.ALL) { var state = state(mc, new ItemStack(ZeldaItems.ITEMS.get(item.id())), context); captures.add(new Captured(state, capture(state))); }
            baseline.put(context, captures);
        }
        var ordinary = state(mc, new ItemStack(Items.DIAMOND_SWORD), ItemDisplayContext.FIRST_PERSON_RIGHT_HAND); var ordinaryBefore = capture(ordinary);
        var edited = new ItemViewSettings();
        for (var item : ItemDefinition.ALL) { edited.set(item.key(), ItemViewSettings.View.FIRST_PERSON, FIRST); edited.set(item.key(), ItemViewSettings.View.THIRD_PERSON, THIRD); }
        ItemViewConfig.save(edited);
        for (var context : contexts) {
            var transform = ItemViewPose.view(context) == ItemViewSettings.View.FIRST_PERSON ? FIRST : ItemViewPose.view(context) == null ? ItemViewSettings.Transform.DEFAULT : THIRD;
            float hand = context.leftHand() ? -1 : 1;
            Matrix4f expected = new Matrix4f().translate(hand * transform.x()/16, transform.y()/16, transform.z()/16)
                .rotateXYZ((float)Math.toRadians(transform.rotationX()), (float)Math.toRadians(hand * transform.rotationY()), (float)Math.toRadians(hand * transform.rotationZ()))
                .scale(transform.scale()); int good = 0;
            for (var previous : baseline.get(context)) if (equal(previous.matrices, capture(previous.state), expected)) good++;
            check(good == 151, "actual cached item dispatch " + context + ": " + good + "/151 correct independent translation/XYZ rotation/scale and balanced pose stack");
        }
        check(equal(ordinaryBefore, capture(ordinary), new Matrix4f()), "ordinary Minecraft item is unchanged");
        var reused = baseline.get(ItemDisplayContext.FIRST_PERSON_RIGHT_HAND).getFirst().state;
        mc.getItemModelResolver().updateForTopItem(reused, new ItemStack(Items.DIAMOND_SWORD), ItemDisplayContext.FIRST_PERSON_RIGHT_HAND, mc.level, mc.player, 0);
        check(equal(ordinaryBefore, capture(reused), new Matrix4f()), "reused render state clears Zelda adjustment for vanilla item");
        ItemViewConfig.load();
        check(ItemViewConfig.get(ItemDefinition.ALL.getFirst().key(), ItemViewSettings.View.THIRD_PERSON).equals(THIRD), "saved view adjustment reloads from actual isolated config");
        var one = ItemDefinition.ALL.get(1); var rotationOnly = new ItemViewSettings();
        rotationOnly.set(one.key(), ItemViewSettings.View.FIRST_PERSON, new ItemViewSettings.Transform(1,0,0,0,90,0,0)); ItemViewConfig.save(rotationOnly);
        var rotationBaseline = baseline.get(ItemDisplayContext.FIRST_PERSON_RIGHT_HAND).get(1);
        check(equal(rotationBaseline.matrices, capture(rotationBaseline.state), new Matrix4f().rotateX((float)Math.toRadians(90))), "rotation-only profile applies at the grip without requiring a size/offset edit");
        ItemViewConfig.save(original);
        var untouched = baseline.get(ItemDisplayContext.FIRST_PERSON_LEFT_HAND).get(1);
        check(equal(untouched.matrices, capture(untouched.state), new Matrix4f()), "reset defaults immediately restores original cached model");
        runBlocking(mc);
        runSword(mc);
        var screen = new SoHCraftModMenu().getModConfigScreenFactory().create(null); mc.gui.setScreen(screen);
        check(screen instanceof ItemViewSettingsScreen && screen.children().size() == 20, "configuration factory builds complete real widgets");
        mc.player.setItemInHand(net.minecraft.world.InteractionHand.MAIN_HAND, new ItemStack(ZeldaItems.ITEMS.get(60)));
        mc.player.setItemInHand(net.minecraft.world.InteractionHand.OFF_HAND, ItemStack.EMPTY);
        report("DONE: real renderer/configuration checks; defaults restored");
    }

    private static final ItemViewSettings.Transform BLOCK_FIRST = new ItemViewSettings.Transform(1.3f,-3,2,5,-71,19,37), BLOCK_THIRD = new ItemViewSettings.Transform(.7f,6,-1,2,29,-89,53);
    private static Matrix4f expected(ItemViewSettings.Transform t, boolean left) {
        float hand=left?-1:1;
        return new Matrix4f().translate(hand*t.x()/16,t.y()/16,t.z()/16)
            .rotateXYZ((float)Math.toRadians(t.rotationX()),(float)Math.toRadians(hand*t.rotationY()),(float)Math.toRadians(hand*t.rotationZ())).scale(t.scale());
    }
    private static net.minecraft.client.renderer.entity.state.ArmedEntityRenderState third(Minecraft mc, net.minecraft.world.entity.LivingEntity player) {
        return (net.minecraft.client.renderer.entity.state.ArmedEntityRenderState)mc.getEntityRenderDispatcher().extractEntity(player,.5f);
    }
    private static net.minecraft.client.renderer.state.level.FirstPersonHandsAndItemsRenderState first(Minecraft mc) {
        var result=new net.minecraft.client.renderer.state.level.FirstPersonHandsAndItemsRenderState();
        for(int i=0;i<8;i++) mc.player.firstPersonHandsAndItems().tick(mc.player);
        mc.player.firstPersonHandsAndItems().extractRenderState(mc.player,.5f,result); return result;
    }
    private static void configure(ItemDefinition shield) throws Exception {
        var settings=new ItemViewSettings();
        settings.set(shield.key(),ItemViewSettings.View.FIRST_PERSON,FIRST); settings.set(shield.key(),ItemViewSettings.View.THIRD_PERSON,THIRD);
        settings.set(shield.key(),ItemViewSettings.View.FIRST_PERSON_BLOCKING,BLOCK_FIRST); settings.set(shield.key(),ItemViewSettings.View.THIRD_PERSON_BLOCKING,BLOCK_THIRD);
        ItemViewConfig.save(settings);
    }
    private static void require(boolean ok,String why) { if(!ok) throw new AssertionError(why); }
    private static void runBlocking(Minecraft mc) throws Exception {
        var original=ItemViewConfig.snapshot();
        var main=mc.player.getMainHandItem().copy(); var off=mc.player.getOffhandItem().copy();
        try {
            for(var shield:ItemDefinition.ALL.stream().filter(ItemDefinition::shield).toList()) {
                for(var hand:net.minecraft.world.InteractionHand.values()) {
                    mc.player.stopUsingItem();
                    mc.player.setItemInHand(net.minecraft.world.InteractionHand.MAIN_HAND,new ItemStack(ZeldaItems.ITEMS.get(shield.id())));
                    mc.player.setItemInHand(net.minecraft.world.InteractionHand.OFF_HAND,new ItemStack(ZeldaItems.ITEMS.get(shield.id())));
                    ItemViewConfig.save(new ItemViewSettings()); mc.player.startUsingItem(hand);
                    require(mc.player.isUsingItem()&&!mc.player.isBlocking(),"Must exercise initial shield raising before damage-block delay");
                    var fp=first(mc); var tp=third(mc,mc.player);
                    var fm=capture(fp.mainHandRenderState); var fo=capture(fp.offHandRenderState);
                    var tr=capture(tp.rightHandItemState); var tl=capture(tp.leftHandItemState);
                    configure(shield); boolean mainActive=hand==net.minecraft.world.InteractionHand.MAIN_HAND;
                    require(equal(fm,capture(fp.mainHandRenderState),expected(mainActive?BLOCK_FIRST:FIRST,false)),"First-person main blocking/held profile");
                    require(equal(fo,capture(fp.offHandRenderState),expected(mainActive?FIRST:BLOCK_FIRST,true)),"First-person offhand blocking/held profile");
                    require(equal(tr,capture(tp.rightHandItemState),expected(mainActive?BLOCK_THIRD:THIRD,false)),"Third-person right blocking/held profile");
                    require(equal(tl,capture(tp.leftHandItemState),expected(mainActive?THIRD:BLOCK_THIRD,true)),"Third-person left blocking/held profile");
                    // Re-extract into the same first-person states after lowering the shield.
                    mc.player.stopUsingItem(); mc.player.firstPersonHandsAndItems().extractRenderState(mc.player,.5f,fp);
                    require(equal(fm,capture(fp.mainHandRenderState),expected(FIRST,false)),"Lowered main state must return to held settings");
                    require(equal(fo,capture(fp.offHandRenderState),expected(FIRST,true)),"Lowered offhand state must return to held settings");
                    var lowered=third(mc,mc.player);
                    require(equal(tr,capture(lowered.rightHandItemState),expected(THIRD,false))&&equal(tl,capture(lowered.leftHandItemState),expected(THIRD,true)),"Lowered third-person state must return to held settings");
                    report("PASS: actual first-person and avatar extraction "+shield.key()+" "+hand+": separate blocking/held views, same shields in both hands, raising delay, lowering and cached state recovery");
                }
            }
            var shield=ItemDefinition.byId(0x40);
            for(var arm:net.minecraft.world.entity.HumanoidArm.values()) for(var hand:net.minecraft.world.InteractionHand.values()) {
                var remote=new TestRemote(mc,arm);
                remote.setItemInHand(net.minecraft.world.InteractionHand.MAIN_HAND,new ItemStack(ZeldaItems.ITEMS.get(shield.id())));
                remote.setItemInHand(net.minecraft.world.InteractionHand.OFF_HAND,new ItemStack(ZeldaItems.ITEMS.get(shield.id())));
                remote.begin(hand); require(remote.isUsingItem()&&remote.getUsedItemHand()==hand,"Remote use metadata");
                ItemViewConfig.save(new ItemViewSettings()); var tp=third(mc,remote); var tr=capture(tp.rightHandItemState); var tl=capture(tp.leftHandItemState);
                configure(shield); boolean rightActive=(hand==net.minecraft.world.InteractionHand.MAIN_HAND)==(arm==net.minecraft.world.entity.HumanoidArm.RIGHT);
                require(equal(tr,capture(tp.rightHandItemState),expected(rightActive?BLOCK_THIRD:THIRD,false))&&equal(tl,capture(tp.leftHandItemState),expected(rightActive?THIRD:BLOCK_THIRD,true)),"Remote physical hand classification");
                for(var context:new ItemDisplayContext[]{ItemDisplayContext.FIRST_PERSON_RIGHT_HAND,ItemDisplayContext.FIRST_PERSON_LEFT_HAND}) {
                    ItemViewConfig.save(new ItemViewSettings()); var st=new ItemStackRenderState();
                    mc.getItemModelResolver().updateForTopItem(st,remote.getMainHandItem().copy(),context,mc.level,remote,0); var before=capture(st); configure(shield);
                    boolean active=context.leftHand()!=rightActive;
                    require(equal(before,capture(st),expected(active?BLOCK_FIRST:FIRST,context.leftHand())),"First-person copied stack left/right owner classification");
                }
                report("PASS: remote-player actual avatar and resolver "+arm+" "+hand+": active physical hand only, copied stack and mirrored axes");
            }
            mc.player.stopUsingItem(); mc.player.setItemInHand(net.minecraft.world.InteractionHand.OFF_HAND,new ItemStack(ZeldaItems.ITEMS.get(0x40))); mc.player.startUsingItem(net.minecraft.world.InteractionHand.OFF_HAND);
            ItemViewConfig.save(new ItemViewSettings()); var st=state(mc,new ItemStack(ZeldaItems.ITEMS.get(0x3f)),ItemDisplayContext.FIRST_PERSON_LEFT_HAND); var before=capture(st);
            var settings=new ItemViewSettings(); settings.set(ItemDefinition.byId(0x3f).key(),ItemViewSettings.View.FIRST_PERSON,FIRST); settings.set(ItemDefinition.byId(0x3f).key(),ItemViewSettings.View.FIRST_PERSON_BLOCKING,BLOCK_FIRST); ItemViewConfig.save(settings);
            check(equal(before,capture(st),expected(FIRST,true)),"old visible shield during item swap uses held settings, not another shield's use pose");
            ItemViewConfig.save(new ItemViewSettings()); st=state(mc,new ItemStack(ZeldaItems.ITEMS.get(0x40)),ItemDisplayContext.FIRST_PERSON_LEFT_HAND); before=capture(st);
            var heldOnly=new ItemViewSettings(); heldOnly.set(shield.key(),ItemViewSettings.View.FIRST_PERSON,FIRST); ItemViewConfig.save(heldOnly);
            check(equal(before,capture(st),new Matrix4f()),"existing held customization does not distort original raised shield when blocking profile is absent");
            ItemViewConfig.save(new ItemViewSettings()); st=state(mc,new ItemStack(ZeldaItems.ITEMS.get(0x40)),ItemDisplayContext.GUI); before=capture(st); configure(shield);
            check(equal(before,capture(st),new Matrix4f()),"inventory icon ignores all profiles while its owner blocks");
            ItemViewConfig.load(); check(ItemViewConfig.get(shield.key(),ItemViewSettings.View.FIRST_PERSON_BLOCKING).equals(BLOCK_FIRST)&&ItemViewConfig.get(shield.key(),ItemViewSettings.View.THIRD_PERSON_BLOCKING).equals(BLOCK_THIRD),"blocking profiles reload independently from disk");
        } finally { mc.player.stopUsingItem(); mc.player.setItemInHand(net.minecraft.world.InteractionHand.MAIN_HAND,main); mc.player.setItemInHand(net.minecraft.world.InteractionHand.OFF_HAND,off); ItemViewConfig.save(original); }
    }
    private static final class TestRemote extends net.minecraft.client.player.RemotePlayer {
        private final net.minecraft.world.entity.HumanoidArm arm;
        TestRemote(Minecraft mc,net.minecraft.world.entity.HumanoidArm arm) { super(mc.level,new com.mojang.authlib.GameProfile(UUID.randomUUID(),"ShieldTest")); this.arm=arm; setId(7000+arm.ordinal()); }
        @Override public net.minecraft.world.entity.HumanoidArm getMainArm(){return arm;}
        void begin(net.minecraft.world.InteractionHand hand) { setLivingEntityFlag(2,hand==net.minecraft.world.InteractionHand.OFF_HAND); setLivingEntityFlag(1,true); }
    }

    private static void runSword(Minecraft mc) throws Exception {
        try(var archive=new OotArchive(Path.of(InventorySnapshot.read().assetDirectory()))) {
            var sword=archive.model(ItemDefinition.byId(60));
            check(sword.original3d()&&sword.batches().size()==4&&sword.batches().stream().mapToInt(b->b.vertices().size()/3).sum()==66,
                "actual local Master Sword contains 66 sword triangles and four original blade/pommel/guard/emblem materials, no Link hand");
            Set<net.minecraft.resources.Identifier> expected=new HashSet<>();
            for(var b:sword.batches())expected.add(net.minecraft.resources.Identifier.fromNamespaceAndPath("sohcraft","oot_runtime/"+Long.toUnsignedString(OotArchive.crc64(b.texture()),16)));
            for(var context:new ItemDisplayContext[]{ItemDisplayContext.GUI,ItemDisplayContext.FIRST_PERSON_RIGHT_HAND,ItemDisplayContext.FIRST_PERSON_LEFT_HAND,ItemDisplayContext.THIRD_PERSON_RIGHT_HAND,ItemDisplayContext.THIRD_PERSON_LEFT_HAND,ItemDisplayContext.GROUND}) {
                Set<net.minecraft.resources.Identifier> drawn=new HashSet<>(); int[] counts={0,0,0}; boolean[] good={true};
                var collector=(SubmitNodeCollector)Proxy.newProxyInstance(MasterSwordProbe.class.getClassLoader(),new Class[]{SubmitNodeCollector.class},(proxy,method,args)->{
                    if(method.getName().equals("order"))return proxy;
                    if(method.getName().equals("submitCustomGeometry")) {
                        counts[0]++;var type=(net.minecraft.client.renderer.rendertype.RenderType)args[1];
                        var setup=((dev.sohcraft.client.mixin.RenderTypeAccessor)type).sohcraft$state();
                        var binding=((dev.sohcraft.client.mixin.RenderSetupAccessor)(Object)setup).sohcraft$textures().get("Sampler0");
                        var texture=((dev.sohcraft.client.mixin.TextureBindingAccessor)binding).sohcraft$location();drawn.add(texture);
                        int flags=OotItemRenderer.nativeFlags(texture);good[0]&=(flags&128)!=0;
                        var buffer=(com.mojang.blaze3d.vertex.VertexConsumer)Proxy.newProxyInstance(MasterSwordProbe.class.getClassLoader(),new Class[]{com.mojang.blaze3d.vertex.VertexConsumer.class},(pr,m,a)->{
                            if(m.getName().equals("addVertex"))counts[1]++;
                            if(m.getName().equals("setUv")){counts[2]++;float u=((Number)a[0]).floatValue(),v=((Number)a[1]).floatValue();good[0]&=Float.isFinite(u)&&Float.isFinite(v)&&u>=0&&u<=1&&v>=0&&v<=1;}
                            return m.getReturnType()==void.class?null:pr;
                        });
                        ((SubmitNodeCollector.CustomGeometryRenderer)args[2]).render(((PoseStack)args[0]).last(),buffer);
                    }
                    return null;
                });
                var item=state(mc,new ItemStack(ZeldaItems.ITEMS.get(60)),context);item.submit(new PoseStack(),collector,15728880,0,0);
                check(good[0]&&counts[0]==4&&counts[1]>=66*4&&counts[1]==counts[2]&&drawn.equals(expected),
                    "actual Master Sword vertex/material dispatch "+context+": exactly four sword passes, finite UVs, no hand/gauntlet passes");
            }
        }
    }
    private static final class Gallery extends net.minecraft.client.gui.screens.Screen {
        Gallery(){super(net.minecraft.network.chat.Component.literal("Master Sword model check"));}
        @Override public boolean isPauseScreen(){return false;}
        @Override public void onClose(){minecraft.gui.setScreen(null);}
        @Override public void extractRenderState(net.minecraft.client.gui.GuiGraphicsExtractor g,int mouseX,int mouseY,float partial) {
            g.fill(0,0,width,height,0xff242b34);
            g.centeredText(font,net.minecraft.network.chat.Component.literal("SoHCraft 0.2.23 - Master Sword without Link's hand"),width/2,12,-1);
            int[] ids={60,59,63};
            for(int i=0;i<ids.length;i++) {
                int x=width/2-216+i*144,y=65;
                for(int row=0;row<12;row++)for(int col=0;col<12;col++)g.fill(x+col*10,y+row*10,x+col*10+10,y+row*10+10,((row+col)&1)==0?0xff60778c:0xff304559);
                g.pose().pushMatrix();g.pose().translate(x+12,y+12);g.pose().scale(6);g.item(new ItemStack(ZeldaItems.ITEMS.get(ids[i])),0,0);g.pose().popMatrix();
                g.text(font,ItemDefinition.byId(ids[i]).name(),x,y+125,-1);
            }
            g.centeredText(font,net.minecraft.network.chat.Component.literal("Escape: inspect the held Master Sword; F5: third person"),width/2,height-25,-1);
        }
    }
}
