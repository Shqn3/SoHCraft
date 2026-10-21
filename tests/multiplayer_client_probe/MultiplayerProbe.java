package dev.sohcraft.tests;
import dev.sohcraft.net.*;
import dev.sohcraft.item.*;
import dev.sohcraft.combat.*;
import dev.sohcraft.link.*;
import java.nio.file.*;
import java.util.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.world.entity.projectile.Projectile;
import net.minecraft.world.InteractionHand;
public final class MultiplayerProbe implements ClientModInitializer {
    private int phase,ticks;private boolean done,hookSeen;private net.minecraft.world.entity.monster.zombie.Zombie zombie;
    private static synchronized void info(String label){
        try{Files.writeString(Path.of("multiplayer-probe.log"),"INFO "+label+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}catch(Exception e){throw new RuntimeException(e);}
    }
    private static synchronized void report(boolean ok,String label){
        try{Files.writeString(Path.of("multiplayer-probe.log"),(ok?"PASS ":"FAIL ")+label+"\n",StandardOpenOption.CREATE,StandardOpenOption.APPEND);}
        catch(Exception e){throw new RuntimeException(e);}
    }
    public void onInitializeClient(){
        if(System.getProperty("sohcraft.mpRole","").equals("guest")){
            ClientTickEvents.END_CLIENT_TICK.register(mc->{
                if(!done&&mc.player!=null&&InventorySnapshot.read()!=null && ++ticks>50
                    && mc.level.players().size()>=2 && dev.sohcraft.client.GuestBridge.health(mc).revision()>0){
                    report(!mc.isLocalServer(),"guest connects to host instead of opening an integrated server");
                    report(mc.level.players().size()>=2,"guest sees the other Minecraft player");
                    var h=dev.sohcraft.client.GuestBridge.health(mc);
                    report(h.session()==2 && h.revision()>0,"guest receives its own health acknowledgement");
                    done=true;
                }
            });return;
        }
        ClientTickEvents.END_CLIENT_TICK.register(mc->{
            if(done||mc.player==null||mc.getSingleplayerServer()==null)return;
            var server=mc.getSingleplayerServer();server.execute(()->{
                if(done)return;
                var players=server.getPlayerList().getPlayers();
                if(players.size()!=2)return;
                var host=players.stream().filter(SkyNet::isHost).findFirst().orElse(null);
                var guest=players.stream().filter(p->!SkyNet.isHost(p)).findFirst().orElse(null);
                if(host==null||guest==null||PlayerBridge.guest(guest)==null)return;
                if(phase==5){
                    var liveTools=guest.level().getEntitiesOfClass(ZeldaArrow.class,guest.getBoundingBox().inflate(50),a->a.getOwner()==guest&&a.tool());
                    hookSeen|=liveTools.stream().anyMatch(a->Math.abs(a.getZ()-1006)<0.2);
                    if(ticks%10==0)info("hook player="+guest.position()+" arrows="+liveTools.stream().map(a->a.position().toString()).toList());
                }
                if(phase==0){
                    if(++ticks<40)return;ticks=0;phase=1;
                    report(PlayerBridge.inventory(host).age()==0&&PlayerBridge.inventory(guest).age()==1,"connection-owned ages do not use host inventory");
                    report(PlayerBridge.inventory(guest).assetDirectory().isEmpty(),"guest asset directory never crosses the network");
                    report(host.getMaxHealth()==6&&guest.getMaxHealth()==10,"independent native heart capacities");
                    report(Math.abs(host.getScale()-dev.sohcraft.player.LinkPlayerScale.forAge(0))<0.01 && Math.abs(guest.getScale()-dev.sohcraft.player.LinkPlayerScale.forAge(1))<0.01,"adult host and child guest scale on actual server players");
                    ZeldaItems.equip(host,0x3C);ZeldaItems.equip(guest,0x3B);
                    report(host.getMainHandItem().is(ZeldaItems.ITEMS.get(0x3C))&&guest.getMainHandItem().is(ZeldaItems.ITEMS.get(0x3B)),"each player equips their own native sword");
                    var h=SkyCombat.proxy(host,0x100200);var g=SkyCombat.proxy(guest,0x100200);
                    report(h!=null&&g!=null&&h!=g&&h.getX()!=g.getX(),"identical native actor IDs create distinct owner hitboxes");
                    if(h!=null&&g!=null){
                        report(!h.hurtServer(host.level(),host.damageSources().playerAttack(guest),2)&&!g.hurtServer(guest.level(),guest.damageSources().playerAttack(host),2),"cross-owner attacks cannot hit another Zelda save");
                        report(h.hurtServer(host.level(),host.damageSources().playerAttack(host),2)&&g.hurtServer(guest.level(),guest.damageSources().playerAttack(guest),2),"both owners can damage their own native actor");
                    }
                    ZeldaItems.request(guest,2,2);ZeldaItems.request(guest,2,8);
                    zombie=new net.minecraft.world.entity.monster.zombie.Zombie(net.minecraft.world.entity.EntityTypes.ZOMBIE,guest.level());
                    zombie.setNoAi(true);zombie.setNoGravity(true);zombie.getAttribute(net.minecraft.world.entity.ai.attributes.Attributes.MAX_HEALTH).setBaseValue(1000);zombie.setHealth(1000);
                    zombie.setPos(guest.getX(),guest.getY()+1,guest.getZ()+1.4);guest.level().addFreshEntity(zombie);
                }else if(phase==1){
                    if(++ticks==200)SpinAttack.input(guest,1);
                    if(ticks>=245){phase=2;ticks=0;SpinAttack.input(guest,0);}
                }else if(phase==2&&++ticks>=20){phase=3;ticks=0;
                    report(zombie.getHealth()<1000,"guest charged attack uses native result packet and damages real Minecraft mob");
                    zombie.discard();guest.getFoodData().setFoodLevel(0);guest.setHealth(8);
                }else if(phase==3&&++ticks>=20){phase=4;ticks=0;
                    report(host.getHealth()==6&&Math.abs(guest.getHealth()-8)<0.01,"guest damage stays isolated from host health host="+host.getHealth()+" guest="+guest.getHealth());
                    ZeldaItems.equip(guest,3);var bow=(ZeldaBowItem)ZeldaItems.ITEMS.get(3);var stack=guest.getMainHandItem();
                    int before=guest.level().getEntitiesOfClass(ZeldaArrow.class,guest.getBoundingBox().inflate(50)).size();
                    bow.use(guest.level(),guest,InteractionHand.MAIN_HAND);bow.releaseUsing(stack,guest.level(),guest,71980);guest.stopUsingItem();
                    int after=guest.level().getEntitiesOfClass(ZeldaArrow.class,guest.getBoundingBox().inflate(50)).size();
                    report(after==before+1,"guest bow spawns an actual server projectile");
                }else if(phase==4&&++ticks>=20 && PlayerBridge.inventory(guest).consumeAck()>0){phase=5;ticks=0;
                    report(PlayerBridge.inventory(host).ammo(3)==1&&PlayerBridge.inventory(guest).ammo(3)==0,"guest consumes only its native last arrow with acknowledgement");
                    report(!ZeldaAmmo.consume(guest,3),"guest cannot fire again from zero native ammo");
                    ZeldaItems.equip(guest,10);ZeldaItems.ITEMS.get(10).use(guest.level(),guest,InteractionHand.MAIN_HAND);
                }else if(phase==5&&++ticks>=60){phase=6;ticks=0;
                    var tools=guest.level().getEntitiesOfClass(ZeldaArrow.class,guest.getBoundingBox().inflate(50),a->a.getOwner()==guest&&a.tool());
                    report(hookSeen,"guest hookshot stops at its own native surface instead of host wall");
                    report(host.getHealth()==6,"host health remains unchanged after guest weapons and movement");
                    tools.forEach(a->a.discard());
                    report(true,"DONE host multiplayer checks");done=true;
                }
            });
        });
    }
}
