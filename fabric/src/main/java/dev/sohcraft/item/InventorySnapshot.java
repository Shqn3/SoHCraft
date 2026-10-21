package dev.sohcraft.item;

import dev.sohcraft.link.Proto;
import dev.sohcraft.link.SkyLink;
import java.lang.foreign.MemorySegment;
import java.lang.foreign.ValueLayout;
import java.lang.invoke.VarHandle;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;

/** Immutable seqlock snapshot; never accepts a half-written inventory or an inactive title screen. */
public record InventorySnapshot(int session, int revision, int selectedItem, int age, int dungeon,
        int equipment, int upgrades, int quest, int rupees, int magic, int[] counts, byte[] slots, String assetDirectory,
        byte[] buttons, byte[] ammo, int consumeAck, String profileKey) {
    public InventorySnapshot(int session,int revision,int selectedItem,int age,int dungeon,int equipment,int upgrades,int quest,
            int rupees,int magic,int[] counts,byte[] slots,String assetDirectory,byte[] buttons,byte[] ammo,int consumeAck) {
        this(session,revision,selectedItem,age,dungeon,equipment,upgrades,quest,rupees,magic,counts,slots,assetDirectory,buttons,ammo,consumeAck,"");
    }
    private static final VarHandle INT = ValueLayout.JAVA_INT.varHandle();
    public static InventorySnapshot read() {
        if (!SkyLink.active()) return null;
        MemorySegment s = SkyLink.segment();
        if (s == null) return null;
        for (int attempt=0; attempt<4; attempt++) {
            int seq=(int)INT.getAcquire(s,Proto.OFF_INVENTORY);
            if ((seq&1)!=0) continue;
            byte[] bytes=s.asSlice(Proto.OFF_INVENTORY,Proto.INVENTORY_BYTES).toArray(ValueLayout.JAVA_BYTE);
            java.lang.invoke.VarHandle.acquireFence();
            if (seq!=(int)INT.getAcquire(s,Proto.OFF_INVENTORY)) continue;
            return decode(bytes);
        }
        return null;
    }
    public static InventorySnapshot decode(byte[] bytes) {
        if(bytes.length!=Proto.INVENTORY_BYTES) throw new IllegalArgumentException("inventory length");
        ByteBuffer b=ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN);
        if((b.getInt(12)&1)==0) return null;
        int[] counts=new int[Proto.ITEM_COUNT];
        for(int i=0;i<counts.length;i++) counts[i]=Short.toUnsignedInt(b.getShort(48+i*2));
        byte[] slots=new byte[24];System.arraycopy(bytes,368,slots,0,24);
        int end=448;while(end<1472 && bytes[end]!=0) end++;
        return new InventorySnapshot(b.getInt(4),b.getInt(8),b.getInt(16),b.getInt(20),b.getInt(24),b.getInt(28),
            b.getInt(32),b.getInt(36),b.getInt(40),b.getInt(44),counts,slots,new String(bytes,448,end-448,StandardCharsets.UTF_8),
            java.util.Arrays.copyOfRange(bytes,1472,1476),java.util.Arrays.copyOfRange(bytes,392,408),b.getInt(1480),
            new String(bytes,1488,32,StandardCharsets.US_ASCII).replace("\0", ""));
    }
    public byte[] networkBytes() {
        byte[] bytes=new byte[Proto.INVENTORY_BYTES];
        ByteBuffer b=ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN);
        b.putInt(4,session);b.putInt(8,revision);b.putInt(12,1);b.putInt(16,selectedItem);b.putInt(20,age);
        b.putInt(24,dungeon);b.putInt(28,equipment);b.putInt(32,upgrades);b.putInt(36,quest);b.putInt(40,rupees);b.putInt(44,magic);
        for(int i=0;i<Proto.ITEM_COUNT;i++)b.putShort(48+i*2,(short)count(i));
        System.arraycopy(slots,0,bytes,368,24);System.arraycopy(ammo,0,bytes,392,16);
        System.arraycopy(buttons,0,bytes,1472,4);b.putInt(1480,consumeAck);
        if(validProfileKey())System.arraycopy(profileKey.getBytes(StandardCharsets.US_ASCII),0,bytes,1488,32);
        return bytes; // The entire local asset-directory range stays zero.
    }
    public boolean validProfileKey() { return profileKey!=null && profileKey.matches("[0-9a-f]{32}"); }
    public int count(int item) { return item>=0 && item<counts.length ? counts[item] : 0; }
    public int slot(int item) { for(int i=0;i<slots.length;i++) if(Byte.toUnsignedInt(slots[i])==item) return i;return 255; }
    public boolean owns(int item) {
        if(item==ItemIds.BOMB||item==ItemIds.BOMBCHU)return slot(item)!=255;
        if(item>=0x38&&item<=0x3A)return count(3)>0&&count(new int[]{4,12,18}[item-0x38])>0;
        return count(item)>0;
    }
    public java.util.Set<Integer> loadout() {
        var items=new java.util.LinkedHashSet<Integer>();
        for(byte button:buttons){int id=Byte.toUnsignedInt(button);if(id==0x3D&&!owns(id)&&owns(0x55))id=0x55;if(owns(id)&&ItemDefinition.byId(id)!=null)items.add(id);}
        return items;
    }
    public int shield() {int value=(equipment>>>20)&15;return value>=1&&value<=3&&owns(0x3D+value)?0x3D+value:255;}
    public int ammo(int slot) {return slot>=0&&slot<ammo.length?Byte.toUnsignedInt(ammo[slot]):0;}
}
