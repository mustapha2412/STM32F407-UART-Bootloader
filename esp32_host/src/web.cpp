// web.cpp - web server (the "how" of web.h)

#include <Arduino.h>
#include <WebServer.h>
#include "web.h"

static WebServer server(80);       // port 80 = standard HTTP port (private)

// The page, stored as one big text. R"rawliteral( ... )rawliteral" lets us
// write HTML over several lines with quotes, without escaping them.
static const char PAGE[] = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>STM32 Bootloader</title>
  <style>
    body { font-family: sans-serif; background: #1e1e1e; color: #ddd; margin: 2em; }
    h1   { color: #4fc3f7; }
    .box { background: #2b2b2b; padding: 1em; border-radius: 8px; }
  </style>
</head>
<body>
  <h1>STM32 Bootloader Host</h1>
  <div class="box">
    <p>Hello from the ESP32!</p>
    <p>Uptime: <b>%UPTIME%</b> s</p>
  </div>
</body>
</html>
)rawliteral";

// Route "/" : send the page, with the uptime filled in
static void handle_root(void)
{
    String html = PAGE;
    html.replace("%UPTIME%", String(millis() / 1000));   // fill the placeholder
    server.send(200, "text/html", html);                 // 200 = OK
}

// Any other path: 404
static void handle_not_found(void)
{
    server.send(404, "text/plain", "Not found");
}

void web_init(void)
{
    server.on("/", handle_root);        // route -> function
    server.onNotFound(handle_not_found);
    server.begin();
    Serial.println("Web server started on port 80");
}

void web_handle(void)
{
    server.handleClient();              // answer one waiting request, if any
}