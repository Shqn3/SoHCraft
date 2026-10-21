package dev.sohcraft.client;

import dev.sohcraft.client.item.ItemViewSettingsScreen;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.gui.components.Button;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.network.chat.Component;

public final class SoHCraftSettingsScreen extends Screen {
    private final Screen parent;
    private String status = GameplayConfig.loadWarning;
    private int top;
    public SoHCraftSettingsScreen(Screen parent) {
        super(Component.literal("SoHCraft settings")); this.parent = parent;
    }
    private static Component freezeLabel() {
        return Component.literal("Castle Town ReDead freezing: " + (GameplayConfig.marketReDeadFreeze() ? "ON" : "OFF"));
    }
    @Override protected void init() {
        int w = Math.min(340, width - 16), x = (width - w) / 2;
        top = Math.max(8, (height - 192) / 2);
        addRenderableWidget(Button.builder(freezeLabel(), button -> {
            try {
                GameplayConfig.setMarketReDeadFreeze(!GameplayConfig.marketReDeadFreeze());
                button.setMessage(freezeLabel()); status = "Saved. Takes effect when you close the menu.";
            } catch (Exception error) {
                status = "Could not save. The setting has not changed.";
                dev.sohcraft.SoHCraft.LOG.warn("Could not save SoHCraft gameplay settings", error);
            }
        }).bounds(x, top + 28, w, 20).build());
        addRenderableWidget(Button.builder(Component.literal("Terrain mining..."), b ->
            minecraft.gui.setScreen(new TerrainMiningScreen(this))).bounds(x, top + 106, w, 20).build());
        addRenderableWidget(Button.builder(Component.literal("Item view models..."), b ->
            minecraft.gui.setScreen(new ItemViewSettingsScreen(this))).bounds(x, top + 132, w, 20).build());
        addRenderableWidget(Button.builder(Component.literal("Done"), b -> onClose()).bounds(x, top + 168, w, 20).build());
    }
    @Override public void extractRenderState(GuiGraphicsExtractor g, int x, int y, float partial) {
        super.extractRenderState(g, x, y, partial);
        g.centeredText(font, title, width / 2, top + 6, -1);
        g.centeredText(font, "OFF by default, matching original OoT.", width / 2, top + 56, 0xFFE0E0E0);
        g.centeredText(font, "Only affects Steve in ruined Castle Town.", width / 2, top + 69, 0xFFE0E0E0);
        g.centeredText(font, "SoH's No ReDead/Gibdo Freeze cheat overrides this.", width / 2, top + 82, 0xFFE0E0E0);
        if (!status.isEmpty()) g.centeredText(font, status, width / 2, top + 155, 0xFFFFDA70);
    }
    @Override public void onClose() { minecraft.gui.setScreen(parent); }
    @Override public boolean isPauseScreen() { return false; }
}
