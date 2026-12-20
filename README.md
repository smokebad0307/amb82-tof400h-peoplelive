# PeopleLive ｜ AMB82 MINI 多人測距

物聯網概論與應用期末專題。以行人模擬行車紀錄器前方的目標，在瀏覽器顯示即時影像、人物框與各自的距離。

| 階段 | 功能 | 操作說明 |
| --- | --- | --- |
| Part 2 | 使用 UART 讀取 TOF400H，在序列監控視窗顯示距離，近距離時亮燈 | [接線與測試](Part2/README.md) |
| Part 3 | 使用 YOLOv4-tiny 偵測人物，結合中央 ToF 與鏡頭校正估算旁人前向距離 | [燒錄與網頁操作](Part3/README.md) |

## 啟動即時影像

1. 依 Part 2 說明接線。將 [WiFiConfig.h.example](Part3/PeopleLive/WiFiConfig.h.example) 複製成同目錄的 `WiFiConfig.h`，填入 Wi-Fi 名稱與密碼。
2. 用 Arduino IDE 開啟 [PeopleLive.ino](Part3/PeopleLive/PeopleLive.ino)，選 AMB82-MINI 並上傳。
3. 開啟 115200 序列監控視窗，在同一區域網路的瀏覽器輸入板子提供的網址。

預設鏡頭離地 100 公分。請讓中央人物對準十字，並讓所有人的腳底完整入鏡。中央 ToF 為感測器讀值，旁人的數字是以平坦地面為假設的估算值。此原型僅供課堂展示，請勿用於實際行車決策。
