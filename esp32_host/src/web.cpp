// web.cpp - web server: buttons, list of apps, upload, live terminal

#include <Arduino.h>
#include <WebServer.h>
#include "web.h"
#include "term.h"
#include "storage.h"
#include "bl_commands.h"

#define MAX_APP_SIZE  (992UL * 1024UL)  // the STM32 app zone

static WebServer server(80);           // port 80 = standard HTTP port
static volatile char pending = 0;      // command waiting for loop(), 0 = none
static String pending_file;            // file for the 'i' (install) command

// ======================= THE WEB PAGE (HTML + CSS + JavaScript) =======================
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
    h2     { font-size:1em; color:#aaa; margin:1.2em 0 .4em; }
    button { background:#333; color:#eee; border:1px solid #555; border-radius:6px;
             padding:.5em .9em; margin:.15em; cursor:pointer; font-size:.9em; }
    button:hover { background:#444; }
    .green { border-color:#4caf50; } .red { border-color:#f44336; }
    .blue  { border-color:#4fc3f7; }
    table  { border-collapse:collapse; }
    td, th { padding:.35em .8em; border-bottom:1px solid #333; text-align:left; }
    th     { color:#888; font-weight:normal; }
    input  { color:#ddd; }
    pre    { background:#000; color:#0f0; padding:1em; border-radius:6px;
             height:300px; overflow-y:auto; white-space:pre-wrap; font-size:.85em; }
  </style>
</head>
<body>
  <h1>STM32 Bootloader Host</h1>

  <h2>STM32 control</h2>
  <button class="blue" onclick="cmd('b')">Enter bootloader</button>
  <button class="blue" onclick="cmd('x')">Reset STM32</button>
  <button onclick="cmd('j')">Jump to app</button>

  <h2>Bootloader information</h2>
  <button onclick="cmd('1')">Version</button>
  <button onclick="cmd('2')">Help</button>
  <button onclick="cmd('3')">Chip ID</button>
  <button onclick="cmd('4')">RDP status</button>

  <h2>Apps stored on the ESP32 <button onclick="loadFiles()">Refresh</button></h2>
  <table>
    <thead><tr><th>Name</th><th>Size</th><th>CRC-32</th><th></th></tr></thead>
    <tbody id="files"></tbody>
  </table>

  <h2>Upload a new app (.bin)</h2>
  <input type="file" id="bin" accept=".bin">
  <button onclick="upload()">Upload</button>
  <progress id="prog" value="0" max="100" style="width:220px"></progress>
  <span id="upmsg"></span>

  <h2>Terminal <button onclick="term.textContent=''">Clear</button></h2>
  <pre id="term"></pre>

<script>
const term = document.getElementById('term');
let pos = 0;                         // how far we have read the log

function cmd(c) {
  fetch('/cmd?c=' + c).then(r => r.text()).then(busyCheck);
}

function busyCheck(t) {
  if (t === 'busy') append('[busy: wait for the current command]\n');
}

// ---- List of apps ----
async function loadFiles() {
  const files = await (await fetch('/files')).json();
  const tbody = document.getElementById('files');
  tbody.innerHTML = '';
  if (files.length === 0)
    tbody.innerHTML = '<tr><td colspan="4">No apps stored</td></tr>';

  for (const f of files) {
    const tr = document.createElement('tr');
    tr.innerHTML = `<td>${f.name}</td><td>${f.size} B</td><td>${f.crc}</td><td></td>`;

    const install = document.createElement('button');
    install.textContent = 'Install';
    install.className = 'green';
    install.onclick = () => installFile(f.name);

    const del = document.createElement('button');
    del.textContent = 'Delete';
    del.className = 'red';
    del.onclick = () => deleteFile(f.name);

    tr.lastChild.append(install, del);
    tbody.append(tr);
  }
}

function installFile(name) {
  fetch('/install?f=' + encodeURIComponent(name)).then(r => r.text()).then(busyCheck);
}

function deleteFile(name) {
  if (!confirm('Delete ' + name + ' from the ESP32?')) return;
  fetch('/delete?f=' + encodeURIComponent(name)).then(loadFiles);
}

// ---- Upload: send the chosen file; the browser counts the bytes -> progress bar ----
function upload() {
  const file = document.getElementById('bin').files[0];
  if (!file) { alert('Choose a .bin file first'); return; }

  const form = new FormData();
  form.append('file', file, file.name);

  const xhr  = new XMLHttpRequest();
  const prog = document.getElementById('prog');
  const msg  = document.getElementById('upmsg');

  xhr.upload.onprogress = e => {
    if (e.lengthComputable) prog.value = 100 * e.loaded / e.total;
  };
  xhr.onload  = () => { msg.textContent = xhr.responseText; loadFiles(); };
  xhr.onerror = () => { msg.textContent = 'Upload failed (WiFi?)'; };

  msg.textContent = 'Uploading...';
  prog.value = 0;
  xhr.open('POST', '/upload');
  xhr.send(form);
}

// ---- Terminal ----
function append(text) {
  let s = term.textContent;
  for (const part of text.split(/(\r)/)) {
    if (part === '\r') s = s.substring(0, s.lastIndexOf('\n') + 1);
    else s += part;
  }
  term.textContent = s;
  term.scrollTop = term.scrollHeight;
}

async function poll() {
  try {
    const r = await fetch('/log?from=' + pos);
    pos = parseInt(r.headers.get('X-Next'));
    append(await r.text());
  } catch (e) { }
  setTimeout(poll, 300);
}

loadFiles();
poll();
</script>
</body>
</html>
)rawliteral";
// ======================= END OF THE WEB PAGE =======================

// A file name from the browser: only letters, digits, '_', '-', '.',
// must end with ".bin", max 28 characters. Refuses "../secrets.h" etc.
static bool valid_name(const String &name)
{
    if (name.length() < 5 || name.length() > 28 || !name.endsWith(".bin"))
        return false;
    for (size_t i = 0; i < name.length(); i++)
    {
        char c = name[i];
        if (!isalnum(c) && c != '_' && c != '-' && c != '.')
            return false;
    }
    return true;
}

// "/" : the page
static void handle_root(void)
{
    server.send(200, "text/html", PAGE);
}

// "/cmd?c=1" : record a one-letter command
static void handle_cmd(void)
{
    if (pending != 0) { server.send(200, "text/plain", "busy"); return; }

    String c = server.arg("c");
    if (c.length() == 1)
        pending = c[0];
    server.send(200, "text/plain", "ok");
}

// "/files" : list of apps as JSON
static void handle_files(void)
{
    server.send(200, "application/json", storage_list_json());
}

// "/install?f=app_red.bin" : record an install command for loop()
static void handle_install(void)
{
    String name = server.arg("f");
    if (!valid_name(name) || !storage_exists(("/" + name).c_str()))
    {
        server.send(400, "text/plain", "bad file");    // 400 = bad request
        return;
    }
    if (pending != 0) { server.send(200, "text/plain", "busy"); return; }

    pending_file = "/" + name;          // the file first...
    pending      = 'i';                 // ...then the command
    server.send(200, "text/plain", "ok");
}

// "/delete?f=app_red.bin" : delete now (takes a few ms)
static void handle_delete(void)
{
    String name = server.arg("f");
    if (!valid_name(name)) { server.send(400, "text/plain", "bad file"); return; }

    bool ok = storage_remove(("/" + name).c_str());
    term_printf("Delete %s: %s\n", name.c_str(), ok ? "OK" : "FAILED");
    server.send(200, "text/plain", ok ? "ok" : "failed");
}

// "/log?from=N" : new terminal text since N
static void handle_log(void)
{
    uint32_t from = server.arg("from").toInt();
    uint32_t next;
    String text = term_since(from, &next);
    server.sendHeader("X-Next", String(next));
    server.send(200, "text/plain", text);
}

// ---- Upload: state kept between the pieces ----
static bool   upload_ok;
static size_t upload_size;
static String upload_name;
static String upload_msg;

// Called for EACH piece of the file (START, WRITE, WRITE, ..., END)
static void handle_upload_data(void)
{
    HTTPUpload &up = server.upload();

    if (up.status == UPLOAD_FILE_START)
    {
        upload_name = up.filename;              // name chosen in the browser
        upload_size = 0;
        upload_ok   = valid_name(upload_name);
        if (!upload_ok)
        {
            upload_msg = "bad name (letters, digits, _ - . , ends with .bin, max 28)";
            return;
        }
        upload_ok = storage_upload_begin();
        if (!upload_ok)
            upload_msg = "cannot create the file";
        else
            term_printf("Upload %s ...\n", upload_name.c_str());
    }
    else if (up.status == UPLOAD_FILE_WRITE)
    {
        if (!upload_ok)
            return;                             // already failed: ignore the rest
        upload_size += up.currentSize;
        if (upload_size > MAX_APP_SIZE)
        {
            upload_ok = false;
            upload_msg = "bigger than 992 KB";
            storage_upload_cancel();
            return;
        }
        if (!storage_upload_write(up.buf, up.currentSize))
        {
            upload_ok = false;
            upload_msg = "write failed (ESP32 storage full?)";
            storage_upload_cancel();
        }
    }
    else if (up.status == UPLOAD_FILE_END)
    {
        if (!upload_ok)
            return;
        storage_upload_close();

        // Check the vector table BEFORE accepting the file
        if (!bl_image_check(STORAGE_UPLOAD_TMP))
        {
            upload_ok = false;
            upload_msg = "not an STM32 app for 0x08008000 (see terminal)";
            storage_upload_cancel();
            return;
        }
        String path = "/" + upload_name;
        upload_ok  = storage_upload_commit(path.c_str());
        upload_msg = upload_ok ? "stored" : "rename failed";
    }
    else if (up.status == UPLOAD_FILE_ABORTED)
    {
        upload_ok = false;
        upload_msg = "upload aborted";
        storage_upload_cancel();
    }
}

// Called ONCE at the end: answer the browser
static void handle_upload_done(void)
{
    String text = upload_ok ? "OK: " : "ERROR: ";
    text += upload_name + " (" + String(upload_size) + " bytes) " + upload_msg;
    term_println(text.c_str());
    server.send(upload_ok ? 200 : 400, "text/plain", text);
}

static void handle_not_found(void)
{
    server.send(404, "text/plain", "Not found");
}

void web_init(void)
{
    server.on("/",        handle_root);
    server.on("/cmd",     handle_cmd);
    server.on("/files",   handle_files);
    server.on("/install", handle_install);
    server.on("/delete",  handle_delete);
    server.on("/log",     handle_log);
    server.on("/upload",  HTTP_POST, handle_upload_done, handle_upload_data);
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
    pending = 0;
    return c;
}

String web_command_file(void)
{
    return pending_file;
}