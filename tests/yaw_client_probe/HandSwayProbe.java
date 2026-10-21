package dev.sohcraft.tests;

import com.mojang.blaze3d.vertex.PoseStack;
import dev.sohcraft.client.SkyClient;
import net.minecraft.client.renderer.FirstPersonHandsAndItemsRenderer;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.state.level.FirstPersonHandsAndItemsRenderState;
import net.minecraft.client.renderer.state.level.PlayerRenderState;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;
import java.io.BufferedWriter;
import java.nio.file.Files;
import java.nio.file.Path;

/** Separate test-only mod: inspect the actual inputs to Minecraft's first-person hand renderer. */
@Mixin(value=FirstPersonHandsAndItemsRenderer.class, remap=false)
public abstract class HandSwayProbe {
    private static BufferedWriter report;
    private static float previousYaw;
    private static int clockwise, counterclockwise, frames, phase;
    private static double maxHandRotation;
    private static boolean failed, complete;

    @Inject(method="submitHandsWithItems", at=@At("HEAD"), remap=false)
    private void check(float partial, PoseStack pose, SubmitNodeCollector collector,
                       PlayerRenderState player, FirstPersonHandsAndItemsRenderState hands, CallbackInfo info) {
        if (!SkyClient.linked() || !SkyClient.sky().inGame()) return;
        int currentPhase=(int)SkyClient.sky().gameHour;
        if (currentPhase<13 || currentPhase>17 || complete) return;
        try {
            if (report==null) {
                Files.createDirectories(Path.of("logs"));
                report=Files.newBufferedWriter(Path.of("logs/sohcraft-yaw-probe.csv"));
                report.write("phase,yaw,bob,handDegrees\n");
            }
            if (currentPhase==17) {
                complete=true;
                if (!failed && clockwise>=3 && counterclockwise>=3 && frames>=100)
                    report.write("PASS: actual Minecraft hand-renderer angles remain smooth across clockwise, counterclockwise and repeated north crossings; frames="+frames+" maxHandDegrees="+maxHandRotation+"\n");
                else report.write("FAIL: failed="+failed+" clockwise="+clockwise+" counterclockwise="+counterclockwise+" frames="+frames+"\n");
                report.close();return;
            }
            float yaw=hands.viewYRot;
            double rotation=Math.abs((yaw-hands.yBob)*0.1);
            if (phase==currentPhase) {
                if (previousYaw>170 && yaw<-170) clockwise++;
                if (previousYaw<-170 && yaw>170) counterclockwise++;
            }
            phase=currentPhase;previousYaw=yaw;frames++;
            maxHandRotation=Math.max(maxHandRotation,rotation);
            if (!Double.isFinite(rotation) || rotation>1.5) failed=true;
            report.write(currentPhase+","+yaw+","+hands.yBob+","+rotation+"\n");
            report.flush();
        } catch (Exception error) { throw new IllegalStateException("Hand-sway regression report failed",error); }
    }
}
