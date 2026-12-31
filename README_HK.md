# miniDuo 香港版原型 — GitHub 編譯步驟

呢個目錄係 Wei04827/miniDuo（MIT）嘅香港版原型，目標係 iPad mini 4
（iPadOS 15.8.8）+ Dopamine rootless。未越獄之前，先用 GitHub Actions
證明編譯到。審計同風險見 PROTOTYPE_NOTES.md。

## Vvi 連接 GitHub 之後嘅確實步驟

1. 喺 GitHub 開一個新 repo（例如 `miniduo-hk`）。Public 或 private 都得；
   呢個目錄冇私人資料、密碼或屋企 server 地址。
   （唔建議直接 fork 上游再改，因為原型已經改咗打包方式；開新 repo
   push 呢個目錄最乾淨，LICENSE 同出處已保留。）
2. 喺 Windows 用 GitHub Desktop 或 git，將呢個目錄
   （`miniduo-hk-prototype/` 入面所有檔案，包括 `.github/`）push 去
   repo 嘅 `main` branch。
3. 去 repo 嘅 **Actions** 頁，揀 **Build miniDuo HK prototype**，
   㩒 **Run workflow**（push 去 main 亦會自動行）。
4. 等佢行完（macos-14 runner）。如果紅色失敗，將失敗 log 俾返
   J.A.R.V.I.S.，唔好自己亂改 — 多數係 SDK／linker 問題，睇 log 先知。
5. 成功後喺該次 run 底部下載 artifact **miniduo-hk-prototype**，入面有：
   - `dev.miniduo.hk_0.1.0_iphoneos-arm64_rootless.deb` ← Dopamine 用呢個
   - `dev.miniduo.hk_0.1.0_iphoneos-arm_rootful.deb` ← palera1n 後備
   - 兩個 `.app.zip`（手動 SSH 安裝／檢查用）

## 編譯成功之後先至做嘅嘢（唔好跳步）

1. iPad 先做加密備份（iTunes「加密本機備份」，密碼自己保管，唔好傳俾任何人）。
2. 先傾好越獄路線同風險，確認咗先至 TrollRestore + TrollStore + Dopamine。
3. 越獄後用 Sileo 或 SSH 裝 rootless .deb，逐樣驗證：開唔開到 App、
   天氣（香港）、時鐘、行事曆／提醒／照片權限、控制中心開關
   （最可能失效）、開其他 App。
4. 核心穩定後，先至接日圓頁（jpy-stub.html → Windows 屋企 server
   供應匯率，經 `/var/mobile/Library/miniDuo/config.json` 嘅 pages 加入，
   `stay: true`），或者做原生 JPY 小工具。

## 設定檔

`config.example.json` 係範例（香港座標、server 留空）。真設定放喺
iPad 嘅 `/var/mobile/Library/miniDuo/config.json`，改完重開 App 生效，
唔使重新編譯。屋企 server 只行 LAN http，唔好開出外網。
