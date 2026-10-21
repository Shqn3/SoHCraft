package dev.sohcraft.net;

import dev.sohcraft.link.*;
import java.io.*;
import java.lang.foreign.Arena;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.concurrent.*;
import org.junit.jupiter.api.Test;
import static java.lang.foreign.ValueLayout.*;
import static org.junit.jupiter.api.Assertions.*;

class OnlineTest {
    @Test void hostModes(){
        assertEquals(Proto.COOP_STORY,OnlineProtocol.parseMode(null));
        assertEquals(Proto.COOP_STORY,OnlineProtocol.parseMode("Story"));
        assertEquals(Proto.COOP_MMO,OnlineProtocol.parseMode("mmo"));
        assertEquals(0,OnlineProtocol.parseMode("pvp"));
        assertFalse(OnlineProtocol.validMode(0));assertFalse(OnlineProtocol.validMode(3));
    }
    @Test void sessionKeysAreLowercaseUuids(){
        assertTrue(OnlineProtocol.validKey("0f0e5c1a-1b2c-4d5e-8f90-a1b2c3d4e5f6"));
        for(String key:Arrays.asList(null,"","0F0E5C1A-1B2C-4D5E-8F90-A1B2C3D4E5F6","0f0e5c1a1b2c4d5e8f90a1b2c3d4e5f6","../../saves"))
            assertFalse(OnlineProtocol.validKey(key));
    }
    @Test void streamMessagesAreBounded(){
        assertTrue(OnlineProtocol.validStream(1,OnlineProtocol.OPEN,new byte[0]));
        assertTrue(OnlineProtocol.validStream(1,OnlineProtocol.DATA,new byte[OnlineProtocol.MAX_CHUNK]));
        assertFalse(OnlineProtocol.validStream(1,OnlineProtocol.DATA,new byte[OnlineProtocol.MAX_CHUNK+1]));
        assertFalse(OnlineProtocol.validStream(1,OnlineProtocol.DATA,new byte[0]));
        assertFalse(OnlineProtocol.validStream(1,OnlineProtocol.OPEN,new byte[1]));
        assertFalse(OnlineProtocol.validStream(0,OnlineProtocol.CLOSE,new byte[0]));
        assertFalse(OnlineProtocol.validStream(1,7,new byte[0]));
    }
    @Test void coopBlocksMatchNativeLayout(){
        // Protocol.h: CoopControl/CoopStatus 64 bytes each, CoopPlayers at +128, mapping ends 1 KiB after control.
        assertEquals(Proto.OFF_COOP_CONTROL+64,Proto.OFF_COOP_STATUS);
        assertEquals(Proto.OFF_COOP_CONTROL+128,Proto.OFF_COOP_PLAYERS);
        assertEquals(Proto.OFF_COOP_CONTROL+1024,Proto.MAPPING_BYTES);
        assertTrue(Proto.OFF_COOP_PLAYERS+8+32+(long)Proto.MAX_COOP_NAMES*Proto.COOP_NAME_BYTES<=Proto.MAPPING_BYTES);
        try(var arena=Arena.ofConfined()){
            var s=arena.allocate(Proto.MAPPING_BYTES,8);
            String key="0f0e5c1a-1b2c-4d5e-8f90-a1b2c3d4e5f6";
            CoopMemory.control(s,Proto.COOP_GUEST,41234,9,key,Proto.COOP_MMO);
            long p=Proto.OFF_COOP_CONTROL;
            assertEquals(2,s.get(JAVA_INT,p));assertEquals(Proto.COOP_GUEST,s.get(JAVA_INT,p+4));
            assertEquals(41234,s.get(JAVA_INT,p+8));assertEquals(9,s.get(JAVA_INT,p+12));
            assertEquals(key,new String(s.asSlice(p+16,36).toArray(JAVA_BYTE),StandardCharsets.UTF_8));
            assertEquals(0,s.get(JAVA_BYTE,p+16+36));assertEquals(Proto.COOP_MMO,s.get(JAVA_INT,p+56));
            CoopMemory.players(s,"Host",List.of("Alex","Steve"));
            long q=Proto.OFF_COOP_PLAYERS;
            assertEquals(2,s.get(JAVA_INT,q+4));
            assertEquals("Host",new String(s.asSlice(q+8,4).toArray(JAVA_BYTE),StandardCharsets.UTF_8));
            assertEquals("Steve",new String(s.asSlice(q+40+32,5).toArray(JAVA_BYTE),StandardCharsets.UTF_8));
            // SoH writes status; an older epoch still reads as waiting for a save.
            long r=Proto.OFF_COOP_STATUS;s.set(JAVA_INT,r+4,9);s.set(JAVA_INT,r+8,Proto.COOP_IN_PARTY);s.set(JAVA_INT,r+12,50123);
            assertEquals(new CoopMemory.Status(Proto.COOP_IN_PARTY,50123),CoopMemory.status(s,9));
            assertEquals(Proto.COOP_WAITING_FOR_SAVE,CoopMemory.status(s,10).state());
        }
    }
    @Test void steveNamesExpireWithTheirView(){
        var players=new RemotePlayers();var a=UUID.randomUUID();var b=UUID.randomUUID();
        players.accept(a,"Alex",true,5,1000);players.accept(b,"Link",false,5,1000);
        assertEquals(List.of("Alex"),players.steveNames(2000));
        assertTrue(players.nativeLink(b,5,2000));assertFalse(players.nativeLink(b,6,2000));assertFalse(players.nativeLink(a,5,2000));
        assertEquals(List.of(),players.steveNames(5000));
    }
    @Test void pipeRelaysBothWaysInOrderAndCloses() throws Exception {
        try(var server=new ServerSocket(0,1,InetAddress.getLoopbackAddress())){
            var received=new LinkedBlockingQueue<byte[]>();var closed=new CountDownLatch(1);
            var pipe=OnlinePipe.connect(server.getLocalPort(),new OnlinePipe.Sink(){
                public void data(byte[] bytes){received.add(bytes);}
                public void closed(){closed.countDown();}
            });
            // Written before the connection exists: must arrive first, in order.
            for(int i=0;i<50;i++)pipe.write(("m"+i+";").getBytes(StandardCharsets.UTF_8));
            try(var peer=server.accept()){
                peer.setSoTimeout(5000);
                var expected=new StringBuilder();for(int i=0;i<50;i++)expected.append("m").append(i).append(';');
                var in=new DataInputStream(peer.getInputStream());byte[] got=new byte[expected.length()];in.readFully(got);
                assertEquals(expected.toString(),new String(got,StandardCharsets.UTF_8));
                peer.getOutputStream().write("hello".getBytes(StandardCharsets.UTF_8));peer.getOutputStream().flush();
                var sb=new StringBuilder();
                while(sb.length()<5){var chunk=received.poll(5,TimeUnit.SECONDS);assertNotNull(chunk);sb.append(new String(chunk,StandardCharsets.UTF_8));}
                assertEquals("hello",sb.toString());
            }
            assertTrue(closed.await(5,TimeUnit.SECONDS),"peer close reaches the sink");
            assertTrue(pipe.isClosed());
        }
    }
}
