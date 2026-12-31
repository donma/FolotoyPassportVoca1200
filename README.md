# VOCA1200 離線英文單字機

**適合國小、國中學生。** 看圖猜單字，按一下確定鍵，先聽英式英語，再聽台灣國語。全程離線使用，切換單字時保持安靜，孩子可以先試著自己念。

![VOCA1200 產品示意圖，螢幕顯示第 712 個單字 apple 與蘋果，右側列出各按鍵功能](docs/VOCA1200-apple-promo.png)

*產品示意圖以 FoloToy AI Passport 為原型，螢幕為模擬畫面。*

## 第一次使用

1. 按住電源鍵約半秒開機。螢幕左上角會顯示目前的單字編號與總數。
2. 短按上鍵或下鍵選字。看到 **apple** 時，可以先看圖說出「蘋果」，再用英文念一次。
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

## 怎麼陪孩子練習

- **國小學生**可以從動物、食物和生活用品開始。家長選一個熟悉的單字，孩子先指圖、猜意思，再按確定鍵聽發音，跟著念一次。
- **國中學生**可以長按下鍵隨機抽字，先遮住中文說出意思，按確定鍵核對，再試著用這個字造句。

共收錄 **1,239 筆詞彙**，包含原始字表的 1,210 筆和另外加入的 29 筆日常 AI 詞彙，例如 chatbot（聊天機器人）和 prompt（提示詞）。每筆都有中英發音，其中 1,235 筆有配圖。are、when、though、although 以文字和語音呈現。

## 電量與休眠

右上角會在電量讀值穩定後顯示百分比。低於 20% 顯示紅色，20% 至 50% 顯示黃色，高於 50% 顯示綠色。

- **自動休眠**　閒置 30 秒後背光降到 1%，從最後一次操作起算滿 3 分鐘後進入深度睡眠。
- **手動休眠**　長按確定鍵後，背光維持 1%，超過 3 分鐘仍會等待按鍵喚醒。
- **喚醒**　按一下上、下或確定鍵，放開後再操作。第一次按鍵用來喚醒，避免誤翻頁或突然播放聲音。

## 安裝到 FoloToy AI Passport

已安裝 VOCA1200 的使用者可直接依照上方步驟操作。以下適用於自行燒錄的 **ESP32-C3、8 MB Flash** 機型。

**首次燒錄會覆寫原廠分區表、程式及部分資料。** 請先核對板型與容量，將原機完整 Flash 備份妥善保存在私人位置。以下指令適用於已確認安全啟動與 Flash 加密均停用的裝置。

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
