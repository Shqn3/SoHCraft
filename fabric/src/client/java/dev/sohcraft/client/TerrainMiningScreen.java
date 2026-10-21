package dev.sohcraft.client;

import dev.sohcraft.world.SkyDig;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.components.Button;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.network.chat.Component;

public final class TerrainMiningScreen extends Screen {
    private final Screen parent;
    private Button toggle, reset;
    private int top;
    private String status = "";
    public TerrainMiningScreen(Screen parent) { super(Component.literal("Zelda terrain mining"));this.parent=parent; }
    @Override protected void init() {
        int w=Math.min(330,width-16),x=(width-w)/2;top=Math.max(6,(height-202)/2);
        toggle=addRenderableWidget(Button.builder(Component.empty(),b->configure(false)).bounds(x,top+32,w,20).build());
        reset=addRenderableWidget(Button.builder(Component.literal("Reset mined Zelda terrain"),b->configure(true)).bounds(x,top+60,w,20).build());
        addRenderableWidget(Button.builder(Component.literal("Done"),b->onClose()).bounds(x,top+174,w,20).build());
        refresh();
    }
    private void refresh() {
        boolean enabled=minecraft.level!=null&&SkyDig.policy(minecraft.level).enabled();
        toggle.setMessage(Component.literal("Mine Zelda terrain: "+(enabled?"ON":"OFF")));
        boolean host=minecraft.level!=null&&minecraft.player!=null&&minecraft.hasSingleplayerServer();
        toggle.active=reset.active=host;
    }
    private void configure(boolean resetting) {
        var server=minecraft.getSingleplayerServer();
        if(server==null||minecraft.player==null)return;
        var id=minecraft.player.getUUID();toggle.active=reset.active=false;
        server.execute(()->{
            var player=server.getPlayerList().getPlayer(id);
            boolean ok=player!=null&&SkyDig.configure(player,resetting?SkyDig.policy(player.level()).enabled():!SkyDig.policy(player.level()).enabled(),resetting);
            minecraft.execute(()->{status=ok?(resetting?"Mined terrain restored. Your placed blocks remain.":"Saved for this Minecraft world."):"Only the host can change terrain mining.";refresh();});
        });
    }
    @Override public void tick() { refresh(); }
    @Override public void extractRenderState(GuiGraphicsExtractor g,int x,int y,float partial) {
        super.extractRenderState(g,x,y,partial);
        g.centeredText(font,title,width/2,top+8,-1);
        g.centeredText(font,"OFF in new worlds. The host controls multiplayer.",width/2,top+91,0xFFE0E0E0);
        g.centeredText(font,"Hold attack to mine original ground and scenery.",width/2,top+105,0xFFE0E0E0);
        g.centeredText(font,"Turning OFF keeps existing holes.",width/2,top+119,0xFFE0E0E0);
        g.centeredText(font,"Reset restores mined terrain in this world.",width/2,top+133,0xFFE0E0E0);
        if(!status.isEmpty())g.centeredText(font,status,width/2,top+155,0xFFFFDA70);
    }
    @Override public boolean isPauseScreen() { return false; }
    @Override public void onClose() { minecraft.gui.setScreen(parent); }
}
