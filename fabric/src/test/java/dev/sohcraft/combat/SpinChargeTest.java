package dev.sohcraft.combat;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;
class SpinChargeTest {
    @Test void ignoresTapsAndUsesMeasuredChargeThresholds(){assertEquals(0,SpinCharge.level(9));assertEquals(1,SpinCharge.level(10));assertEquals(1,SpinCharge.level(19));assertEquals(2,SpinCharge.level(20));assertEquals(2,SpinCharge.level(39));assertEquals(3,SpinCharge.level(40));}
    @Test void scalesReachWithNativeAge(){assertEquals(SpinCharge.radius(3,0)*44.0/68.0,SpinCharge.radius(3,1),1e-9);assertTrue(SpinCharge.radius(3,0)>SpinCharge.radius(2,0));assertTrue(SpinCharge.radius(2,0)>SpinCharge.radius(1,0));}
    @Test void chargedKokiriReachMatchesOriginalThunderCylinder(){assertEquals(1.25,SpinCharge.radius(2,1,59));assertEquals(2.5,SpinCharge.radius(3,1,59));}
    @Test void masterAndGiantReachMatchTheirOriginalThunderCylinder(){for(int sword:new int[]{60,61,85}){assertEquals(2.5,SpinCharge.radius(2,0,sword));assertEquals(5.0,SpinCharge.radius(3,0,sword));}}
    @Test void quickSpinRetainsItsAgeScaledSwordReach(){assertEquals(SpinCharge.radius(1,1),SpinCharge.radius(1,1,59));assertEquals(SpinCharge.radius(1,0),SpinCharge.radius(1,0,60));}
}
