#include <Arduino.h>

// AMB82 MINI: Serial2 RX = 18 / PD16, TX = 19 / PD15.
constexpr uint32_t kMonitorBaud = 115200;
constexpr uint32_t kSensorBaud = 115200;  // 8N1
constexpr uint8_t kSensorAddress = 0x01;
constexpr uint8_t kReadFunction = 0x03;
constexpr uint8_t kExceptionFunction = 0x83;
constexpr uint16_t kDistanceRegister = 0x0010;
constexpr uint32_t kPollIntervalMs = 200;
constexpr uint32_t kReplyTimeoutMs = 100;
constexpr uint16_t kNearMm = 300;
constexpr uint16_t kClearMm = 350;
// Broad plausibility check. A value in this range may still be inaccurate.
constexpr uint16_t kMaxReportedMm = 4000;
constexpr uint8_t kLedOn = HIGH;
constexpr uint8_t kLedOff = (kLedOn == HIGH) ? LOW : HIGH;

bool warningActive = false;
uint32_t lastPollMs = 0;

uint16_t modbusCrc(const uint8_t *bytes, size_t length) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < length; ++i) {
    crc ^= bytes[i];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
    }
  }
  return crc;
}

void setWarning(bool active) {
  warningActive = active;
  digitalWrite(LED_BUILTIN, active ? kLedOn : kLedOff);
}

void printInvalid(const char *reason, uint8_t exceptionCode = 0) {
  setWarning(false);
  Serial.print(millis());
  Serial.print(F(",NA,INVALID,"));
  Serial.print(reason);
  if (exceptionCode != 0) {
    Serial.print(F("_0x"));
    Serial.print(exceptionCode, HEX);
  }
  Serial.println();
}

void printDistance(uint16_t distanceMm) {
  if (distanceMm <= kNearMm) {
    setWarning(true);
  } else if (distanceMm >= kClearMm) {
    setWarning(false);
  }
  // Between the two thresholds the LED retains its previous state.
  Serial.print(millis());
  Serial.print(',');
  Serial.print(distanceMm);
  Serial.print(',');
  Serial.println(warningActive ? F("NEAR,OK") : F("LED_OFF,OK"));
}

void pollDistance() {
  uint8_t request[] = {
      kSensorAddress, kReadFunction,
      static_cast<uint8_t>(kDistanceRegister >> 8),
      static_cast<uint8_t>(kDistanceRegister & 0xFF),
      0x00, 0x01, 0x00, 0x00
  };
  const uint16_t requestCrc = modbusCrc(request, 6);
  request[6] = requestCrc & 0xFF;
  request[7] = requestCrc >> 8;

  // Discard replies left in the RX buffer from before this query.
  int staleBytes = Serial2.available();
  while (staleBytes-- > 0) {
    Serial2.read();
  }
  if (Serial2.write(request, sizeof(request)) != sizeof(request)) {
    printInvalid("WRITE_ERROR");
    return;
  }

  uint8_t reply[7];
  size_t used = 0;
  bool sawBytes = false;
  bool sawBadCrc = false;
  const uint32_t startedMs = millis();
  while (millis() - startedMs < kReplyTimeoutMs) {
    const int byte = Serial2.read();
    if (byte < 0) {
      delay(1);
      continue;
    }
    sawBytes = true;
    reply[used++] = static_cast<uint8_t>(byte);

    // Slide forward one byte after a bad prefix/CRC, so leading noise
    // or a corrupt packet doesn't hide the next valid packet.
    while (used > 0) {
      const bool correctPrefix = reply[0] == kSensorAddress &&
          (used < 2 || reply[1] == kReadFunction || reply[1] == kExceptionFunction) &&
          (used < 3 || reply[1] != kReadFunction || reply[2] == 2);
      if (correctPrefix) {
        if (used < 2) {
          break;
        }
        const size_t frameLength = (reply[1] == kExceptionFunction) ? 5 : 7;
        if (used < frameLength) {
          break;
        }
        const uint16_t receivedCrc = reply[frameLength - 2] |
            (static_cast<uint16_t>(reply[frameLength - 1]) << 8);
        if (modbusCrc(reply, frameLength - 2) == receivedCrc) {
          if (reply[1] == kExceptionFunction) {
            printInvalid("MODBUS_EXCEPTION", reply[2]);
          } else {
            const uint16_t distanceMm = (static_cast<uint16_t>(reply[3]) << 8) | reply[4];
            if (distanceMm == 0 || distanceMm > kMaxReportedMm) {
              printInvalid("RANGE_INVALID");
            } else {
              printDistance(distanceMm);
            }
          }
          return;
        }
        sawBadCrc = true;
      }
      --used;
      for (size_t i = 0; i < used; ++i) {
        reply[i] = reply[i + 1];
      }
    }
  }
  printInvalid(sawBadCrc ? "CRC_ERROR" : (sawBytes ? "FRAME_ERROR" : "TIMEOUT"));
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  setWarning(false);
  Serial.begin(kMonitorBaud);
  Serial2.begin(kSensorBaud);
  delay(500);  // Give the module time to start up.
  Serial.println(F("time_ms,distance_mm,warning,result"));
  lastPollMs = millis() - kPollIntervalMs;
}

void loop() {
  const uint32_t now = millis();
  if (now - lastPollMs >= kPollIntervalMs) {
    lastPollMs = now;
    pollDistance();
  }
}
