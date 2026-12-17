package dev.sohcraft.client;

import com.mojang.blaze3d.platform.InputConstants;
import dev.sohcraft.link.Proto;
import dev.sohcraft.link.SkyLink;
import net.fabricmc.fabric.api.client.keymapping.v1.KeyMappingHelper;
import net.minecraft.client.KeyMapping;
import net.minecraft.client.Minecraft;
import net.minecraft.resources.Identifier;

/**
 * SoHCraft's own controls, rebindable in Options > Controls > Key Binds > SoHCraft.
 *
 * SoH reads these keys itself (they also work while Zelda has control, when Minecraft gets no
 * input), so every binding is sent to SoH whenever it changes, and again every few seconds in
 * case SoH restarted.
 */
public final class SoHCraftKeys {
	public static final KeyMapping.Category CATEGORY = KeyMapping.Category.register(Identifier.fromNamespaceAndPath("sohcraft", "controls"));
	public static KeyMapping interact, inventory, toggleControl, minecraftMenu;
	private static final int[] SENT = new int[Proto.KEY_ACTION_COUNT];
	private static int resendTicks;

	private SoHCraftKeys() {
	}

	public static void init() {
		interact = register("key.sohcraft.interact", InputConstants.KEY_G);
		inventory = register("key.sohcraft.inventory", InputConstants.KEY_J);
		toggleControl = register("key.sohcraft.toggle_control", InputConstants.KEY_F8);
		minecraftMenu = register("key.sohcraft.minecraft_menu", InputConstants.KEY_F10);
		java.util.Arrays.fill(SENT, Integer.MIN_VALUE);
	}

	private static KeyMapping register(String name, int key) {
		return KeyMappingHelper.registerKeyMapping(new KeyMapping(name, InputConstants.Type.KEYBOARD, key, CATEGORY));
	}

	public static InputConstants.Key keyboard(int scancode) {
		return InputConstants.Type.KEYBOARD.getOrCreate(scancode);
	}

	public static InputConstants.Key mouse(int button) {
		return InputConstants.Type.MOUSE.getOrCreate(button);
	}

	/** (type << 16) | code, as SoH's KeyBindings.h reads it. */
	static int encode(KeyMapping mapping) {
		InputConstants.Key key = KeyMappingHelper.getBoundKeyOf(mapping);
		if (mapping.isUnbound() || key.getValue() < 0 || key.getValue() > 0xFFFF) {
			return Proto.KEY_UNBOUND;
		}
		return (key.getType() == InputConstants.Type.MOUSE ? 1 << 16 : 0) | key.getValue();
	}

	public static void tick(Minecraft minecraft) {
		if (interact == null || !SkyLink.active()) {
			return;
		}
		boolean resend = ++resendTicks >= 100;
		if (resend) {
			resendTicks = 0;
		}
		KeyMapping[] mappings = { interact, inventory, toggleControl, minecraftMenu };
		for (int action = 0; action < mappings.length; action++) {
			int binding = encode(mappings[action]);
			if (resend || binding != SENT[action]) {
				SkyLink.pushEvent(Proto.EV_KEY_BINDINGS, action, 0, 0, 0, 0, binding);
				SENT[action] = binding;
			}
		}
	}
}
