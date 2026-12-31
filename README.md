# VOCA1200 離線英文單字機

**適合國小、國中學生，隨身攜帶方便。** 讓孩子減少使用手機的時間，隨時用專用單字機複習英文。按一下確定鍵即可聽英式英語與台灣國語發音，全程離線使用，通勤、課間或睡前都能練習。

![VOCA1200 產品示意圖，螢幕顯示第 712 個單字 apple 與蘋果，右側列出各按鍵功能](docs/VOCA1200-apple-promo.png)

*產品示意圖以 FoloToy AI Passport 為原型，螢幕為模擬畫面。*

## 第一次使用

1. 按住電源鍵約半秒開機。螢幕左上角會顯示目前的單字編號與總數。
2. 短按上鍵或下鍵選字。看到 **apple** 時，可以先念英文，再按確定鍵核對發音與中文。
3. 短按確定鍵聽英文和中文。想再練一次，就再按一次。
4. 長按下鍵隨機抽一個單字。下次開機會回到上次的單字，並沿用上次的音量。

## 按鍵速查

| 按鍵 | 短按 | 長按 |
| --- | --- | --- |
| ▲ 上鍵 | 上一個單字 | 循環切換音量 |
| ▼ 下鍵 | 下一個單字 | 隨機抽一個不同的單字 |
| ✓ 確定鍵 | 播放英文與中文發音 | 進入手動休眠，背光降至 1% |
| 電源鍵 | 按住約 0.5 秒開機 | 按住約 2 秒關機 |

上、下、確定鍵按住約 0.7 秒就會觸發長按功能。每次長按上鍵會切換一級音量，依序為 **10% → 25% → 50% → 85% → 99%**，再按一次回到 10%。首次使用預設為 85%。

## 隨身背單字

- **國小學生**可以從動物、食物和生活用品開始。每天利用幾分鐘聽發音、跟讀，逐步記住常用單字。
- **國中學生**可以長按下鍵隨機抽字，先回想中文意思，按確定鍵核對，再試著用這個字造句。

共收錄 **1,239 筆詞彙**，包含原始字表的 1,210 筆和另外加入的 29 筆日常 AI 詞彙，例如 chatbot（聊天機器人）和 prompt（提示詞）。每筆都有中英發音，其中 1,235 筆有配圖。are、when、though、although 以文字和語音呈現。

## 電量與休眠

右上角會在電量讀值穩定後顯示百分比。低於 20% 顯示紅色，20% 至 50% 顯示黃色，高於 50% 顯示綠色。

- **自動休眠**　閒置 30 秒後背光降到 1%，從最後一次操作起算滿 3 分鐘後進入深度睡眠。
- **手動休眠**　長按確定鍵後，背光維持 1%，超過 3 分鐘仍會等待按鍵喚醒。
- **喚醒**　按一下上、下或確定鍵，放開後再操作。第一次按鍵用來喚醒，避免誤翻頁或突然播放聲音。

## 安裝到 FoloToy AI Passport

已安裝 VOCA1200 的使用者可直接依照上方步驟操作。以下適用於自行燒錄的 **ESP32-C3、8 MB Flash** 機型。

**首次燒錄會覆寫原廠分區表、程式及部分資料。** 請先核對板型與容量，將原機完整 Flash 備份妥善保存在私人位置。以下指令適用於已確認安全啟動與 Flash 加密均停用的裝置。

### 用 Codex 或 Claude Code 安裝

請用可傳輸資料的 USB 線把單字機接到電腦，保持開機。開啟這台電腦上的 **Codex 桌面版、Codex CLI 或 Claude Code**，複製下方整段貼上。需要讓助理能連上 GitHub、執行本機指令及存取 USB 序列埠。可直接使用已編譯的韌體。

