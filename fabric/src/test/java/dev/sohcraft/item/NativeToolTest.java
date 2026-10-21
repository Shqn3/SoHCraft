package dev.sohcraft.item;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;
class NativeToolTest {
    @Test void toolsKeepNativeActorsWithClickControls() {
        for(int id:new int[]{10,11,14}) {
            var tool=ItemDefinition.byId(id);
            assertTrue(tool.usable());assertTrue(tool.projectileTool());
            assertTrue(tool.clickFiredTool());assertFalse(tool.heldUse());assertFalse(tool.minecraftWeapon());
        }
    }
    @Test void minecraftCombatWeaponsKeepTheirCurrentHandling() {
        for(int id:new int[]{0,3,6,17,59,60,61,62,63,64})assertTrue(ItemDefinition.byId(id).minecraftWeapon());
    }
}
