package dev.sohcraft.client.item;

import com.mojang.blaze3d.vertex.PoseStack;
import com.mojang.math.Axis;
import dev.sohcraft.item.ZeldaArrow;
import net.minecraft.client.renderer.SubmitNodeCollector;
import net.minecraft.client.renderer.entity.*;
import net.minecraft.client.renderer.entity.state.ArrowRenderState;
import net.minecraft.client.renderer.state.level.CameraRenderState;
import net.minecraft.util.Mth;

public final class ZeldaArrowRenderer extends EntityRenderer<ZeldaArrow,ZeldaArrowRenderer.State> {
    public static final class State extends ArrowRenderState { public int item; }
    public ZeldaArrowRenderer(EntityRendererProvider.Context context){super(context);}
    @Override public State createRenderState(){return new State();}
    @Override public void extractRenderState(ZeldaArrow entity,State state,float partial) {
        super.extractRenderState(entity,state,partial);state.item=entity.itemId();
        state.yRot=Mth.rotLerp(partial,entity.yRotO,entity.getYRot());state.xRot=Mth.lerp(partial,entity.xRotO,entity.getXRot());
    }
    @Override public void submit(State state,PoseStack pose,SubmitNodeCollector collector,CameraRenderState camera) {
        pose.pushPose();pose.rotateDegrees(Axis.YP,state.yRot);pose.rotateDegrees(Axis.XP,-state.xRot);
        float scale=state.item==6?0.18f:state.item==10||state.item==11?0.3f:state.item==14?0.6f:0.8f;
        if(state.item==14)pose.rotateDegrees(Axis.YP,state.ageInTicks*35);
        pose.scale(scale,scale,scale);pose.translate(-0.5,-0.5,-0.5);
        int model=state.item==6?-2:state.item==10||state.item==11?-3:state.item==14?-4:-1;
        new OotItemRenderer(model).submit(0,pose,collector,state.lightCoords,0,false,0);pose.popPose();
    }
}
