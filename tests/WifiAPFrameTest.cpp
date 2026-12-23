/*
    Standalone unit tests for melonDS WifiAP frame synthesis.

    Compile from the melonDS-android-lib directory with:
        c++ -std=c++17 -Isrc tests/WifiAPFrameTest.cpp -o /tmp/WifiAPFrameTest
        /tmp/WifiAPFrameTest
*/

#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include "WifiAPFrame.h"

using namespace melonDS;
using namespace melonDS::WifiAPFrame;

static void TestReferenceBeaconFrame()
{
    // Reference beacon for melonAP at reset:
    // USCounter = 0x428888000, SeqNo = 0x0120, SSID = "melonAP", channel 6, RSSI = 0x4080
    u8 data[512] = {};
    u16 seqNo = 0x0120;
    const u8 apMac[6] = {0x00, 0xF0, 0x77, 0x77, 0x77, 0x77};
    const char* apName = "melonAP";

    int len = BuildBeaconFrame(data, 0x428888000ULL, seqNo, apMac, apName,
                               (u8) strlen(apName), 6, DefaultRSSI, false);
    assert(len == 76);
    assert(seqNo == 0x0130);

    static const u8 expected[76] = {
        // TX header (12 bytes)
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0x06, 0x40, 0x00,
        // 802.11 beacon header
        0x80, 0x00, 0x00, 0x00,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0x00, 0xF0, 0x77, 0x77, 0x77, 0x77,
        0x00, 0xF0, 0x77, 0x77, 0x77, 0x77,
        0x20, 0x01,
        // timestamp, beacon interval, capability
        0x00, 0x80, 0x88, 0x28, 0x04, 0x00, 0x00, 0x00,
        0x80, 0x00,
        0x21, 0x00,
        // supported rates (tag 1, length 2, 1 & 2 Mbps basic)
        0x01, 0x02, 0x82, 0x84,
        // DS parameter set
        0x03, 0x01, 0x06,
        // TIM
        0x05, 0x04, 0x00, 0x00, 0x00, 0x00,
        // SSID
        0x00, 0x07, 'm', 'e', 'l', 'o', 'n', 'A', 'P',
        // padding
        0xFF, 0xFF,
        // FCS
        0xEF, 0xBE, 0xAD, 0xDE,
    };

    assert(memcmp(data, expected, sizeof(expected)) == 0);
}

static void TestScannedBeaconFields()
{
    u8 data[512] = {};
    u16 seqNo = 0x1230;
    const u8 bssid[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
    const char* ssid = "My WiFi";
    u8 ssidLen = (u8) strlen(ssid);

    u16 rssiWord = EncodeRSSIWord(-55);
    int len = BuildBeaconFrame(data, 0x1122334455667788ULL, seqNo, bssid, ssid,
                               ssidLen, 11, rssiWord, true);
    assert(len > 12);
    assert(data[8] == 20);
    assert(data[9] == 11);
    assert(*(u16*) &data[10] == (u16) len - 12);
    assert(*(u16*) &data[12] == 0x0080);

    const u8* frame = data + 12;
    assert(memcmp(frame + 10, bssid, 6) == 0); // addr2
    assert(memcmp(frame + 16, bssid, 6) == 0); // addr3

    int pos = 34;
    assert(*(u16*) &frame[pos] == 0x0031); // Privacy bit set
    assert(frame[pos + 2] == 0x01 && frame[pos + 3] == 0x02); // rates IE
    assert(frame[pos + 4] == 0x82 && frame[pos + 5] == 0x84);
    pos += 6;
    assert(frame[pos] == 0x03 && frame[pos + 1] == 0x01 && frame[pos + 2] == 11);
    pos += 3;
    assert(frame[pos] == 0x05 && frame[pos + 1] == 0x04);
    pos += 6;
    assert(frame[pos] == 0x00 && frame[pos + 1] == ssidLen);
    assert(memcmp(frame + pos + 2, ssid, ssidLen) == 0);
}

static void TestProbeResponseFields()
{
    u8 data[512] = {};
    u16 seqNo = 0x2000;
    const u8 bssid[6] = {0x10, 0x20, 0x30, 0x40, 0x50, 0x60};
    const u8 dst[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
    const char* ssid = "ProbeMe";
    u8 ssidLen = (u8) strlen(ssid);

    int len = BuildProbeResponseFrame(data, 0x1000, seqNo, dst, bssid, ssid,
                                      ssidLen, 3, EncodeRSSIWord(-70), false);
    assert(len > 12);
    assert(data[9] == 3);
    const u8* frame = data + 12;
    assert(*(u16*) &frame[0] == 0x0050);
    assert(memcmp(frame + 4, dst, 6) == 0);
    assert(memcmp(frame + 10, bssid, 6) == 0);
    assert(memcmp(frame + 16, bssid, 6) == 0);
    assert(*(u16*) &frame[34] == 0x0021); // Privacy bit clear
    assert(frame[36] == 0x01 && frame[37] == 0x02); // rates IE
    assert(frame[40] == 0x03 && frame[41] == 0x01 && frame[42] == 3);
    assert(frame[43] == 0x00 && frame[44] == ssidLen);
    assert(memcmp(frame + 45, ssid, ssidLen) == 0);
}

static void TestRSSIEncoding()
{
    u16 strong = EncodeRSSIWord(-30);
    u16 medium = EncodeRSSIWord(-65);
    u16 weak = EncodeRSSIWord(-100);
    assert((strong & 0xFF) > (medium & 0xFF));
    assert((medium & 0xFF) > (weak & 0xFF));
    assert((strong & 0x03) == 0); // bit 1 clear; bit 0 unused
    assert(medium == 0x6080); // MIN RSSI 0x60, MAX RSSI 0x80
}

int main()
{
    TestReferenceBeaconFrame();
    TestScannedBeaconFields();
    TestProbeResponseFields();
    TestRSSIEncoding();
    printf("WifiAPFrame tests passed\n");
    return 0;
}
