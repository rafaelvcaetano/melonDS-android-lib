/*
    Copyright 2016-2025 melonDS team

    This file is part of melonDS.

    melonDS is free software: you can redistribute it and/or modify it under
    the terms of the GNU General Public License as published by the Free
    Software Foundation, either version 3 of the License, or (at your option)
    any later version.

    melonDS is distributed in the hope that it will be useful, but WITHOUT ANY
    WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
    FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with melonDS. If not, see http://www.gnu.org/licenses/.
*/

#ifndef WIFIAP_H
#define WIFIAP_H

#include <cstddef>
#include <mutex>
#include <vector>
#include "types.h"

namespace melonDS
{
class Wifi;

struct ScannedAP
{
    u8 BSSID[6];
    char SSID[33];     // Null-terminated, max 32 bytes
    u8 SSIDLen;
    u8 Channel;        // 2.4 GHz channel (1-13)
    s8 RSSI;           // Signal strength in dBm
    bool Encrypted;    // Sets Privacy bit in Capability Info
};

class WifiAP
{
public:
    WifiAP(Wifi* client, void* userdata);
    ~WifiAP();
    void Reset();

    static const char* APName;
    static const u8 APMac[6];
    static const u8 APChannel;

    void MSTimer();

    // packet format: 12-byte TX header + original 802.11 frame
    int SendPacket(const u8* data, int len);
    int RecvPacket(u8* data);

    void SetScannedAPs(const std::vector<ScannedAP>& aps);
    void SetPassiveScanEnabled(bool enabled);
    bool IsPassiveScanEnabled() const;

    // RSSI word (MAX | MIN << 8) for the most recently returned frame.
    u16 GetLastPacketRSSI() const { return LastPacketRSSI; }

private:
    Wifi* Client;
    void* UserData;

    u64 USCounter;

    u16 SeqNo;

    bool BeaconDue;
    int LastActiveChannel;
    u16 LastPacketRSSI;

    // pending probe responses for scanned APs
    bool ProbeResponseDue;
    u8 ProbeChannel;
    u8 ProbeRequester[6];

    u8 PacketBuffer[2048];
    int PacketLen;
    int RXNum;

    u8 LANBuffer[2048];

    std::vector<ScannedAP> ScannedAPs;
    std::vector<u64> ScannedAPLastSent;
    std::size_t ScannedCursor;
    u64 LastScannedFrameUS;
    mutable std::mutex ScannedAPsMutex;
    bool PassiveScanEnabled;

    // this is a lazy AP, we only keep track of one client
    // 0=disconnected 1=authenticated 2=associated
    int ClientStatus;

    int HandleManagementFrame(const u8* data, int len, u8 channel);
};

}
#endif
