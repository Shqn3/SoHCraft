package dev.sohcraft.tests;

import com.mojang.blaze3d.vertex.PoseStack;
import dev.sohcraft.item.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.item.ItemStackRenderState;
import net.minecraft.world.item.ItemDisplayContext;
import net.minecraft.world.item.ItemStack;
import java.lang.reflect.Proxy;
import java.nio.file.*;

/** Separate test-only mod. Exercises vanilla item-model dispatch in a real authenticated client. */
public class ItemProbe implements ClientModInitializer {
    private boolean initialized,rendered,phase1,phase2,phase3,weapons,edges;
    private int ticks;
    private long vertices;
    private int secondTicks,thirdTicks;
    private boolean vaultSeen,vaultRestored;
    private int vaultSamples,vaultRestoreTicks;
    private net.minecraft.world.entity.monster.zombie.Zombie target;
    private ZeldaArrow boomerang;
    private int combatTicks;
    private final java.util.Set<Integer> scalePhases=new java.util.HashSet<>();
    private void report(String text) {
        try{Files.writeString(Path.of(System.getProperty("sohcraft.items.report","sohcraft-item-probe.log")),text+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}
        catch(Exception e){throw new RuntimeException(e);}
    }
    @Override public void onInitializeClient() {
        net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents.END_SERVER_TICK.register(server->{
            if(target==null)return;
            if(++combatTicks==15) {
                report(target.getHealth()<target.getMaxHealth()?"PASS real Minecraft mob receives seed projectile damage":"FAIL Minecraft projectile damage");
                var player=server.getPlayerList().getPlayers().getFirst();
                boomerang=new ZeldaArrow(player.level(),player,new ItemStack(ZeldaItems.ITEMS.get(14)),14);
                boomerang.shootFromRotation(player,0,0,0,1.4f,0);player.level().addFreshEntity(boomerang);
            }
            if(combatTicks==60) {
                report(boomerang.isRemoved()?"PASS Minecraft boomerang returns and despawns":"FAIL boomerang return");target.discard();target=null;
            }
        });
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            InventorySnapshot inv=InventorySnapshot.read();if(inv==null||mc.player==null||mc.getSingleplayerServer()==null)return;
            if(!initialized){initialized=true;mc.getSingleplayerServer().execute(()->{var player=mc.getSingleplayerServer().getPlayerList().getPlayer(mc.player.getUUID());if(player!=null){player.getInventory().clearContent();player.getInventory().setItem(8,new ItemStack(net.minecraft.world.item.Items.COBBLESTONE,11));player.getInventory().setItem(9,new ItemStack(ZeldaItems.ITEMS.get(132),3));player.getInventory().setItem(10,new ItemStack(ZeldaItems.ITEMS.get(118)));}});report("client ready");}
            if(++ticks<30)return;
            if(!edges){edges=true;checkEdges(mc);}
            var sky=dev.sohcraft.client.SkyClient.sky();
            if(sky.nativeVaulting()) {
                if(++vaultSamples==5) {
                    vaultSeen=true;var p=mc.player;
                    double scale=dev.sohcraft.player.LinkPlayerScale.forAge(inv.age());
                    report(p.getPose()==net.minecraft.world.entity.Pose.CROUCHING&&near(p.getBbHeight(),1.5*scale)&&
                           Math.abs(p.getY()-sky.y)<0.1&&Math.abs(p.getZ()-sky.z)<0.1
                           ?"PASS Minecraft client follows vault position with scaled crouched pose":"FAIL vault client pose/position");
                    mc.getSingleplayerServer().execute(()->{
                        var sp=mc.getSingleplayerServer().getPlayerList().getPlayer(p.getUUID());
                        report(sp!=null&&sp.getPose()==net.minecraft.world.entity.Pose.CROUCHING&&near(sp.getBbHeight(),1.5*scale)
                               ?"PASS Minecraft server uses scaled vault pose":"FAIL vault server pose");
                    });
                }
            } else if(vaultSeen&&!sky.nativePlayer()&&!vaultRestored&&++vaultRestoreTicks>=5) {
                vaultRestored=true;var p=mc.player;
                report(p.getPose()==net.minecraft.world.entity.Pose.STANDING&&near(p.getBbHeight(),1.8*dev.sohcraft.player.LinkPlayerScale.forAge(inv.age()))
                       ?"PASS vault handoff restores normal Minecraft pose":"FAIL vault pose handoff");
            }
            if(!scalePhases.contains(inv.revision())&&++scaleTicks>5){
                scalePhases.add(inv.revision());scaleTicks=0;
                var p=mc.player;double scale=dev.sohcraft.player.LinkPlayerScale.forAge(inv.age());
                var state=(net.minecraft.client.renderer.entity.state.LivingEntityRenderState)mc.getEntityRenderDispatcher().extractEntity(p,1);
                double height=inv.age()==1?1.1:1.7;
                boolean body=near(p.getBbHeight(),height)&&near(p.getBbWidth(),0.6*scale)&&near(p.getEyeHeight(),1.62*scale);
                boolean poses=near(p.getDimensions(net.minecraft.world.entity.Pose.CROUCHING).height(),1.5*scale)
                    &&near(p.getDimensions(net.minecraft.world.entity.Pose.SWIMMING).height(),0.6*scale);
                report(body&&poses&&near(state.scale,scale)?"PASS age scale client body, hitbox, eye and poses phase "+inv.revision():"FAIL age client phase "+inv.revision()+" scale="+p.getScale()+" height="+p.getBbHeight()+" width="+p.getBbWidth()+" eye="+p.getEyeHeight()+" render="+state.scale);
                int phase=inv.revision();mc.getSingleplayerServer().execute(()->{
                    var serverPlayer=mc.getSingleplayerServer().getPlayerList().getPlayer(p.getUUID());
                    report(serverPlayer!=null&&near(serverPlayer.getBbHeight(),height)&&near(serverPlayer.getEyeHeight(),1.62*scale)?"PASS age scale server dimensions phase "+phase:"FAIL age server phase "+phase);
                    if(phase==3&&serverPlayer!=null){
                        var a=serverPlayer.getAttribute(net.minecraft.world.entity.ai.attributes.Attributes.SCALE);
                        a.addTransientModifier(new net.minecraft.world.entity.ai.attributes.AttributeModifier(net.minecraft.resources.Identifier.fromNamespaceAndPath("sohcraft_test","other_scale"),0.25,net.minecraft.world.entity.ai.attributes.AttributeModifier.Operation.ADD_MULTIPLIED_TOTAL));
                        dev.sohcraft.player.LinkPlayerScale.sync(serverPlayer);
                        report(near(serverPlayer.getScale(),scale*1.25)?"PASS age scale preserves other modifiers":"FAIL other scale modifier");
                        report(!a.getPermanentModifiers().stream().anyMatch(m->m.id().equals(dev.sohcraft.player.LinkPlayerScale.MODIFIER))?"PASS age scale is transient":"FAIL age scale saved permanently");
                        a.removeModifier(net.minecraft.resources.Identifier.fromNamespaceAndPath("sohcraft_test","other_scale"));
                        serverPlayer.refreshDimensions();
                    }
                });
            }
            if(!rendered){rendered=true;
                SubmitNodeCollector collector=(SubmitNodeCollector)Proxy.newProxyInstance(ItemProbe.class.getClassLoader(),new Class[]{SubmitNodeCollector.class},(proxy,method,args)->{
                    if(method.getName().equals("order"))return proxy;
                    if(method.getName().equals("submitCustomGeometry")){
                        var buffer=(com.mojang.blaze3d.vertex.VertexConsumer)Proxy.newProxyInstance(ItemProbe.class.getClassLoader(),new Class[]{com.mojang.blaze3d.vertex.VertexConsumer.class},(p,m,a)->{
                            if(m.getName().equals("addVertex"))vertices++;
                            return m.getReturnType()==void.class?null:p;
                        });
                        ((SubmitNodeCollector.CustomGeometryRenderer)args[2]).render(((PoseStack)args[0]).last(),buffer);
                    }
                    return null;
                });
                int good=0;
                for(ItemDefinition d:ItemDefinition.ALL){long before=vertices;var state=new ItemStackRenderState();
                    mc.getItemModelResolver().updateForTopItem(state,new ItemStack(ZeldaItems.ITEMS.get(d.id())),ItemDisplayContext.GUI,mc.level,mc.player,0);
                    state.submit(new PoseStack(),collector,15728880,0,0);
                    if(vertices>before)good++;else report("FAIL empty real item model "+d.name());
                }
                report("real Minecraft item dispatch: models="+good+", vertices="+vertices);
                if(good!=151)report("FAIL catalog rendering");
                for(int id:new int[]{-1,-2,-3,-4}){long before=vertices;new dev.sohcraft.client.item.OotItemRenderer(id).submit(0,new PoseStack(),collector,15728880,0,false,0);report(vertices>before?"PASS original projectile model "+id:"FAIL projectile model "+id);}
            }
            var inventory=mc.player.getInventory();var mirrored=new java.util.HashSet<Integer>();int hooks=0,booms=0;
            for(int i=0;i<inventory.getContainerSize();i++){var stack=inventory.getItem(i);if(stack.getItem() instanceof ZeldaItem z){mirrored.add(z.definition.id());if(z.definition.id()==10)hooks+=stack.getCount();if(z.definition.id()==14)booms+=stack.getCount();}}
            boolean preserved=inventory.getItem(8).is(net.minecraft.world.item.Items.COBBLESTONE)&&inventory.getItem(8).getCount()==11;
            if(inv.revision()==1&&!phase1){phase1=true;report(mirrored.equals(java.util.Set.of(59,6,10,14,63))&&preserved?"PASS equipped-only loadout and ordinary inventory preservation":"FAIL initial loadout "+mirrored);}
            if(inv.revision()==2&&!phase2&&++secondTicks>5){phase2=true;report(hooks==1&&booms==0&&mirrored.equals(java.util.Set.of(59,6,10,3,64))&&preserved?"PASS native button and shield replacement":"FAIL inventory phase 2 "+mirrored+" hooks="+hooks+", booms="+booms);}
            if(inv.revision()==3&&!phase3&&++thirdTicks>5){phase3=true;report(hooks==0&&booms==0&&mirrored.equals(java.util.Set.of(59))&&preserved?"PASS save-session equipped loadout":"FAIL inventory phase 3 "+mirrored);report("DONE");}
            if(!weapons&&inv.revision()==1){weapons=true;mc.getSingleplayerServer().execute(()->{
                var player=mc.getSingleplayerServer().getPlayerList().getPlayer(mc.player.getUUID());if(player==null)return;
                var sword=new ItemStack(ZeldaItems.ITEMS.get(59));report(sword.is(net.minecraft.tags.ItemTags.SWORDS)?"PASS vanilla sword tag":"FAIL sword tag");
                var shield=new ItemStack(ZeldaItems.ITEMS.get(63));var blocks=shield.get(net.minecraft.core.component.DataComponents.BLOCKS_ATTACKS);
                report(blocks!=null&&blocks.blockDelaySeconds()==0.25f?"PASS vanilla shield blocking delay":"FAIL shield component");
                var seed=new ItemStack(ZeldaItems.ITEMS.get(6));var bow=(ZeldaBowItem)seed.getItem();
                int before=player.level().getEntitiesOfClass(ZeldaArrow.class,player.getBoundingBox().inflate(20)).size();
                boolean early=bow.releaseUsing(seed,player.level(),player,71999);
                boolean full=bow.releaseUsing(seed,player.level(),player,71980);
                var arrows=player.level().getEntitiesOfClass(ZeldaArrow.class,player.getBoundingBox().inflate(20));
                report(!early&&full&&arrows.size()==before+1&&arrows.stream().anyMatch(a->a.itemId()==6&&a.getDeltaMovement().length()>2.9&&a.isCritArrow())?"PASS Minecraft slingshot charge, speed, critical shot and seed entity":"FAIL bow mechanics");
                target=new net.minecraft.world.entity.monster.zombie.Zombie(net.minecraft.world.entity.EntityTypes.ZOMBIE,player.level());target.setNoAi(true);target.setNoGravity(true);target.setPos(player.getX(),player.getY(),player.getZ()+5);player.level().addFreshEntity(target);
                arrows.getLast().setDeltaMovement(new net.minecraft.world.phys.Vec3(0,0,3));
            });}
        });
    }
    private int scaleTicks;
    private void checkEdges(net.minecraft.client.Minecraft mc) {
        var p=mc.player;var position=p.position();var velocity=p.getDeltaMovement();
        var input=p.input.keyPresses;var pose=p.getPose();boolean ground=p.onGround();
        double fall=p.fallDistance;boolean flying=p.getAbilities().flying;
        var block=new net.minecraft.core.BlockPos(132,10,100);var oldBlock=mc.level.getBlockState(block);
        try {
            p.getAbilities().flying=false;p.setPose(net.minecraft.world.entity.Pose.CROUCHING);
            p.input.keyPresses=new net.minecraft.world.entity.player.Input(false,false,false,false,false,true,false);
            p.setPos(127.8,10,100);p.setOnGround(true);p.fallDistance=0;
            for(int i=0;i<60;i++)p.move(net.minecraft.world.entity.MoverType.SELF,new net.minecraft.world.phys.Vec3(.1,-.0784,0));
            report(p.getX()>127.8&&p.getX()<=128.151&&near(p.getY(),10)?"PASS crouch stops at native floor edge without freezing":"FAIL native crouch edge x="+p.getX()+" y="+p.getY());
            p.setPos(127.8,10,127.8);p.setOnGround(true);p.fallDistance=0;
            for(int i=0;i<60;i++)p.move(net.minecraft.world.entity.MoverType.SELF,new net.minecraft.world.phys.Vec3(.1,-.0784,.1));
            report(p.getX()<=128.151&&p.getZ()<=128.151&&near(p.getY(),10)?"PASS crouch stops at diagonal native corner":"FAIL native corner x="+p.getX()+" y="+p.getY()+" z="+p.getZ());
            p.input.keyPresses=new net.minecraft.world.entity.player.Input(false,false,false,false,false,false,false);
            for(int i=0;i<5;i++)p.move(net.minecraft.world.entity.MoverType.SELF,new net.minecraft.world.phys.Vec3(.3,-.0784,0));
            report(p.getY()<9.9?"PASS releasing crouch allows leaving native edge":"FAIL edge release");
            mc.level.setBlock(block,net.minecraft.world.level.block.Blocks.STONE.defaultBlockState(),3);
            p.input.keyPresses=new net.minecraft.world.entity.player.Input(false,false,false,false,false,true,false);
            p.setPos(132.7,11,100.5);p.setOnGround(true);p.fallDistance=0;
            for(int i=0;i<60;i++)p.move(net.minecraft.world.entity.MoverType.SELF,new net.minecraft.world.phys.Vec3(.1,-.0784,0));
            report(p.getX()>132.7&&p.getX()<=133+p.getBbWidth()/2+.001&&near(p.getY(),11)?"PASS vanilla crouch stops at placed Minecraft block edge":"FAIL placed-block edge x="+p.getX()+" y="+p.getY());
            p.setPos(127.8,10,100);p.setOnGround(true);p.fallDistance=0;
            p.move(net.minecraft.world.entity.MoverType.SELF,new net.minecraft.world.phys.Vec3(1,.42,0));
            report(p.getX()>128.5&&p.getY()>10?"PASS jumping can leave edge while crouched":"FAIL crouched jump");
        } catch(Throwable e){report("FAIL edge probe "+e);}
        finally {
            mc.level.setBlock(block,oldBlock,3);p.input.keyPresses=input;p.getAbilities().flying=flying;
            p.setPose(pose);p.setPos(position);p.setDeltaMovement(velocity);p.setOnGround(ground);p.fallDistance=fall;
        }
    }
    private static boolean near(double a,double b){return Math.abs(a-b)<0.0001;}
}
