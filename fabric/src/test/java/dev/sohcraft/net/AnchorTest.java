package dev.sohcraft.net;

import com.google.gson.*;
import dev.sohcraft.link.*;
import java.lang.foreign.Arena;
import java.lang.foreign.ValueLayout;
import org.junit.jupiter.api.Test;
import static org.junit.jupiter.api.Assertions.*;

class AnchorTest {
    @Test void saveNamespaceIsOnlyUuid(){
        assertTrue(AnchorProtocol.validKey("01234567-89ab-cdef-0123-456789abcdef"));
        for(String key:new String[]{"../Save","C:/Save","01234567-89AB-cdef-0123-456789abcdef","","0123456789abcdef"})assertFalse(AnchorProtocol.validKey(key));
    }
    @Test void onlyProgressPacketsAreAccepted(){
        assertNotNull(AnchorProtocol.parse("{\"type\":\"SET_FLAG\"}"));
        for(String data:new String[]{"[]","bad JSON","{\"type\":0}","{\"type\":\"EXEC_COMMAND\"}","{\"type\":\"DAMAGE_PLAYER\"}"})assertNull(AnchorProtocol.parse(data));
    }
    @Test void oversizedUtf8PacketsAreRejected(){assertNull(AnchorProtocol.parse("{\"type\":\"SET_FLAG\",\"x\":\""+"\u00e9".repeat(140000)+"\"}"));}
    @Test void authenticatedIdentityAndSessionOverrideClaims(){
        var input=JsonParser.parseString("{\"type\":\"SET_FLAG\",\"clientId\":1,\"targetClientId\":4,\"targetTeamId\":\"other\",\"queue\":[\"bad\"]}").getAsJsonObject();
        var result=AnchorProtocol.stamp(input,"key",8);
        assertEquals(8,result.get("clientId").getAsInt());assertEquals("key",result.get("sohcraftSession").getAsString());
        assertFalse(result.has("targetClientId"));assertFalse(result.has("targetTeamId"));assertFalse(result.has("queue"));assertEquals(1,input.get("clientId").getAsInt());
    }
    @Test void questTypeAndRandomizerSeedMustMatch(){
        var host=JsonParser.parseString("{\"seed\":7,\"sohcraftQuest\":2,\"isSaveLoaded\":true}").getAsJsonObject();
        assertTrue(AnchorProtocol.compatible(host,host.deepCopy()));
        for(String data:new String[]{"{}","{\"seed\":8,\"sohcraftQuest\":2}","{\"seed\":7,\"sohcraftQuest\":1}"})assertFalse(AnchorProtocol.compatible(host,JsonParser.parseString(data).getAsJsonObject()));
    }
    @Test void previousOrMalformedSessionNonceIsRejected(){
        assertTrue(AnchorProtocol.nonceMatches(JsonParser.parseString("{\"sohcraftNonce\":91}").getAsJsonObject(),91));
        for(String json:new String[]{"{}","{\"sohcraftNonce\":90}","{\"sohcraftNonce\":91.9}","{\"sohcraftNonce\":{}}","{\"sohcraftNonce\":\"91\"}"})
            assertFalse(AnchorProtocol.nonceMatches(JsonParser.parseString(json).getAsJsonObject(),91));
    }
    @Test void malformedClientMetadataCannotPoisonMembership(){
        var valid=JsonParser.parseString("{\"seed\":0,\"sohcraftQuest\":0,\"isSaveLoaded\":true}").getAsJsonObject();
        assertTrue(AnchorProtocol.validState(valid));
        for(String field:new String[]{"seed","sohcraftQuest","isSaveLoaded","clientVersion","color","online","sceneNum"}){
            var bad=valid.deepCopy();bad.add(field,new JsonObject());assertFalse(AnchorProtocol.validState(bad));
        }
        var unloaded=valid.deepCopy();unloaded.addProperty("isSaveLoaded",false);assertFalse(AnchorProtocol.compatible(valid,unloaded));
    }
    @Test void ringPreservesUtf8AndOrder(){try(var arena=Arena.ofConfined()){
        var memory=arena.allocate(1024,8);assertTrue(AnchorMemory.write(memory,0,1024,"Anchor \u2665"));assertTrue(AnchorMemory.write(memory,0,1024,"second"));
        assertEquals("Anchor \u2665",AnchorMemory.read(memory,0,1024));assertEquals("second",AnchorMemory.read(memory,0,1024));assertNull(AnchorMemory.read(memory,0,1024));
    }}
    @Test void ringWrapsWithoutLosingPackets(){try(var arena=Arena.ofConfined()){
        var memory=arena.allocate(1024,8);
        for(int i=0;i<1000;i++){String packet="packet "+i+" "+"x".repeat(i%89);assertTrue(AnchorMemory.write(memory,0,1024,packet));assertEquals(packet,AnchorMemory.read(memory,0,1024));}
    }}
    @Test void fullRingAndInvalidLengthsAreBounded(){try(var arena=Arena.ofConfined()){
        var memory=arena.allocate(1024,8);assertTrue(AnchorMemory.write(memory,0,1024,"x".repeat(800)));assertFalse(AnchorMemory.write(memory,0,1024,"x".repeat(200)));
        assertEquals(800,AnchorMemory.read(memory,0,1024).length());assertFalse(AnchorMemory.write(memory,0,1024,""));
        memory.fill((byte)0);memory.set(ValueLayout.JAVA_LONG,0,16);memory.set(ValueLayout.JAVA_INT,128,-1);
        assertNull(AnchorMemory.read(memory,0,1024));assertEquals(16,memory.get(ValueLayout.JAVA_LONG,64));
    }}
    @Test void largePacketCanRetryAfterWrappingAnEmptyRing(){try(var arena=Arena.ofConfined()){
        var memory=arena.allocate(1024,8);assertTrue(AnchorMemory.write(memory,0,1024,"x".repeat(512)));
        assertNotNull(AnchorMemory.read(memory,0,1024));assertFalse(AnchorMemory.write(memory,0,1024,"x".repeat(800)));
        assertNull(AnchorMemory.read(memory,0,1024));assertTrue(AnchorMemory.write(memory,0,1024,"x".repeat(800)));
        assertEquals(800,AnchorMemory.read(memory,0,1024).length());
    }}
    @Test void controlNonceIsSeparateFromLocalAcknowledgementEpoch(){try(var arena=Arena.ofConfined()){
        var memory=arena.allocate(Proto.MAPPING_BYTES,8);String key="01234567-89ab-cdef-0123-456789abcdef";
        AnchorMemory.control(memory,2,4,13,key,753);
        assertEquals(2,memory.get(ValueLayout.JAVA_INT,Proto.OFF_COOP_CONTROL+4));assertEquals(753,memory.get(ValueLayout.JAVA_INT,Proto.OFF_COOP_CONTROL+56));
        memory.set(ValueLayout.JAVA_INT,Proto.OFF_COOP_CONTROL+68,13);memory.set(ValueLayout.JAVA_INT,Proto.OFF_COOP_CONTROL+72,2);
        assertEquals(2,AnchorMemory.status(memory,13));assertEquals(1,AnchorMemory.status(memory,14));
    }}
    static JsonObject pose(){
        var p=JsonParser.parseString("{\"type\":\"PLAYER_UPDATE\",\"clientId\":2,\"sceneNum\":0,\"entranceIndex\":0,\"linkAge\":1,\"sohcraftWorld\":42,\"sohcraftSteve\":false,\"posRot\":{\"pos\":{\"x\":1,\"y\":2,\"z\":3},\"rot\":{\"x\":0,\"y\":0,\"z\":0}},\"prevTransl\":{\"x\":0,\"y\":0,\"z\":0},\"upperLimbRot\":{\"x\":0,\"y\":0,\"z\":0},\"movementFlags\":0,\"currentBoots\":0,\"currentShield\":0,\"currentTunic\":0,\"stateFlags1\":0,\"stateFlags2\":0,\"buttonItem0\":255,\"itemAction\":0,\"heldItemAction\":0,\"modelGroup\":3,\"invincibilityTimer\":0,\"unk_862\":0,\"unk_85C\":0,\"actionVar1\":0}").getAsJsonObject();
        var joints=new JsonArray();for(int i=0;i<72;i++)joints.add(0);p.add("jointTable",joints);return p;
    }
    @Test void liveSkeletonPacketsUseBoundedNativeFields(){
        var p=pose();assertNotNull(AnchorProtocol.parse(p.toString()));
        for(String field:new String[]{"sohcraftSteve","jointTable","posRot","modelGroup","currentBoots","linkAge","stateFlags1"}){
            var bad=p.deepCopy();bad.add(field,new JsonObject());assertNull(AnchorProtocol.parse(bad.toString()));
        }
        var bad=p.deepCopy();bad.addProperty("modelGroup",16);assertFalse(AnchorProtocol.validPlayer(bad));
        bad=p.deepCopy();bad.getAsJsonArray("jointTable").set(0,new JsonPrimitive(32768));assertFalse(AnchorProtocol.validPlayer(bad));
        bad=p.deepCopy();bad.getAsJsonObject("posRot").getAsJsonObject("pos").addProperty("x",Double.NaN);assertFalse(AnchorProtocol.validPlayer(bad));
    }
    @Test void remoteRepresentationFollowsModeSceneAndFreshness(){
        var players=new RemotePlayers();var uuid=java.util.UUID.randomUUID();var p=pose();p.addProperty("sohcraftUuid",uuid.toString());
        players.accept(p,100);assertTrue(players.nativeLink(uuid,42,101));assertFalse(players.nativeLink(uuid,43,101));
        p.addProperty("sohcraftSteve",true);players.accept(p,102);assertFalse(players.nativeLink(uuid,42,103));
        p.addProperty("sohcraftSteve",false);players.accept(p,104);assertFalse(players.nativeLink(uuid,42,3105));
        players.accept(p,3200);players.clear();assertFalse(players.nativeLink(uuid,42,3201));
    }
    @Test void forgedOrIncompleteRepresentationCannotHideSteve(){
        var players=new RemotePlayers();var uuid=java.util.UUID.randomUUID();var p=pose();
        players.accept(p,100);assertFalse(players.nativeLink(uuid,42,101));
        p.addProperty("sohcraftUuid",uuid.toString());p.getAsJsonArray("jointTable").remove(0);
        players.accept(p,100);assertFalse(players.nativeLink(uuid,42,101));
    }
}
