#include "WiFi.h"
#include "WiFiConfig.h"
#include "Page.h"
#include "StreamIO.h"
#include "VideoStream.h"
#include "NNObjectDetection.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "Tof.h"

constexpr int channelNN = 3;
// Use literal SDK model identifier for build-time model scanner.
constexpr uint32_t kDetectionMaxAgeMs = 1000;
constexpr int kPersonScore = 25;
uint32_t jpegSendMs = 0;
// Start the primary camera path before the RGB inference stream.
VideoSetting primary(768, 432, 10, VIDEO_JPEG, 1);
VideoSetting preview(768, 432, 15, VIDEO_JPEG, 1);
VideoSetting rgb(576, 320, 10, VIDEO_RGB, 0);
NNObjectDetection detector;
StreamIO pipeline(1, 1);

struct PersonBox {
  float left, top, right, bottom;
  int score;
};
struct Snapshot {
  uint32_t timestamp;
  int count;
  uint32_t interval, rawCount, personCount, maxScore;
  PersonBox boxes[MAX_OBJ_DET];
};
QueueHandle_t latest;

void onDetection(std::vector<ObjectDetectionResult> items) {
  Snapshot frame = {};
  frame.timestamp = millis();
  static uint32_t previous = 0;
  frame.interval = previous ? frame.timestamp - previous : 0;
  previous = frame.timestamp;
  frame.rawCount = items.size();
  for (auto &item : items) {
    if (item.type() != 0) continue;
    frame.personCount++;
    if (item.score() > (int)frame.maxScore) frame.maxScore = item.score();
    if (item.score() < kPersonScore) continue;
    if (frame.count == MAX_OBJ_DET || frame.count == 14) break;
    frame.boxes[frame.count++] = {item.xMin(), item.yMin(), item.xMax(),
                                 item.yMax(), item.score()};
  }
  xQueueOverwrite(latest, &frame);
}

WiFiServer server(80);
bool ready = false;
void setup() {
  Serial.begin(kMonitorBaud);
  Serial2.begin(kSensorBaud);
  pinMode(LED_BUILTIN, OUTPUT);
  setWarning(false);
  latest = xQueueCreate(1, sizeof(Snapshot));
  if (!latest) {
    Serial.println("QUEUE_ERROR");
    return;
  }
  while (!strcmp(wifiName, "YOUR_WIFI_NAME") || !strcmp(wifiPassword, "YOUR_WIFI_PASSWORD")) {
    Serial.println("Set WiFiConfig.h and upload again");
    delay(3000);
  }
  while (WiFi.status() != WL_CONNECTED) {
    Serial.println("Connecting to Wi-Fi...");
    WiFi.begin(wifiName, wifiPassword);
    delay(3000);
  }
  Serial.print("Wi-Fi IP: ");
  Serial.println(WiFi.localIP());
  Camera.configVideoChannel(0, primary);
  Camera.configVideoChannel(1, preview);
  Camera.configVideoChannel(channelNN, rgb);
  Camera.videoInit();
  detector.configVideo(rgb);
  detector.setResultCallback(onDetection);
  detector.modelSelect(OBJECT_DETECTION, DEFAULT_YOLOV4TINY, NA_MODEL, NA_MODEL);
  detector.begin();
  Camera.channelBegin(0);
  Camera.channelBegin(1);
  pipeline.registerInput(Camera.getStream(channelNN));
  pipeline.setStackSize();
  pipeline.setTaskPriority();
  pipeline.registerOutput(detector);
  if (pipeline.begin() != 0) {
    Serial.println("NN_LINK_ERROR");
    return;
  }
  Camera.channelBegin(channelNN);
  server.setNonBlockingMode();
  server.begin();
  ready = true;
  Serial.print("Open http://");
  Serial.println(WiFi.localIP());
}


bool sendBytes(WiFiClient &client, const uint8_t *data, uint32_t length) {
  while (length) {
    serviceDistance();
    size_t chunk = length > 4096 ? 4096 : length;
    size_t sent = client.write(data, chunk);
    if (!sent || sent > chunk) return false;
    data += sent;
    length -= sent;
  }
  return true;
}

void serve(WiFiClient &client) {
  client.setTimeout(500);
  String request = client.readStringUntil('\n');
  uint32_t started = millis();
  while (true) {
    String line = client.readStringUntil('\n');
    if (line == "\r") break;
    if (!line.length() || millis() - started > 1000) return;
  }
  bool frame = request.startsWith("GET /frame ");
  if (!frame && !request.startsWith("GET / ")) {
    client.print("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
    return;
  }
  const uint8_t *data = reinterpret_cast<const uint8_t *>(page);
  uint32_t length = sizeof(page) - 1;
  String metadata;
  if (frame) {
    uint32_t address = 0;
    Camera.getImage(1, &address, &length);
    if (!address || !length) return;
    data = reinterpret_cast<const uint8_t *>(address);
    Snapshot snap = {};
    bool have = xQueuePeek(latest, &snap, 0);
    uint32_t age = have ? millis() - snap.timestamp : 999999;
    bool fresh = have && age <= kDetectionMaxAgeMs;
    metadata.reserve(650);
    metadata = "X-People: ";
    serviceDistance();
    const bool stale = tofMm && millis() - lastValidMs > 350;
    metadata += stale ? "STALE" : tofState;
    metadata += ",";
    metadata += String(stale ? 0 : tofMm);
    metadata += fresh ? ",OK" : ",NO_FRAME";
    if (fresh) {
      for (int i = 0; i < snap.count; ++i) {
        const PersonBox &box = snap.boxes[i];
        for (float v : {box.left, box.top, box.right, box.bottom}) {
          metadata += ",";
          metadata += String((int)(v * 1000 + 0.5f));
        }
        metadata += ",";
        metadata += String(box.score);
      }
    }
    metadata += "\r\nX-Perf: ";
    metadata += String(snap.interval) + "," + String(age) + "," + String(snap.rawCount) + "," + String(snap.personCount) + "," + String(snap.maxScore) + "," + String(length) + "," + String(jpegSendMs) + "," + String(tofResponseMs) + "," + String(snap.timestamp) + "\r\n";
  }
  client.print("HTTP/1.1 200 OK\r\nConnection: close\r\nCache-Control: no-store\r\nContent-Type: ");
  client.print(frame ? "image/jpeg\r\n" : "text/html; charset=utf-8\r\n");
  client.print(metadata);
  client.print("Content-Length: ");
  client.print(length);
  client.print("\r\n\r\n");
  uint32_t sendStarted = millis();
  bool sent = sendBytes(client, data, length);
  if (frame) {
    jpegSendMs = millis()-sendStarted;
    static uint32_t lastReport = 0;
    if (millis() - lastReport >= 2000) {
      lastReport = millis();
      Serial.print("JPEG bytes="); Serial.print(length);
      Serial.print(" send_ms="); Serial.print(millis()-sendStarted);
      Serial.print(" ok="); Serial.println(sent);
    }
  }
}

void loop() {
  delay(1);
  if (!ready) return;
  static uint32_t lastUrl = 0;
  if (millis() - lastUrl >= 10000) {
    lastUrl = millis();
    Serial.print("Open http://");
    Serial.println(WiFi.localIP());
  }
  serviceDistance();
  WiFiClient client = server.available();
  if (client) {
    serve(client);
    client.stop();
  }
}
