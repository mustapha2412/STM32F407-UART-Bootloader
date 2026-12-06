// net.cpp - WiFi connection (the "how" of net.h)

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>      // lets you type a name instead of the IP address
#include "net.h"
#include "secrets.h"

#define WIFI_TIMEOUT_MS   15000       // give up after 15 s
#define HOSTNAME          "stm32-bl"  // -> http://stm32-bl.local

bool net_init(void)
{
    WiFi.mode(WIFI_STA);              // station = client of your router
    WiFi.setHostname(HOSTNAME);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    Serial.printf("WiFi: connecting to %s", WIFI_SSID);
    unsigned long t0 = millis();

    while (WiFi.status() != WL_CONNECTED)
    {
        if (millis() - t0 > WIFI_TIMEOUT_MS)
        {
            Serial.println(" FAILED (name? password? 2.4 GHz?)");
            return false;             // keep going: the keyboard menu still works
        }
        delay(500);
        Serial.print(".");
    }

    Serial.println(" OK");
    Serial.printf("IP address: %s\n", WiFi.localIP().toString().c_str());

    if (MDNS.begin(HOSTNAME))
        Serial.printf("Name:       http://%s.local\n", HOSTNAME);

    return true;
}