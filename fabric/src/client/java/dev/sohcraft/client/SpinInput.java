package dev.sohcraft.client;

import com.mojang.blaze3d.platform.InputConstants;
import dev.sohcraft.combat.SpinCharge;
import dev.sohcraft.item.ZeldaItem;
import dev.sohcraft.link.Proto;
import dev.sohcraft.net.SkyNet;
import net.fabricmc.fabric.api.client.keymapping.v1.KeyMappingHelper;
import net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking;
import net.minecraft.client.KeyMapping;
import net.minecraft.client.Minecraft;
import net.minecraft.network.chat.Component;

public final class SpinInput {
    public static KeyMapping key;
    private static boolean held;
    private static boolean requireRelease;
    private static int ticks;
    private SpinInput() {}
    public static void init() {key=KeyMappingHelper.registerKeyMapping(new KeyMapping("key.sohcraft.spin",InputConstants.Type.KEYBOARD,21,KeyMapping.Category.GAMEPLAY));}
    public static void tick(Minecraft mc) {
        boolean available=SkyClient.linked()&&mc.player!=null&&mc.gui.screen()==null&&!mc.player.isUsingItem()
            &&(SkyClient.sky().flags&(Proto.SKY_NATIVE_PLAYER|Proto.SKY_MENU_OPEN|Proto.SKY_LOADING))==0
            &&mc.player.getMainHandItem().getItem() instanceof ZeldaItem item&&item.definition.sword();
        if(!key.isDown())requireRelease=false;
        if(held&&!available&&key.isDown())requireRelease=true;
        boolean down=available&&!requireRelease&&key.isDown();
        if(down!=held) {
            if(ClientPlayNetworking.canSend(SkyNet.Spin.TYPE))ClientPlayNetworking.send(new SkyNet.Spin(down?1:available?0:-1));
            held=down;ticks=0;
            if(mc.player!=null)mc.gui.hud.setOverlayMessage(Component.empty(),false);
        }
        if(held&&++ticks%5==0)mc.gui.hud.setOverlayMessage(Component.literal(SpinCharge.level(ticks)>=3?"Spin fully charged":SpinCharge.level(ticks)>=2?"Spin charged":"Charging spin..."),false);
    }
}
