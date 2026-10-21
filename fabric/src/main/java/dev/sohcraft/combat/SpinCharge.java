package dev.sohcraft.combat;

/** Charge thresholds shared by the input display and server's measured hold duration. */
public final class SpinCharge {
    private SpinCharge() {}
    public static int level(int ticks) {return ticks<10?0:ticks<20?1:ticks<40?2:3;}
    public static double radius(int level,int age) {return (level>=3?4.0:level==2?3.0:2.0)*(age==0?68.0:44.0)/72.0;}
    public static double radius(int level,int age,int sword) {
        if(level==1)return radius(level,age);
        // Original EnMThunder expands to scale 2/4 for Kokiri, 4/8 for Master/BGS;
        // its cylinder radius is scale*25 Zelda units, with 40 units per block.
        return (sword==dev.sohcraft.item.ItemIds.SWORD_KOKIRI?50.0:100.0)*(level>=3?2:1)/40.0;
    }
    public static float multiplier(int level) {return level>=3?4.0f:2.0f;}
}
