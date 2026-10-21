package dev.sohcraft.item;

import dev.sohcraft.link.Proto;
import dev.sohcraft.link.SkyLink;
import java.util.ArrayDeque;

/** Reservations prevent firing twice from the last native arrow before the host acknowledges it. */
public final class ZeldaAmmo {
    private record Pending(int serial,int slot,int magic) {}
    private final ArrayDeque<Pending> pending=new ArrayDeque<>();
    private int session=-1,serial;
    public static final ZeldaAmmo SERVER=new ZeldaAmmo();
    public static int slot(int item){return item==6?6:3;}
    public static int magic(int item){return item==4||item==0x38?4:item==12||item==0x39?4:item==18||item==0x3A?8:0;}
    private void update(InventorySnapshot state) {
        if(session!=state.session()){session=state.session();serial=state.consumeAck();pending.clear();}
        pending.removeIf(p->Integer.compareUnsigned(p.serial(),state.consumeAck())<=0);
    }
    public boolean available(InventorySnapshot state,int item) {
        update(state);int ammo=state.ammo(slot(item)),magic=state.magic();
        for(Pending p:pending){if(p.slot()==slot(item))ammo--;magic-=p.magic();}
        return state.owns(item)&&ammo>0&&magic>=magic(item);
    }
    public int reserve(InventorySnapshot state,int item) {
        if(!available(state,item))return 0;
        pending.add(new Pending(++serial,slot(item),magic(item)));return serial;
    }
    public static boolean consume(net.minecraft.world.entity.player.Player player,int item) {
        var state=dev.sohcraft.net.PlayerBridge.inventory(player);if(state==null)return false;
        var ledger=SERVER;
        if(player instanceof net.minecraft.server.level.ServerPlayer sp&&!dev.sohcraft.net.SkyNet.isHost(sp)){
            var guest=dev.sohcraft.net.PlayerBridge.guest(sp);if(guest==null)return false;ledger=guest.ammo;
        }
        int transaction=ledger.reserve(state,item);if(transaction==0)return false;
        dev.sohcraft.net.PlayerBridge.event(player,Proto.EV_ZELDA_CONSUME,item,0,Float.intBitsToFloat(state.session()),0,0,0,transaction);
        return true;
    }
    public static boolean consume(int item) {
        InventorySnapshot state=InventorySnapshot.read();if(state==null)return false;
        int transaction=SERVER.reserve(state,item);if(transaction==0)return false;
        SkyLink.pushEvent(Proto.EV_ZELDA_CONSUME,item,0,Float.intBitsToFloat(state.session()),0,0,0,transaction);return true;
    }
}