```text
請直接在這台電腦上，將 VOCA1200 離線英文單字機安裝到我用 USB 連接的 FoloToy AI Passport。請用繁體中文回報，實際執行到燒錄、驗證與重啟完成。

1. 從 https://github.com/donma/FolotoyPassportVoca1200.git 取得已驗證資源的版本 e4b0e8c80c9e2485462300880d8075c205c7231c。用新暫存目錄下載該 commit 的 ZIP 或以 Git checkout 該 commit。使用其中的 dist/delivery-manifest.json 與預先編譯好的檔案。
2. 偵測作業系統、Python 與 USB 序列埠。優先使用已安裝的 esptool 4.8 至 4.x，必要時建立獨立 Python 虛擬環境，透過 pip 安裝 "esptool>=4.8,<5"。用 python -m serial.tools.list_ports -v 尋找裝置，依實際連接埠操作。有多個可能裝置時請我指定，找不到時提示我接線或喚醒後重新偵測。
3. 先用 esptool 的 chip_id、read_mac、flash_id、get_security_info 讀取裝置資訊。確認為 ESP32-C3、8 MB Flash、安全啟動及 Flash 加密均停用。條件不符或無法確認就停止寫入。記住裝置識別碼，僅在本機核對。
4. 確認清單中的六個檔案都在專案內，逐一核對長度及 SHA-256。按順序確認 bootloader.bin、partition-table.bin、VOCA1200.bin、words.bin、images.pack、audio.pack 的位址分別為 0x0、0x8000、0x10000、0x80000、0x180000、0x340000。任何一項有誤就停止。
5. 用 read_flash 0x0 0x800000 將原機完整備份至使用者家目錄下的私人備份資料夾，檔名加上時間避免覆蓋。確認檔案為 8388608 位元組，計算 SHA-256，並用 verify_flash 比對原機。備份僅保存在本機，告訴我位置與核對結果。
6. 說明將覆寫原廠分區表、程式與部分資料，列出目標連接埠與備份位置，等我確認後再寫入。寫入前重新核對裝置識別碼與檔案雜湊。使用 python -m esptool --chip esp32c3 --port 實際連接埠 write_flash --flash_mode dio --flash_freq 80m --flash_size 8MB 加上六組位址與檔案路徑，一次寫入。保留 NVS 與 PHY 分區，禁止全片清除或修改 eFuse。
7. 用 verify_flash 逐一比對六個區段，在 115200 baud 開啟序列監看並重啟裝置，檢查開機紀錄是否載入 1239 筆詞彙。回報成功項目、備份位置和仍需人工確認的項目，提示我短按確定鍵試聽。若遇到錯誤，列出失敗步驟和已寫入範圍，保留備份，先處理原因再繼續。
```

### 手動燒錄

下載並解壓縮 [完整專案](https://github.com/donma/FolotoyPassportVoca1200/archive/refs/heads/main.zip)，在 ESP-IDF 5.5.3 終端機進入包含本 README 的根目錄。以下以 COM5 為例，請依裝置實際連接埠調整。備份時請使用新的檔名。

```powershell
python -m esptool --chip esp32c3 --port COM5 read_flash 0x0 0x800000 "$env:USERPROFILE/passport-original-8mb.bin"
```

確認備份為 8,388,608 位元組並妥善保存後，再寫入下列六個檔案。燒錄期間請保持 USB 連接。

```powershell
python -m esptool --chip esp32c3 --port COM5 write_flash --flash_mode dio --flash_freq 80m --flash_size 8MB 0x0 dist/firmware/bootloader.bin 0x8000 dist/firmware/partition-table.bin 0x10000 dist/firmware/VOCA1200.bin 0x80000 dist/release/words.bin 0x180000 dist/release/images.pack 0x340000 dist/release/audio.pack
```

燒錄後重新開機，確認左上角總數為 1239，短按確定鍵試聽中英發音。各檔案的位址、長度與 SHA-256 可查閱[燒錄清單](dist/delivery-manifest.json)。

## 從原始碼編譯

使用 ESP-IDF 5.5.3，在專案根目錄執行以下指令。首次編譯時，ESP-IDF 會下載鎖定版本的按鍵及音訊元件。

```powershell
cd firmware
idf.py set-target esp32c3
idf.py build
```

自行編譯後，將燒錄指令中的應用程式改用 `firmware/build/VOCA1200.bin`，並從儲存庫根目錄執行。詞庫、圖片及語音各自使用獨立分區，首次安裝時需一併寫入。

- [應用程式原始碼](firmware/main)與[硬體驅動](firmware/components/bsp)
- [單字與繁體中文釋義](assets_manifest/words.json)及[實際配圖索引](dist/release/image-map.json)
- [資源來源與授權](dist/release/CREDITS.txt)、[圖示來源](dist/release/emoji-credits.json)及[情境圖製作紀錄](dist/release/scene-credits.json)

硬體驅動源自 [FoloToy AI Passport](https://github.com/FoloToy/ai-passport/tree/b2c65ce162dfe18803af60040a038ff136132af3)，採用 [MIT 授權](firmware/LICENSE-FoloToy.txt)。語音使用 [Opus](firmware/components/opus/COPYING) 編碼，單聲道 16 kbps。電源鍵操作依據 [FoloToy 硬體規格](https://github.com/FoloToy/ai-passport/blob/b2c65ce162dfe18803af60040a038ff136132af3/docs/hardware-design/specifications.zh_CN.md)。
