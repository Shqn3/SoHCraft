package dev.sohcraft.client.item;

import com.terraformersmc.modmenu.api.*;

public final class SoHCraftModMenu implements ModMenuApi {
    @Override public ConfigScreenFactory<?> getModConfigScreenFactory() { return dev.sohcraft.client.SoHCraftSettingsScreen::new; }
}
