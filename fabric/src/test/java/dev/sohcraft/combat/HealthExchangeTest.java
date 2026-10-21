package dev.sohcraft.combat;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class HealthExchangeTest {
    private final Object player=new Object();
    private final HealthExchange exchange=new HealthExchange();
    private float sync(float actual,int revision,float target,double baseline) {
        return exchange.reconcile(player,actual,6,1,revision,target,baseline);
    }
    @Test void nativeSaveOwnsInitialHealthAndNativeChangesDoNotEcho() {
        assertEquals(4,sync(20,1,4,0));
        assertEquals(3,sync(4,2,3,0));
        assertEquals(3,sync(3,2,3,0));
        assertEquals(0,exchange.snapshot().delta());
    }
    @Test void minecraftDamageIsCountedOnceAndAcknowledgmentDoesNotRepeatIt() {
        sync(6,1,6,0);
        assertEquals(4,sync(4,1,6,0));
        assertEquals(-2,exchange.snapshot().delta());
        assertEquals(4,sync(4,2,4,-2));
        assertEquals(4,sync(4,2,4,-2));
        assertEquals(-2,exchange.snapshot().delta());
    }
    @Test void simultaneousMinecraftHitAndNativeHeartPickupBothSurvive() {
        sync(3,1,3,0);
        assertEquals(3,sync(1,2,5,0));
        assertEquals(-2,exchange.snapshot().delta());
        assertEquals(3,sync(3,3,3,-2));
    }
    @Test void nativeDamageWinsOverMinecraftHealing() {
        sync(4,1,4,0);
        assertEquals(2,sync(5,2,2,0));
        assertEquals(0,exchange.snapshot().delta());
        assertEquals(2,sync(2,2,2,0));
    }
    @Test void minecraftHealingIsRejectedEvenWithoutANewNativeRevision() {
        sync(3,1,3,0);
        assertEquals(3,sync(6,1,3,0));
        assertEquals(0,exchange.snapshot().delta());
        assertEquals(3,sync(4,1,3,0));
        assertEquals(2,sync(2,1,3,0));
        assertEquals(-1,exchange.snapshot().delta());
    }
    @Test void healingCannotEraseUnacknowledgedMinecraftDamage() {
        sync(6,1,6,0);
        assertEquals(4,sync(4,1,6,0));
        assertEquals(4,sync(6,1,6,0));
        assertEquals(-2,exchange.snapshot().delta());
        assertEquals(4,sync(4,2,4,-2));
    }
    @Test void staleMinecraftHealthCannotReviveANativeDeath() {
        sync(4,1,4,0);
        assertEquals(0,sync(4,2,0,0));
        assertEquals(0,sync(6,2,0,0));
        assertEquals(0,exchange.snapshot().delta());
    }
    @Test void capacityChangeClampsWithoutBecomingAnExtraHit() {
        exchange.reconcile(player,20,20,1,1,20,0);
        assertEquals(6,exchange.reconcile(player,20,6,1,2,6,0));
        exchange.reconcile(player,6,6,1,2,6,0);
        assertEquals(0,exchange.snapshot().delta());
        assertEquals(8,exchange.reconcile(player,6,8,1,3,8,0));
    }
    @Test void newSaveAndNewPlayerDiscardUnrelatedHealth() {
        sync(6,1,6,0);sync(3,1,6,0);
        assertEquals(4,exchange.reconcile(player,3,6,2,1,4,0));
        assertEquals(0,exchange.snapshot().delta());
        assertEquals(4,exchange.reconcile(new Object(),20,6,2,1,4,0));
        assertEquals(0,exchange.snapshot().delta());
    }
    @Test void deathAndRespawnRetainTheNativeHealthDecision() {
        sync(6,1,6,0);assertEquals(0,sync(0,1,6,0));
        assertEquals(-6,exchange.snapshot().delta());
        assertEquals(0,sync(0,2,0,-6));
        assertEquals(6,exchange.reconcile(new Object(),20,6,1,3,6,-6));
        assertEquals(-6,exchange.snapshot().delta());
    }
    @Test void malformedAndUninitializedCommandsCannotAlterHealth() {
        assertEquals(5,exchange.reconcile(player,5,6,0,1,2,0));
        assertEquals(5,exchange.reconcile(player,5,6,1,0,2,0));
        assertEquals(5,exchange.reconcile(player,5,6,1,1,Float.NaN,0));
        assertEquals(5,exchange.reconcile(player,5,6,1,1,2,Double.NaN));
        assertEquals(0,exchange.snapshot().session());
    }
}
