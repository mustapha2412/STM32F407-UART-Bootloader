// net.h - WiFi connection (station mode: the ESP32 joins your router).

#ifndef NET_H
#define NET_H

// Connect to the WiFi in secrets.h. Gives up after a timeout.
// Returns true if connected.
bool net_init(void);

#endif