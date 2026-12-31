# miniDuo

Turn a jailbroken iPad mini 2 (iOS 12) into a desk console: a launcher with widgets, a control center, a second display for your Mac, and hooks for your own home server. It is a standalone app, not a SpringBoard tweak. Plain Objective‑C, no Xcode project, no dependencies. The interface is in Traditional Chinese.

把越獄的 iPad mini 2（iOS 12）變成桌上主控台：小工具主畫面、控制中心、Mac 副螢幕，還能接自己家裡的伺服器。純 Objective‑C，不用 Xcode 專案，沒有外部套件。

![主畫面](https://raw.githubusercontent.com/Wei04827/miniDuo/3834dd333281c2c03d5c7e8cf96dba8ead1639ae/docs/images/home.jpg)

| | |
|---|---|
| ![-1 頁](https://raw.githubusercontent.com/Wei04827/miniDuo/3834dd333281c2c03d5c7e8cf96dba8ead1639ae/docs/images/left.jpg) | ![小工具圖庫](https://raw.githubusercontent.com/Wei04827/miniDuo/3834dd333281c2c03d5c7e8cf96dba8ead1639ae/docs/images/gallery.jpg) |
| ![天氣](https://raw.githubusercontent.com/Wei04827/miniDuo/3834dd333281c2c03d5c7e8cf96dba8ead1639ae/docs/images/weather.jpg) | ![行事曆](https://raw.githubusercontent.com/Wei04827/miniDuo/3834dd333281c2c03d5c7e8cf96dba8ead1639ae/docs/images/calendar.jpg) |
| ![靈感庫](https://raw.githubusercontent.com/Wei04827/miniDuo/3834dd333281c2c03d5c7e8cf96dba8ead1639ae/docs/images/wall.jpg) | ![自己的網頁](https://raw.githubusercontent.com/Wei04827/miniDuo/3834dd333281c2c03d5c7e8cf96dba8ead1639ae/docs/images/panel.jpg) |

截圖裡的行程、歌曲、設備都是假資料。

## 先看這裡

- **這是獨立的 App，不是 SpringBoard 外掛。** 它不會改 iPad 原本的主畫面，也不會注入系統。改 SpringBoard 的做法一出錯，整台的主畫面會跟著當掉；miniDuo 自己當掉，通常只會關掉它自己，回到原本的主畫面。
- **一定要越獄。** App 裝在 `/Applications`，用了系統私有介面和特殊權限，不能上架，也不能用一般簽名安裝。
- **只在一台機器上跑過**：iPad mini 2（iPad4,4）、iOS 12.5.8、Chimera 越獄。版面寫死 1024×768 點，其他尺寸的 iPad 會跑版。
- **建議裝 OpenSSH**，讓電腦直接操作 iPad：安裝和更新 App、換設定檔、看當機紀錄都不用碰 iPad。下面的安裝腳本就是靠它。平常使用 miniDuo 不需要開著。
- 越獄和改系統有風險，請先備份。

## 功能

- 主畫面：兩頁並排，圖示和小工具在同一個格子裡拖動、疊放，最多六頁；往右滑是 -1 頁，往左滑到底是 App 資料庫
- 小工具：天氣、降雨與空氣、行事曆、月曆、提醒事項、照片、時鐘、電池、日期倒數、設備狀態、用量、靈感庫、正在播放、今日、家。資料太久沒更新會標出是幾點的
- 控制中心：從右上角往下滑。飛航、Wi‑Fi、藍牙、勿擾、亮度、音量、掃 QR Code
- 內建頁面：行事曆、提醒事項、照片、檔案、瀏覽器、天氣、大時鐘
- 副螢幕：接收 Mac 上 [OpenDisplay](https://github.com/peetzweg/opendisplay) 的畫面，USB 或 Wi‑Fi
- 接自己的伺服器：音量、檯燈、情境、正在播放、新聞、任何網頁

沒有伺服器也能用，只是「正在播放」「今日」「家」這幾塊會顯示連不到。

## 安裝

需要：Mac、Xcode 命令列工具、還能編 arm64 iOS 12 的 iPhoneOS SDK（開發時用 15.6）、iPad 上有 OpenSSH。

```sh
cp config.example.json config.json     # 改成自己的伺服器位址和城市；沒有伺服器就把 server 留空
SDK=~/path/to/iPhoneOS15.6.sdk ./build_and_install.sh                                  # 只編譯
SDK=~/path/to/iPhoneOS15.6.sdk IPAD_HOST=root@<iPad 的 IP> ./build_and_install.sh --install
```

SSH 要用特定金鑰就加 `SSH_KEY=~/.ssh/<金鑰>`。越獄後請馬上改掉 `root` 和 `mobile` 的預設密碼。

### config.json

| 欄位 | 內容 |
|---|---|
| `server` | 伺服器位址，例如 `http://192.0.2.10:8787`。留空就只用本機功能 |
| `city`、`lat`、`lon` | 抓不到定位時，天氣用的地點 |
| `pages` | 主畫面上要放的網頁：`title`、`path`、`glyph`（panel、remote、music、ball、chart、flag、cloud）、`color`；`stay` 設 `true` 就不會在閒置十分鐘後自動回主畫面 |

之後要改，把新的檔案放到 iPad 的 `/var/mobile/Library/miniDuo/config.json`，重開 App 就生效，不用重新編譯。

## 先用假資料試

```sh
python3 server/demo_server.py                  # 只用 Python 標準函式庫
python3 server/make_events.py > events.json    # 假的行程檔，傳到 iPad 的 /var/mobile/Library/miniDuo/events.json
```

- 要接自己的設備：照 [docs/API.md](docs/API.md) 的格式改 `demo_server.py`
- 想知道為什麼這樣做、踩過哪些坑：[docs/GUIDE.md](docs/GUIDE.md)

伺服器走 http，沒有加密，只適合放在自己家裡的網路，不要直接開到外網。

## 相關專案

[影音盒 TV Box](https://github.com/Wei04827/tv-box)：把接電視的舊 Mac 變成看片機，手機當遙控器。兩個專案各自獨立，不用一起裝。

## 授權

程式碼 MIT。`LegacyDisplay/` 是 [opendisplay-legacy-ios](https://github.com/shuft/opendisplay-legacy-ios) 的連線核心，MIT，授權在該資料夾。`icons/` 的圖都是自己畫的，原稿在 `icons/src/`。

天氣資料來自 [Open‑Meteo](https://open-meteo.com/)。miniDuo 跟 Apple、Spotify 和上面提到的其他專案沒有關係；截圖裡其他 App 的圖示屬於各自的公司，程式是在執行時從 iPad 讀出來的，沒有附在這裡。
