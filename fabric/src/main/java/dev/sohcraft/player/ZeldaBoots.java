package dev.sohcraft.player;
import dev.sohcraft.net.PlayerBridge;
import net.minecraft.world.entity.player.Player;

public final class ZeldaBoots {
    public static int equipped(Player p) {
        var sky=PlayerBridge.sky(p);var inv=PlayerBridge.inventory(p);
        boolean excluded=!p.isAlive()||p.isSpectator()||p.noPhysics||p.isPassenger()||p.getAbilities().flying||p.isFallFlying();
        return sky!=null&&inv!=null&&BootsMotion.active(sky.flags,excluded)?(inv.equipment()>>>28)&15:0;
    }
    public static boolean ironWater(Player p){return p.isInWater()&&equipped(p)==BootsMotion.IRON;}
    private ZeldaBoots(){}
}
