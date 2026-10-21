package dev.sohcraft.net;

/** Bounded scene pose supplied by the guest's native game. No target player ID is accepted. */
public record TeleportPose(int session,int sequence,double x,double y,double z,float yaw,float pitch) {
    public boolean valid() {
        return session!=0 && Double.isFinite(x)&&Double.isFinite(y)&&Double.isFinite(z)
            && Math.abs(x)<3.0E7&&Math.abs(y)<3.0E7&&Math.abs(z)<3.0E7
            && Float.isFinite(yaw)&&Float.isFinite(pitch)&&Math.abs(pitch)<=90;
    }
}
