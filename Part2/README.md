# Part 2｜TOF400H 紅外線測距與 LED 警示

以 Ameba AMB82 MINI 為接線基準。Arduino 每 200 ms 透過 UART 向 TOF400H 查詢一次距離，透過 USB 在 Serial Monitor 輸出毫米讀值，並以板載藍色 LED 提醒障礙物靠近。

編譯驗證使用 Realtek AmebaPro2 4.1.0 和 AMB82-MINI 目標。程式已通過編譯，實板接線、燒錄與感測結果待驗證。

## 接線

先關閉電源，核對開發板型號及感測器接頭。下表的 18、19 是 AMB82 MINI 的 Arduino 腳號。線色依先前提供的參考圖片，接線時以模組標示為準。

| TOF400H | 參考線色 | AMB82 MINI |
| --- | --- | --- |
| VIN | 紅 | 3.3 V 電源。使用板上 VDD33 前，先確認可供應模組所需電流 |
| GND | 黑 | GND，開發板與感測器共地 |
| TXD | 綠 | 18 / PD16 / Serial2 RX |
| RXD | 白 | 19 / PD15 / Serial2 TX |
| SDA、SCL | 黃、紫 | 留空 |

模組手冊列出的典型供電是 3.3 V，最大工作電流為 40 mA。手冊僅把 UART 標為 TTL。接 GPIO 前，確認兩端 UART 電位相容於 3.3 V，可向供應商查規格或量測模組 TXD 的高電位。若模組使用 5 V 邏輯，須使用合適的 UART 電位轉換。照片裡 Arduino UNO 的接腳配置不適用於 AMB82 MINI。

## 編譯與操作

1. 在 Arduino IDE 的「偏好設定」加入 [Realtek 穩定版開發板套件索引](https://raw.githubusercontent.com/Ameba-AIoT/ameba-arduino-pro2/main/Arduino_package/package_realtek_amebapro2_index.json)，到開發板管理員安裝 **Realtek Ameba Boards**。
2. 用 USB 資料線接開發板，選擇與實板相符的 AMB82 MINI 型號和 COM 埠。先執行內建 Blink 範例，確認可上傳及操作板載 LED。若上傳要求手動進入下載模式，依官方文件操作板上的 UART_DOWNLOAD 與 RESET。
3. 打開 `TOF400H_Ameba/TOF400H_Ameba.ino`，編譯並上傳。程式只用板套件內建的 Arduino API。
4. 開啟 Serial Monitor，設為 **115200 baud**。TOF400H 走 `Serial2`，USB 監看使用 `Serial`。模組預期為 UART 模式、地址 `0x01`、115200 baud、8N1。若之前改過模組設定，請依實際狀態修改程式中的 `kSensorAddress` / `kSensorBaud`，或使用模組原廠工具核對模式。
5. 若 Blink 可運作但燈號方向相反，按實板的 LED 極性將 `kLedOn` 改為 `LOW`。

正常情況下會看到下列格式。以下是示意輸出。

```text
time_ms,distance_mm,warning,result
510,500,LED_OFF,OK
710,275,NEAR,OK
910,325,NEAR,OK
1110,360,LED_OFF,OK
1410,NA,INVALID,TIMEOUT
```

- 距離 **≤ 300 mm** 時亮燈，**≥ 350 mm** 時熄燈。中間保留上一個燈號，避免在門檻附近閃爍。
- 逾時、封包格式錯誤、CRC 錯誤、Modbus 例外回應，或讀值為 0／超出 4000 mm 時，輸出 `NA,INVALID` 及原因並熄燈。請以 `result` 判斷資料是否有效，異常時的熄燈不代表前方沒有障礙物。4000 mm 只是程式的讀值上限，實際可用量程要靠實測。
- 程式讀取距離暫存器 `0x0010`。地址為 `0x01` 時，送出的原始位元組是 `01 03 00 10 00 01 85 CF`。回應通過地址、功能碼、長度和 CRC 檢查後，才用兩個資料位元組組合距離。程式只讀取距離，保留模組既有設定。

## 上板測試

| 測試條件 | 操作 | 預期與記錄 |
| --- | --- | --- |
| 固定距離 | 固定感測器，在正前方放白色平板，分別量測 100、500、1000 mm。每個位置保留至少 30 次查詢結果 | 距離隨目標移遠而增加。記錄平均絕對誤差、最大誤差及有效率 |
| 警示門檻 | 從 500 mm 移到約 250 mm，再移到 325、400、325 mm。每個位置停留幾秒 | 依序預期熄、亮、亮、熄、熄。依 Serial Monitor 的實際讀值判斷是否跨過門檻 |
| 目標反射 | 在相同距離與角度下，分別用白色、深色平板量測。每種至少保留 30 次查詢結果 | 比較平均誤差與失敗次數，保留實際結果 |
| 通訊失效與恢復 | 先在近距離確認 LED 亮。關電後暫拔感測器 TXD，再通電測試。關電接回後重新測試 | 斷訊時顯示 `NA,INVALID,TIMEOUT` 且 LED 熄滅。恢復接線後應重新取得距離 |

量距以感測器前端到目標平板為準。平均絕對誤差用有效讀值計算，有效率為成功筆數除以總查詢筆數。保留序列輸出和接線照片，並記下實板版本、供電及燒錄使用的板套件版本。

持續出現 `TIMEOUT` 時，依序查共地、TX／RX 交叉、模組是否為 UART 模式、位址與鮑率。出現 `FRAME_ERROR` 或 `CRC_ERROR` 時，檢查訊號電位、接線接觸與鮑率，並確認模組未開啟主動推送。

Windows 若在編譯時出現 Realtek 工具的 `Failed to open ino_validation.txt`，請從全英文路徑開啟專案，例如 `C:\Arduino\TOF400H_Ameba`。也請檢查板套件與編譯暫存路徑是否含中文字元。

規格來源：[TOF400H 模組手冊](https://cdck-file-uploads-europe1.s3.dualstack.eu-west-1.amazonaws.com/arduino/original/4X/a/0/e/a0ec682ddd52f9888e73f1a6642cf536a4b474f6.pdf) · [Realtek AMB82 MINI 官方接腳圖](https://www.amebaiot.com.cn/en/amebapro2-amb82-mini-arduino-getting-started/)
