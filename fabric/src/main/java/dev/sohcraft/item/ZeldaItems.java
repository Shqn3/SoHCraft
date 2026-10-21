package dev.sohcraft.item;

import dev.sohcraft.SoHCraft;
import dev.sohcraft.link.Proto;
import dev.sohcraft.link.SkyLink;
import java.util.LinkedHashMap;
import java.util.Map;
import net.fabricmc.fabric.api.event.lifecycle.v1.ServerTickEvents;
import net.minecraft.core.Registry;
import net.minecraft.core.component.DataComponents;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.core.registries.Registries;
import net.minecraft.resources.Identifier;
import net.minecraft.resources.ResourceKey;
import net.minecraft.server.level.ServerPlayer;
import net.minecraft.world.item.Item;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.Items;

/** Link's button assignments own the mirrored loadout; ordinary Minecraft items keep their slots. */
public final class ZeldaItems {
    public static final Map<Integer,ZeldaItem> ITEMS=new LinkedHashMap<>();
    public static volatile InventorySnapshot current;
    private static int selected=-1,offhand=-1,generation=-1;
    public static void init() {
        for(ItemDefinition d:ItemDefinition.ALL) {
            var key=ResourceKey.create(Registries.ITEM,Identifier.fromNamespaceAndPath(SoHCraft.MOD_ID,d.key()));
            var props=new Item.Properties().setId(key).stacksTo(1).fireResistant();
            if(d.sword())props.sword(net.minecraft.world.item.ToolMaterial.DIAMOND, d.id()==ItemIds.SWORD_BGS?5:3,-2.4f);
            if(d.id()==17)props.axe(net.minecraft.world.item.ToolMaterial.DIAMOND,7,-3.2f);
            if(d.id()==0)props.sword(net.minecraft.world.item.ToolMaterial.WOOD,3,-2.4f);
            if(d.shield()) {
                props.delayedComponent(DataComponents.BLOCKS_ATTACKS,lookup->new net.minecraft.world.item.component.BlocksAttacks(0.25f,1,
                    java.util.List.of(new net.minecraft.world.item.component.BlocksAttacks.DamageReduction(90,java.util.Optional.empty(),0,1)),
                    new net.minecraft.world.item.component.BlocksAttacks.ItemDamageFunction(0,0,0),
                    java.util.Optional.of(lookup.getOrThrow(net.minecraft.tags.DamageTypeTags.BYPASSES_SHIELD)),
                    java.util.Optional.of(net.minecraft.sounds.SoundEvents.SHIELD_BLOCK),java.util.Optional.of(net.minecraft.sounds.SoundEvents.SHIELD_BREAK)));
                props.component(DataComponents.USE_EFFECTS,new net.minecraft.world.item.component.UseEffects(false,true,0.2f));
            }
            ZeldaItem item=Registry.register(BuiltInRegistries.ITEM,key,d.bow()?new ZeldaBowItem(d,props):new ZeldaItem(d,props));ITEMS.put(d.id(),item);
        }
        ServerTickEvents.END_SERVER_TICK.register(server->{
            if(!server.getWorldData().getLevelName().equals(SoHCraft.WORLD_NAME))return;
            current=InventorySnapshot.read();
            for(ServerPlayer player:server.getPlayerList().getPlayers()) {
                var state=dev.sohcraft.net.PlayerBridge.inventory(player);
                if(!SaveInventories.tick(player,state))continue;
                if(state!=null)sync(player,state);
            }
        });
    }
    private static void sync(ServerPlayer player,InventorySnapshot state) {
        var inventory=player.getInventory();var remaining=state.loadout();
        boolean changed=false;
        // Remove former save-wide mirrors, unequipped items and duplicates. Never discard ordinary Minecraft stacks.
        for(int i=0;i<inventory.getContainerSize();i++) {
            ItemStack stack=inventory.getItem(i);
            if(!(stack.getItem() instanceof ZeldaItem item))continue;
            int id=item.definition.id(),count=i!=40&&remaining.remove(id)?1:0;
            if(i==40&&id==state.shield())count=1;
            if(count!=stack.getCount()){if(count==0)inventory.setItem(i,ItemStack.EMPTY);else stack.setCount(count);changed=true;}
        }
        for(int id:remaining)for(int i=0;i<36;i++)if(inventory.getItem(i).isEmpty()) {
            inventory.setItem(i,new ItemStack(ITEMS.get(id)));changed=true;break;
        }
        int shieldId=state.shield();ItemStack oldOffhand=player.getOffhandItem();
        if(shieldId!=255&&!oldOffhand.is(ITEMS.get(shieldId))) {
            int free=-1;for(int i=0;i<36;i++)if(inventory.getItem(i).isEmpty()){free=i;break;}
            if(oldOffhand.isEmpty()||free>=0){if(!oldOffhand.isEmpty())inventory.setItem(free,oldOffhand);inventory.setItem(40,new ItemStack(ITEMS.get(shieldId)));changed=true;}
        }
        if(changed){inventory.setChanged();player.inventoryMenu.broadcastChanges();}
        ItemStack hand=player.getMainHandItem(),shield=player.getOffhandItem();
        int mainId=hand.getItem() instanceof ZeldaItem z?z.definition.id():255;
        int offId=shield.getItem() instanceof ZeldaItem z&&z.definition.shield()?z.definition.id():-1;
        if(!dev.sohcraft.net.SkyNet.isHost(player))return;
        if(SkyLink.generation()!=generation){generation=SkyLink.generation();selected=-1;offhand=-2;}
        if(mainId!=selected){selected=mainId;SkyLink.pushEvent(Proto.EV_ZELDA_ITEM,mainId,0,0,0,0,1);}
        if(offId!=offhand){offhand=offId;SkyLink.pushEvent(Proto.EV_ZELDA_ITEM,offId<0?255:offId,0,0,0,0,16);}
    }
    public static boolean isShield(ItemStack stack) {return stack.is(Items.SHIELD)||stack.getItem() instanceof ZeldaItem z&&z.definition.shield();}
    public static void request(net.minecraft.world.entity.player.Player player,int id,int flags) {
        var state=dev.sohcraft.net.PlayerBridge.inventory(player);
        if(state!=null&&state.owns(id))dev.sohcraft.net.PlayerBridge.event(player,Proto.EV_ZELDA_ITEM,id,0,0,0,0,flags);
    }
    public static void request(int id,int flags) { if(current!=null&&current.owns(id)&&SkyLink.active())SkyLink.pushEvent(Proto.EV_ZELDA_ITEM,id,0,0,0,0,flags); }
    public static void equip(ServerPlayer player,int id) {
        InventorySnapshot state=dev.sohcraft.net.PlayerBridge.inventory(player);ZeldaItem item=ITEMS.get(id);if(state==null||item==null||!state.loadout().contains(id))return;
        var inv=player.getInventory();
        for(int i=0;i<36;i++)if(inv.getItem(i).is(item)){int slot=inv.getSelectedSlot();if(i!=slot){ItemStack old=inv.getItem(slot);inv.setItem(slot,inv.getItem(i));inv.setItem(i,old);}inv.setChanged();player.inventoryMenu.broadcastChanges();return;}
        int free=-1;for(int i=0;i<36;i++)if(inv.getItem(i).isEmpty()){free=i;break;}
        int slot=inv.getSelectedSlot();if(!inv.getItem(slot).isEmpty()&&free<0)return;
        if(!inv.getItem(slot).isEmpty())inv.setItem(free,inv.getItem(slot));
        inv.setItem(slot,new ItemStack(item));inv.setChanged();player.inventoryMenu.broadcastChanges();
    }
}
