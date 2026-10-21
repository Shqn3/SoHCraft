package dev.sohcraft.client.item;

import dev.sohcraft.item.*;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.components.Button;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.network.chat.Component;

/** All save items remain accessible when the Minecraft inventory is full. */
public final class ZeldaInventoryScreen extends Screen {
    private int page;
    public ZeldaInventoryScreen(){super(Component.literal("Zelda Inventory"));}
    @Override protected void init() {
        InventorySnapshot state=InventorySnapshot.read();if(state==null)return;
        var items=ItemDefinition.ALL.stream().filter(d->state.count(d.id())>0).toList();
        int pages=Math.max(1,(items.size()+17)/18);page=Math.max(0,Math.min(page,pages-1));
        int left=width/2-190,top=height/2-130;
        for(int n=page*18;n<Math.min(items.size(),page*18+18);n++) {
            ItemDefinition d=items.get(n);int index=n-page*18;
            Button b=Button.builder(Component.literal(d.name()+" ×"+state.count(d.id())),button->{
                net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking.send(new dev.sohcraft.net.SkyNet.ZeldaEquip(d.id()));onClose();
            }).bounds(left+(index%2)*194,top+40+(index/2)*22,190,20).build();
            addRenderableWidget(b);
        }
        addRenderableWidget(Button.builder(Component.literal("<"),b->{page--;rebuildWidgets();}).bounds(left,top+245,35,20).build());
        addRenderableWidget(Button.builder(Component.literal(">"),b->{page++;rebuildWidgets();}).bounds(left+345,top+245,35,20).build());
    }
    @Override public void extractRenderState(GuiGraphicsExtractor g,int x,int y,float partial) {
        super.extractRenderState(g,x,y,partial);
        g.centeredText(font,title,width/2,height/2-126,0xFFFFFFFF);
        InventorySnapshot state=InventorySnapshot.read();if(state!=null)g.centeredText(font,Component.literal("Rupees: "+state.rupees()+"   Magic: "+state.magic()+"   Click an item to hold"),width/2,height/2-109,0xFFE0E0E0);
    }
    @Override public boolean isPauseScreen(){return false;}
}
