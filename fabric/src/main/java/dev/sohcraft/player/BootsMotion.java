package dev.sohcraft.player;
import dev.sohcraft.link.Proto;

/** OoT equipment movement rules. No potion or permanent Minecraft attribute changes. */
public final class BootsMotion {
    public static final int KOKIRI=1,IRON=2,HOVER=3,HOVER_TICKS=19;
    public static final double IRON_GRAVITY=.01,IRON_TERMINAL=.5;
    public static boolean active(int flags,boolean excluded) {
        return !excluded&&(flags&Proto.SKY_IN_GAME)!=0 &&
            (flags&(Proto.SKY_MENU_OPEN|Proto.SKY_LOADING|Proto.SKY_NATIVE_PLAYER|Proto.SKY_LINK_CONTROL))==0;
    }
    public static double sink(double y) { return Math.max(-IRON_TERMINAL,Math.min(0,y)-IRON_GRAVITY); }
    public static final class Hover {
        private boolean grounded,active;
        private int remaining,world,teleport;
        public boolean tick(boolean enabled,boolean ground,double vy,int worldId,int teleportSeq) {
            if(world!=worldId||teleport!=teleportSeq){reset();world=worldId;teleport=teleportSeq;}
            active=false;
            if(!enabled||!Double.isFinite(vy)){reset();return false;}
            if(ground){grounded=true;remaining=HOVER_TICKS;return false;}
            // Only real support arms the boots. Equipping in midair cannot reset a fall.
            if(grounded){grounded=false;}
            if(remaining>0){--remaining;active=vy<=0;}
            return active;
        }
        public boolean active(){return active;}
        public void reset(){grounded=false;remaining=0;active=false;}
    }
    private BootsMotion(){}
}
