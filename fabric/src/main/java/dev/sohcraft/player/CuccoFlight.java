package dev.sohcraft.player;
import dev.sohcraft.link.Proto;

/** Player_UpperAction_CarryActor: -0.5 gravity and -2 terminal speed, at 40 OoT units/block. */
public final class CuccoFlight {
    public static final double GRAVITY=0.5/40.0,MAX_FALL_SPEED=2.0/40.0;
    private CuccoFlight() {}
    public static boolean active(int flags,boolean excluded,double velocityY) {
        return !excluded && Double.isFinite(velocityY) && velocityY<=0 &&
            (flags&(Proto.SKY_IN_GAME|Proto.SKY_CUCCO))==(Proto.SKY_IN_GAME|Proto.SKY_CUCCO) &&
            (flags&(Proto.SKY_LOADING|Proto.SKY_MENU_OPEN|Proto.SKY_NATIVE_PLAYER|Proto.SKY_LINK_CONTROL))==0;
    }
    public static double descend(double velocityY) {
        return Double.isFinite(velocityY)&&velocityY<=0?Math.max(-MAX_FALL_SPEED,velocityY-GRAVITY):velocityY;
    }
}
