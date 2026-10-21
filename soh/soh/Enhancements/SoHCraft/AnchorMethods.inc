
void Anchor::BeginSoHCraftTransport(uint32_t clientId,std::function<void(nlohmann::json)> send) {
    if(isEnabled&&!sohcraftTransport) Disable();
    EndSoHCraftTransport();
    ownClientId=clientId;roomState={1,0,1,1,1};
    sohcraftTransport=std::move(send);isEnabled=isConnected=true;RegisterHooks();
    SendPacket_UpdateClientState();SendPacket_RequestTeamState();
}
void Anchor::EndSoHCraftTransport() {
    if(!sohcraftTransport)return;
    isEnabled=isConnected=false;sohcraftTransport={};clients.clear();RefreshClientActors();RegisterHooks();
    {std::lock_guard lock(incomingPacketQueueMutex);std::queue<nlohmann::json>().swap(incomingPacketQueue);}
    {std::lock_guard lock(outgoingPacketQueueMutex);std::queue<nlohmann::json>().swap(outgoingPacketQueue);}
}
