// web.cpp - web server: buttons + live terminal

#include <Arduino.h>
#include <WebServer.h>
#include "web.h"
#include "term.h"

static WebServer server(80);           // port 80 = standard HTTP port
static volatile char pending = 0;      // command waiting for loop(), 0 = none

static const char PAGE[] = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>STM32 Bootloader</title>
  <style>
    body   { font-family: sans-serif; background:#1e1e1e; color:#ddd; margin:1.5em; }
    h1     { color:#4fc3f7; font-size:1.5em; }
    h2     { font-size:1em; color:#aaa; margin:1em 0 .4em; }
    button { background:#333; color:#eee; border:1px solid #555; border-radius:6px;
             padding:.6em 1em; margin:.2em; cursor:pointer; font-size:.95em; }
    button:hover { background:#444; }
    .green { border-color:#4caf50; } .red { border-color:#f44336; }
    pre    { background:#000; color:#0f0; padding:1em; border-radius:6px;
             height:320px; overflow-y:auto; white-space:pre-wrap; font-size:.85em; }
  </style>
</head>
<body>
  <h1>STM32 Bootloader Host</h1>

  <h2>Information</h2>
  <button onclick="cmd('1')">Version</button>
  <button onclick="cmd('2')">Help</button>
  <button onclick="cmd('3')">Chip ID</button>
  <button onclick="cmd('4')">RDP status</button>
  <button onclick="cmd('l')">Files</button>

  <h2>Application</h2>
  <button class="green" onclick="cmd('g')">Install GREEN</button>
  <button class="red"   onclick="cmd('r')">Install RED</button>
  <button onclick="cmd('j')">Jump to app</button>

  <h2>Terminal <button onclick="term.textContent=''">Clear</button></h2>
  <pre id="term"></pre>

<script>
const term = document.getElementById('term');
let pos = 0;                         // how far we have read the log

// Ask the ESP32 to run a command (same letters as the keyboard menu)
function cmd(c) {
  fetch('/cmd?c=' + c).then(r => r.text()).then(t => {
    if (t === 'busy') append('[busy: wait for the current command]\n');
  });
}

// Add text to the terminal. '\r' = go back to the start of the line
// (used by the "Writing 3/6 chunks" progress line)
function append(text) {
  let s = term.textContent;
  for (const part of text.split(/(\r)/)) {
    if (part === '\r') s = s.substring(0, s.lastIndexOf('\n') + 1);
    else s += part;
  }
  term.textContent = s;
  term.scrollTop = term.scrollHeight;   // stay at the bottom
}

// Fetch the new log text every 300 ms
async function poll() {
  try {
    const r = await fetch('/log?from=' + pos);
    pos = parseInt(r.headers.get('X-Next'));
    append(await r.text());
  } catch (e) { /* ESP32 busy or WiFi glitch: try again */ }
  setTimeout(poll, 300);
}
poll();
</script>
</body>
</html>
)rawliteral";

// "/" : the page
static void handle_root(void)
{
    server.send(200, "text/html", PAGE);
}

// "/cmd?c=r" : record the command, answer immediately
static void handle_cmd(void)
{
    if (pending != 0)                   // a command is still waiting
    {
        server.send(200, "text/plain", "busy");
        return;
    }
    String c = server.arg("c");         // the value after "c="
    if (c.length() == 1)
        pending = c[0];
    server.send(200, "text/plain", "ok");
}

// "/log?from=N" : new text since N, and where to continue
static void handle_log(void)
{
    uint32_t from = server.arg("from").toInt();
    uint32_t next;
    String text = term_since(from, &next);
    server.sendHeader("X-Next", String(next));      // position for next time
    server.send(200, "text/plain", text);
}

static void handle_not_found(void)
{
    server.send(404, "text/plain", "Not found");
}

void web_init(void)
{
    server.on("/",    handle_root);
    server.on("/cmd", handle_cmd);
    server.on("/log", handle_log);
    server.onNotFound(handle_not_found);
    server.begin();
    Serial.println("Web server started on port 80");
}

void web_handle(void)
{
    server.handleClient();
}

char web_take_command(void)
{
    char c = pending;
    pending = 0;                        // taken: clear it
    return c;
}