package dev.sohcraft.item;

import com.google.gson.Gson;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.List;

/** Asset references and vanilla item IDs only; original assets stay in the local game archive. */
public record ItemDefinition(int id, String key, String name, List<String> displayLists, String icon, List<String> excludedTextures) {
    public ItemDefinition { excludedTextures = excludedTextures == null ? List.of() : List.copyOf(excludedTextures); }
    public ItemDefinition(int id, String key, String name, List<String> displayLists, String icon) { this(id, key, name, displayLists, icon, List.of()); }
    public static final List<ItemDefinition> ALL;
    static {
        try (var in = ItemDefinition.class.getResourceAsStream("/assets/sohcraft/oot-items.json")) {
            if (in == null) throw new IllegalStateException("Missing Zelda item catalog");
            ALL = List.of(new Gson().fromJson(new InputStreamReader(in, StandardCharsets.UTF_8), ItemDefinition[].class));
        } catch (Exception e) { throw new ExceptionInInitializerError(e); }
    }
    public static ItemDefinition byId(int id) { return ALL.stream().filter(d -> d.id == id).findFirst().orElse(null); }
    public boolean usable() { return id != 0x2C && id <= 0x46 || id == 0x55 || id == 0x59 || id >= 0x5A && id <= 0x65; }
    public boolean sword() { return id >= 0x3B && id <= 0x3D || id == 0x55; }
    public boolean shield() { return id >= 0x3E && id <= 0x40; }
    public boolean bow() { return id==3||id==6||id==4||id==12||id==18||id>=0x38&&id<=0x3A; }
    public boolean projectileTool(){return id==10||id==11||id==14;}
    public boolean clickFiredTool(){return projectileTool();}
    public boolean minecraftWeapon() {return bow()||sword()||shield()||id==0||id==17;}
    public boolean heldUse() { return id == 3 || id == 4 || id == 12 || id == 18 || id == 6 || id >= 0x38 && id <= 0x3A; }
}
