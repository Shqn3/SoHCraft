package dev.sohcraft.tests;

import java.nio.file.*;
import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.minecraft.client.gui.screens.ChatScreen;
import net.minecraft.client.input.KeyEvent;
import dev.sohcraft.client.*;

/** Exercises the actual chat submission, including its screen teardown. Test directories only. */
public final class ChatJoinProbe implements ClientModInitializer {
    private int ticks, stage, localTicks, readyTicks, displacements;
    public static boolean tracing;
    private static ChatJoinProbe instance;
    public static void displaceScreen() {
        var p = instance;
        if (p == null || !System.getProperty("sohcraft.mpRole", "").equals("guest")) return;
        if ((p.stage == 1 || p.stage == 3) && p.displacements < (p.stage == 1 ? 1 : 2)) {
            p.displacements++;
            log("REPRO displace the active connection with TitleScreen during delayed login");
            net.minecraft.client.Minecraft.getInstance().gui.setScreen(new net.minecraft.client.gui.screens.TitleScreen());
        }
    }
    public static void log(String text) {
        try { Files.writeString(Path.of("chat-join-probe.log"), text + "\n", StandardOpenOption.CREATE, StandardOpenOption.APPEND); }
        catch (Exception e) { throw new RuntimeException(e); }
    }
    private void submit(net.minecraft.client.Minecraft mc, String command) {
        tracing = true;
        log("SUBMIT " + command);
        var chat = new ChatScreen(command, false);
        mc.gui.setScreen(chat);
        // Forward Enter through the same native input ring as a real SoH window.
        try { Files.writeString(Path.of("../chat-submit"), "enter"); }
        catch (Exception e) { throw new RuntimeException(e); }
    }
    public void onInitializeClient() {
        instance = this;
        ClientTickEvents.END_CLIENT_TICK.register(mc -> {
            boolean guest = System.getProperty("sohcraft.mpRole", "").equals("guest");
            if (guest && mc.player != null && mc.isLocalServer() && stage == 0 && ++localTicks == 80) {
                stage = 1; submit(mc, "/join 127.0.0.1:25608");
            }
            boolean ready = mc.player != null && mc.gui.screen() == null && mc.player.connection.hasClientLoaded()
                && dev.sohcraft.link.SkyLink.segment() != null
                && dev.sohcraft.link.SkyLink.segment().get(java.lang.foreign.ValueLayout.JAVA_INT, dev.sohcraft.link.Proto.OFF_MC_STATE + dev.sohcraft.link.Proto.MS_TELEPORT_ACK) == SkyClient.sky().teleportSeq;
            if (ready) readyTicks++; else readyTicks = 0;
            if (guest && stage == 1 && readyTicks >= 40 && !mc.isLocalServer()) {
                log("PASS actual bridged chat /join reaches the remote world after delayed displaced login");
                stage = 2; readyTicks = 0; submit(mc, "/leave");
            } else if (guest && stage == 2 && readyTicks >= 40 && mc.isLocalServer()) {
                log("PASS bridged /leave returns to the local playable world");
                stage = 3; readyTicks = 0; submit(mc, "/sohcraft join 127.0.0.1:25608");
            } else if (guest && stage == 3 && readyTicks >= 40 && !mc.isLocalServer()) {
                log("PASS /sohcraft join reconnects with fresh chunks and acknowledgement");
                stage = 4; readyTicks = 0; submit(mc, "/sohcraft leave");
            } else if (guest && stage == 4 && readyTicks >= 40 && mc.isLocalServer()) {
                log("PASS /sohcraft leave returns to the local world");
                stage = 5; readyTicks = 0; submit(mc, "/join 127.0.0.1:25608");
            } else if (guest && stage == 5 && mc.gui.screen() instanceof net.minecraft.client.gui.screens.ConnectScreen screen) {
                for (var child : screen.children()) if (child instanceof net.minecraft.client.gui.components.Button button) {
                    button.onPress(new KeyEvent(40, 13, 0)); log("CANCEL actual connection button"); stage = 6; break;
                }
            } else if (guest && stage == 6 && readyTicks >= 40 && mc.isLocalServer()) {
                log("PASS cancelled connection returns to local world without reconnecting");
                stage = 7; readyTicks = 0; submit(mc, "/join 127.0.0.1:25609");
            } else if (guest && stage == 7 && readyTicks >= 40 && mc.isLocalServer()) {
                log("PASS refused connection returns to the local world"); log("DONE"); stage = 8;
            }
            if (++ticks % 20 == 0) log("STATE stage=" + stage + " world=" + (mc.level != null) + " local=" + mc.isLocalServer() + " screen=" + (mc.gui.screen() == null ? "null" : mc.gui.screen().getClass().getSimpleName()));
        });
    }
}
