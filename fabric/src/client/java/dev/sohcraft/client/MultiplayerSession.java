package dev.sohcraft.client;

import dev.sohcraft.SoHCraft;
import net.fabricmc.loader.api.FabricLoader;
import net.fabricmc.fabric.api.client.command.v2.*;
import net.minecraft.client.Minecraft;
import net.minecraft.network.chat.Component;
import net.minecraft.server.MinecraftServer;
import static net.fabricmc.fabric.api.client.command.v2.ClientCommands.*;

/** e4mc owns the tunnel; SoHCraft owns the mirrored world and player-specific native bridge. */
public final class MultiplayerSession {
    private static String domain;
    private static final java.util.regex.Pattern DOMAIN=java.util.regex.Pattern.compile("[a-z0-9-]+(?:\\.[a-z0-9-]+)*\\.e4mc\\.link",java.util.regex.Pattern.CASE_INSENSITIVE);
    public static void init(){
        ClientCommandRegistrationCallback.EVENT.register((dispatcher,context)->dispatcher.register(literal("sohcraft")
            .then(literal("host").executes(c->{Minecraft.getInstance().execute(MultiplayerSession::host);return 1;}))
            .then(literal("stop").executes(c->{Minecraft.getInstance().execute(()->tunnelCommand("stop"));return 1;}))
            .then(literal("status").executes(c->{status();return 1;}))
            .then(literal("join").then(argument("address",com.mojang.brigadier.arguments.StringArgumentType.greedyString())
                .executes(c->{String address=com.mojang.brigadier.arguments.StringArgumentType.getString(c,"address");
                    Minecraft.getInstance().execute(()->MirrorWorld.joinFriend(Minecraft.getInstance(),address));return 1;})))
            .then(literal("leave").executes(c->{Minecraft.getInstance().execute(()->MirrorWorld.leaveFriend(Minecraft.getInstance()));return 1;}))));
        net.fabricmc.fabric.api.client.networking.v1.ClientPlayConnectionEvents.DISCONNECT.register((handler,mc)->domain=null);
    }
    private static void say(String message){Minecraft.getInstance().gui.hud.getChat().addClientSystemMessage(Component.literal(message));}
    public static void host(){
        var mc=Minecraft.getInstance();var server=mc.getSingleplayerServer();
        if(server==null || !server.getWorldData().getLevelName().equals(SoHCraft.WORLD_NAME)){
            say("Return to your own SoHCraft world with /leave before hosting.");return;
        }
        if(!FabricLoader.getInstance().isModLoaded("e4mc")){say("Install the packaged e4mc mod in this Prism instance before hosting.");return;}
        if(server.isPublished()){AnchorClient.host();tunnelCommand("restart");return;}
        domain=null;
        // Keep Minecraft authentication enabled. Offline login is only available in the isolated test harness.
        server.setUsesAuthentication(true);
        boolean ok=server.publishServer(MinecraftServer.MultiplayerScope.LAN,false,net.minecraft.util.HttpUtil.getAvailablePort());
        if(ok)AnchorClient.host();
        say(ok?"World shared. Anchor is connecting Zelda progress in a separate co-op save; e4mc will show the address. Friends need SoHCraft 0.2.19 and their own SoH.":"Minecraft could not open the LAN server.");
    }
    private static void tunnelCommand(String action){
        var mc=Minecraft.getInstance();var server=mc.getSingleplayerServer();
        if(server==null||!server.isPublished()||mc.player==null){say("Your own world is not shared.");return;}
        if(!FabricLoader.getInstance().isModLoaded("e4mc")){say("e4mc is not installed.");return;}
        domain=null;var id=mc.player.getUUID();
        server.execute(()->{
            var player=server.getPlayerList().getPlayer(id);
            if(player!=null)server.getCommands().performPrefixedCommand(player.createCommandSourceStack(),"e4mc "+action);
        });
        if(action.equals("stop"))say("Internet sharing stopped. The world remains available on your LAN until you leave it.");
    }
    public static void onChat(Component message){
        var server=Minecraft.getInstance().getSingleplayerServer();
        if(server==null||!server.isPublished())return;
        if(message.getContents() instanceof net.minecraft.network.chat.contents.TranslatableContents contents
            && contents.getKey().startsWith("text.e4mc")){
            var matcher=DOMAIN.matcher(message.getString());
            if(matcher.find()){domain=matcher.group().toLowerCase(java.util.Locale.ROOT);SoHCraft.LOG.info("SoHCraft: e4mc host address {}",domain);}
            for(var part:message.toFlatList()){
                var click=part.getStyle().getClickEvent();
                if(click instanceof net.minecraft.network.chat.ClickEvent.CopyToClipboard copy){
                    matcher=DOMAIN.matcher(copy.value());
                    if(matcher.find())domain=matcher.group().toLowerCase(java.util.Locale.ROOT);
                }
            }
        }
    }
    public static void status(){
        var mc=Minecraft.getInstance();var server=mc.getSingleplayerServer();
        if(server==null){say("Joined "+MirrorWorld.friendAddress(mc)+". Anchor shares Zelda progress in a separate co-op save; enemy simulations remain local.");return;}
        if(!server.isPublished()){say("Solo. Type /sohcraft host to share using e4mc.");return;}
        say("LAN shared; "+server.getPlayerList().getPlayerCount()+" player(s). "+(domain==null?"Waiting for an e4mc address; check its chat messages.":"Friends can /join "+domain));
        if(domain!=null)mc.gui.hud.getChat().addClientSystemMessage(Component.literal("Copy address: "+domain)
            .withStyle(style->style.withClickEvent(new net.minecraft.network.chat.ClickEvent.CopyToClipboard(domain))));
    }
}
