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

#ifndef WIFIAPFRAME_H
#define WIFIAPFRAME_H

#include <cstring>
#include "types.h"

namespace melonDS
{
namespace WifiAPFrame
{

// The value melonDS historically used for the RX header RSSI field (0x4080).
constexpr u16 DefaultRSSI = 0x4080;

// Encodes an Android RSSI value (in dBm) into the DS wireless chip's RX
// header format. Byte 0 is MAX RSSI, byte 1 is MIN RSSI. Each byte carries
// a 6-bit value in bits 2..7; the firmware decodes it as (value >> 2) + 25
// when bit 1 is clear.
inline u16 EncodeRSSIWord(s8 rssi)
{
    int dbm = (int) rssi;
    if (dbm < -100) dbm = -100;
    if (dbm > -30) dbm = -30;

    // Map -100..-30 dBm into a 0..63 scale.
    int strength = ((dbm + 100) * 63 + 35) / 70;
    if (strength < 0) strength = 0;
    if (strength > 63) strength = 63;

    u8 maxRssi = (u8) ((strength & 0x3F) << 2);
    int minStrength = strength - 8;
    if (minStrength < 0) minStrength = 0;
    u8 minRssi = (u8) ((minStrength & 0x3F) << 2);

    return (u16) (maxRssi | (minRssi << 8));
}

inline void Put8(u8*& p, u8 v)
{
    *p++ = v;
}

inline void Put16(u8*& p, u16 v)
{
    *p++ = (u8) (v & 0xFF);
    *p++ = (u8) ((v >> 8) & 0xFF);
}

inline void Put32(u8*& p, u32 v)
{
    *p++ = (u8) (v & 0xFF);
    *p++ = (u8) ((v >> 8) & 0xFF);
    *p++ = (u8) ((v >> 16) & 0xFF);
    *p++ = (u8) ((v >> 24) & 0xFF);
}

inline void Put64(u8*& p, u64 v)
{
    for (int i = 0; i < 8; i++)
        *p++ = (u8) ((v >> (i * 8)) & 0xFF);
}

inline void PutMac(u8*& p, const u8* mac)
{
    for (int i = 0; i < 6; i++)
        *p++ = mac[i];
}

inline void PutSeqNo(u8*& p, u16& seqNo)
{
    Put16(p, seqNo);
    seqNo = (u16) (seqNo + 0x10);
}

inline void PutTxHeader(u8*& p, int len, u8 rate, u8 channel)
{
    Put16(p, 0);
    Put16(p, 0);
    Put16(p, 0);
    Put16(p, 0);
    Put8(p, rate);
    Put8(p, channel);
    Put16(p, (u16) len);
}

inline int PadAndAppendFcs(u8*& p, const u8* base)
{
    while (((p - base) & 0x3) != 0)
        *p++ = 0xFF;
    Put32(p, 0xDEADBEEF);
    return (int) (p - base);
}

inline int BuildBeaconBody(u8* base, u64 usCounter, u16& seqNo,
                           const u8* bssid, const char* ssid, u8 ssidLen,
                           u8 channel, bool encrypted)
{
    if (ssidLen > 32)
        ssidLen = 32;

    u8* p = base;

    Put16(p, 0x0080); // frame control: beacon
    Put16(p, 0x0000); // duration
    const u8 broadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    PutMac(p, broadcast);
    PutMac(p, bssid); // sender
    PutMac(p, bssid); // BSSID
    PutSeqNo(p, seqNo);

    Put64(p, usCounter); // timestamp
    Put16(p, 128); // beacon interval
    Put16(p, encrypted ? 0x0031 : 0x0021); // capability (sets Privacy bit)
    Put8(p, 0x01); Put8(p, 0x02); // rates IE: tag 1, length 2
    Put8(p, 0x82); Put8(p, 0x84); // 1 Mbps and 2 Mbps (basic)
    Put8(p, 0x03); Put8(p, 0x01); Put8(p, channel); // DS parameter set
    Put8(p, 0x05); Put8(p, 0x04); // TIM
    Put8(p, 0x00); Put8(p, 0x00); Put8(p, 0x00); Put8(p, 0x00);
    Put8(p, 0x00); Put8(p, ssidLen); // SSID IE
    if (ssid != nullptr && ssidLen > 0)
    {
        memcpy(p, ssid, ssidLen);
        p += ssidLen;
    }

    return (int) (p - base);
}

inline int BuildBeaconFrame(u8* data, u64 usCounter, u16& seqNo,
                            const u8* bssid, const char* ssid, u8 ssidLen,
                            u8 channel, u16 rssiWord, bool encrypted)
{
    (void) rssiWord; // RSSI is carried out-of-band in the RX header

    u8* base = data + 12;
    int bodyLen = BuildBeaconBody(base, usCounter, seqNo, bssid, ssid, ssidLen, channel, encrypted);
    u8* p = base + bodyLen;
    int len = PadAndAppendFcs(p, base);

    p = data;
    PutTxHeader(p, len, 20, channel);
    return len + 12;
}

inline int BuildProbeResponseBody(u8* base, u64 usCounter, u16& seqNo,
                                  const u8* dst, const u8* bssid,
                                  const char* ssid, u8 ssidLen,
                                  u8 channel, bool encrypted)
{
    if (ssidLen > 32)
        ssidLen = 32;

    u8* p = base;

    Put16(p, 0x0050); // frame control: probe response
    Put16(p, 0x0000); // duration
    PutMac(p, dst); // receiver
    PutMac(p, bssid); // sender
    PutMac(p, bssid); // BSSID
    PutSeqNo(p, seqNo);

    Put64(p, usCounter); // timestamp
    Put16(p, 128); // beacon interval
    Put16(p, encrypted ? 0x0031 : 0x0021); // capability
    Put8(p, 0x01); Put8(p, 0x02); // rates IE: tag 1, length 2
    Put8(p, 0x82); Put8(p, 0x84); // 1 Mbps and 2 Mbps (basic)
    Put8(p, 0x03); Put8(p, 0x01); Put8(p, channel); // DS parameter set
    Put8(p, 0x00); Put8(p, ssidLen); // SSID IE
    if (ssid != nullptr && ssidLen > 0)
    {
        memcpy(p, ssid, ssidLen);
        p += ssidLen;
    }

    return (int) (p - base);
}

inline int BuildProbeResponseFrame(u8* data, u64 usCounter, u16& seqNo,
                                   const u8* dst, const u8* bssid,
                                   const char* ssid, u8 ssidLen,
                                   u8 channel, u16 rssiWord, bool encrypted)
{
    (void) rssiWord; // RSSI is carried out-of-band in the RX header

    u8* base = data + 12;
    int bodyLen = BuildProbeResponseBody(base, usCounter, seqNo, dst, bssid, ssid, ssidLen, channel, encrypted);
    u8* p = base + bodyLen;
    int len = PadAndAppendFcs(p, base);

    p = data;
    PutTxHeader(p, len, 20, channel);
    return len + 12;
}

}
}

#endif // WIFIAPFRAME_H
