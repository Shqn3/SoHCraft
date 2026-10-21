package dev.sohcraft.tests;

import dev.sohcraft.combat.SharedHealth;
import dev.sohcraft.net.PlayerBridge;
import dev.sohcraft.net.SkyNet;
import java.nio.file.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents;
import net.minecraft.server.level.ServerPlayer;

/** Real server-player hunger/healing/damage checks; fresh offline development clients only. */
public final class HealthProbe implements ClientModInitializer {
    private int stage, ticks, elapsed;
    private boolean failed;
    private ServerPlayer deadHost;
    private static void log(String text) {
        try { Files.writeString(Path.of("health-probe.log"), text+"\n", StandardOpenOption.CREATE, StandardOpenOption.APPEND); }
        catch(Exception e) { throw new RuntimeException(e); }
    }
    private static void check(boolean ok,String text) { if(!ok)throw new AssertionError(text); log("PASS "+text); }
    private static boolean near(float a,float b) { return Math.abs(a-b)<0.001F; }
    private void nativeHealth(String role,int health,int capacity) throws Exception {
        Files.writeString(Path.of("../health-command-"+role),health+" "+capacity);
    }
    public void onInitializeClient() {
        if(!System.getProperty("sohcraft.mpRole","").equals("host")) {
            net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents.END_CLIENT_TICK.register(mc->{
                if(stage==0 && mc.player!=null && mc.isLocalServer() && Files.exists(Path.of("../host-ready"))) {
                    stage=1;dev.sohcraft.client.MirrorWorld.joinFriend(mc,"127.0.0.1:25611");
                }
            });
            return;
        }
        ServerTickEvents.END_SERVER_TICK.register(server->{
            if(failed || stage==10 || !server.getWorldData().getLevelName().equals(dev.sohcraft.SoHCraft.WORLD_NAME))return;
            try {
                if(server.isPublished())Files.writeString(Path.of("../host-ready"),"ready");
                var players=server.getPlayerList().getPlayers();
                var host=players.stream().filter(SkyNet::isHost).findFirst().orElse(null);
                var guest=players.stream().filter(p->!SkyNet.isHost(p)).findFirst().orElse(null);
                if(host==null||guest==null||!SharedHealth.linked(host)||(stage<8&&!SharedHealth.linked(guest)))return;
                ticks++;
                if(stage==0) {
                    nativeHealth("host",32,48); nativeHealth("guest",24,48);stage=1;ticks=0;
                } else if(stage==1&&ticks>20&&near(host.getHealth(),4)&&near(guest.getHealth(),3)) {
                    check(near(host.getMaxHealth(),6)&&near(guest.getMaxHealth(),6),"host and guest use their own native heart capacity");
                    for(var p:players) {
                        float before=p.getHealth(); p.heal(20);check(near(before,p.getHealth()),"Minecraft heal blocked for "+p.getPlainTextName());
                        p.setHealth(6);check(near(before,p.getHealth()),"direct Minecraft health gain blocked for "+p.getPlainTextName());
                        p.getFoodData().setFoodLevel(0);p.getFoodData().setSaturation(0);p.getFoodData().addExhaustion(40);
                        for(int i=0;i<600;i++)p.getFoodData().tick(p);
                        check(p.getFoodData().getFoodLevel()==20&&near(p.getFoodData().getSaturationLevel(),20)&&near(before,p.getHealth()),"exhaustion/starvation and full-food regeneration disabled for "+p.getPlainTextName());
                        p.getFoodData().eat(8,1);p.getFoodData().tick(p);
                        check(near(before,p.getHealth()),"eating does not heal "+p.getPlainTextName());
                    }
                    // The LivingEntity mixin must leave unrelated Minecraft entities alone.
                    var mob=net.minecraft.world.entity.EntityTypes.ZOMBIE.create(host.level(),net.minecraft.world.entity.EntitySpawnReason.COMMAND);
                    mob.setHealth(4);mob.heal(2);check(near(mob.getHealth(),6),"ordinary Minecraft mobs retain healing");
                    nativeHealth("host",48,64);stage=2;ticks=0;
                } else if(stage==2&&ticks>20&&near(host.getHealth(),6)&&near(host.getMaxHealth(),8)) {
                    check(near(guest.getHealth(),3)&&near(guest.getMaxHealth(),6),"native heart pickup/container updates host without changing guest");
                    host.setInvulnerableTime(0);host.getAbilities().invulnerable=false;
                    check(host.hurtServer(host.level(),host.damageSources().generic(),1)&&near(host.getHealth(),5),"Minecraft damage remains accepted");
                    stage=3;ticks=0;
                } else if(stage==3&&ticks>20&&near(PlayerBridge.sky(host).health,5)&&near(host.getHealth(),5)) {
                    check(near(guest.getHealth(),3),"Minecraft damage reaches native hearts once without affecting guest");
                    guest.setInvulnerableTime(0);guest.getAbilities().invulnerable=false;
                    check(guest.hurtServer(guest.level(),guest.damageSources().generic(),1)&&near(guest.getHealth(),2),"guest Minecraft damage remains accepted");
                    stage=4;ticks=0;
                } else if(stage==4&&ticks>20&&near(PlayerBridge.sky(guest).health,2)&&near(guest.getHealth(),2)) {
                    check(near(host.getHealth(),5),"guest damage crosses its network ledger without changing host");
                    nativeHealth("guest",40,48);stage=5;ticks=0;
                } else if(stage==5&&ticks>20&&near(guest.getHealth(),5)) {
                    check(near(host.getHealth(),5),"native guest healing synchronizes over multiplayer");
                    deadHost=host;nativeHealth("host",0,64);stage=6;ticks=0;
                } else if(stage==6&&ticks>20&&host.isDeadOrDying()) {
                    check(near(host.getHealth(),0)&&near(guest.getHealth(),5),"native death kills only the matching Minecraft player");
                    nativeHealth("host",64,64);stage=7;ticks=0;
                } else if(stage==7&&ticks>20&&!host.isDeadOrDying()&&near(host.getHealth(),8)) {
                    check(host!=deadHost&&near(host.getMaxHealth(),8),"native continue respawns and heals the connected Minecraft player");
                    // Remove only this fixture's health owner, then exercise vanilla fallback.
                    Files.writeString(Path.of("../unlink-guest"),"unlink");stage=8;ticks=0;
                } else if(stage==8&&ticks>100) {
                    // An expired guest snapshot must release the per-player restrictions.
                    if(SharedHealth.linked(guest))return;
                    guest.setHealth(3);float before=guest.getHealth();guest.heal(1);
                    check(guest.getHealth()>before,"unlinked player retains vanilla healing");
                    guest.getFoodData().setFoodLevel(10);guest.getFoodData().setSaturation(0);guest.getFoodData().tick(guest);
                    check(guest.getFoodData().getFoodLevel()==10,"unlinked player retains ordinary hunger");
                    check(host.getFoodData().getFoodLevel()==20&&near(host.getHealth(),8),"host remains linked while guest restrictions expire");
                    log("DONE");stage=10;
                }
                if(++elapsed%100==0)log("STATE stage="+stage+" host="+host.getHealth()+" guest="+guest.getHealth());
            } catch(Throwable e) {failed=true;log("FAIL "+e);e.printStackTrace();}
        });
    }
}
