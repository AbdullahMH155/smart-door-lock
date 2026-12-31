#include <WiFi.h>
#include <WebServer.h>

// ===== AP Settings =====
const char* AP_SSID = "SmartLock_AP";
const char* AP_PASS = "12345678";   // لازم 8 أحرف أو أكثر

// ===== UART2 pins (زي ما انت اخترت) =====
static const int UART_RX = 13;  // ESP32 RX  (من PIC TX عبر مقسم)
static const int UART_TX = 12;  // ESP32 TX  (إلى PIC RX)

WebServer server(80);

// صفحة بسيطة فيها أزرار
String makePage() {
  String html =
  "<!doctype html><html><head>"
  "<meta charset='utf-8'>"
  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
  "<title>Smart Lock</title>"
  "<style>"
  "body{font-family:Arial;text-align:center;margin-top:40px;}"
  "button{width:220px;height:70px;font-size:24px;margin:12px;border-radius:14px;}"
  ".open{background:#2ecc71;color:white;border:0;}"
  ".close{background:#e74c3c;color:white;border:0;}"
  ".status{background:#3498db;color:white;border:0;}"
  "code{display:block;margin-top:18px;font-size:16px;}"
  "</style></head><body>"
  "<h2>Smart Door Lock</h2>"
  "<p>ESP32 AP Web Control</p>"
  "<button class='open' onclick=\"location.href='/open'\">OPEN (1)</button><br>"
  "<button class='close' onclick=\"location.href='/close'\">CLOSE (0)</button><br>"
  "<button class='status' onclick=\"location.href='/status'\">STATUS</button>"
  "<code>IP: 192.168.4.1</code>"
  "</body></html>";
  return html;
}

void handleRoot() {
  server.send(200, "text/html", makePage());
}

void handleOpen() {
  Serial2.print("1\n");           // يبعث للـ PIC
  Serial.println("WEB: OPEN -> sent 1");
  server.sendHeader("Location", "/");
  server.send(302, "text/plain", "");
}

void handleClose() {
  Serial2.print("0\n");           // يبعث للـ PIC
  Serial.println("WEB: CLOSE -> sent 0");
  server.sendHeader("Location", "/");
  server.send(302, "text/plain", "");
}

void handleStatus() {
  // نطلب من PIC لو كنت عامل ردود (اختياري)
  // Serial2.print("S\n");
  // هنا بنعرض صفحة وخلاص
  server.send(200, "text/plain", "OK - If PIC replies, check Serial Monitor.");
}

void setup() {
  Serial.begin(115200);

  // UART to PIC
  Serial2.begin(9600, SERIAL_8N1, UART_RX, UART_TX);
  Serial.println("UART2 started @9600");

  // Start AP
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);

  IPAddress ip = WiFi.softAPIP();
  Serial.print("AP Started. SSID: "); Serial.println(AP_SSID);
  Serial.print("AP IP: "); Serial.println(ip); // غالباً 192.168.4.1

  // Web routes
  server.on("/", handleRoot);
  server.on("/open", handleOpen);
  server.on("/close", handleClose);
  server.on("/status", handleStatus);
  server.begin();
  Serial.println("HTTP server started");
}

void loop() {
  server.handleClient();

  // (اختياري) لو PIC بيرد بسطر \n هنطبعه
  if (Serial2.available()) {
    String resp = Serial2.readStringUntil('\n');
    resp.trim();
    if (resp.length()) {
      Serial.println("PIC: " + resp);
    }
  }
}
