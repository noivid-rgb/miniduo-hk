# miniDuo 香港版原型 — 審計同改動筆記

目標機：iPad mini 4（128GB、iPadOS 15.8.8、未越獄）。路線：先喺 GitHub Actions
（macOS runner）編譯證明行得通，之後先至 Dopamine rootless 越獄裝機。
**呢份原型未編譯過** — 本機只做咗文字審計同靜態檢查，唔可以聲稱編譯成功。

上游：Wei04827/miniDuo（MIT，LICENSE 已保留；LegacyDisplay/ 另有自己嘅 MIT）。
上游只喺 iPad mini 2 / iOS 12.5.8 / Chimera 實測過。

## 審計結果

### 硬編碼路徑
- 資料／設定目錄：`/var/mobile/Library/miniDuo`（`SoloConfig.h:3` kDataDir、
  `SoloPages.h:83` events.json）。呢個係真實用戶目錄，rootless（/var/jb）同
  rootful 都一樣，唔使改；.deb postinst 會預先建立並 chown mobile。
- App 本體安裝位置：上游寫死 `/Applications`（只喺 `build_and_install.sh`
  安裝步驟，程式碼本身冇寫死）。原型改為打包時決定：rootless →
  `/var/jb/Applications`，rootful → `/Applications`。
- 私有 framework 以絕對路徑 dlopen：`/System/Library/PrivateFrameworks/…`
  （`SoloControl.h:6-8`、`miniDuo.m:52-53`）。系統路徑喺 rootless 不變。
- 快取用 NSCachesDirectory（`SoloInspo.h:8`），跟 container 走，冇問題。

### 私有 API（全部 runtime 查 class/selector，編譯唔會爆，實機先知死活）
- 控制中心開關 `SoloControl.h:13-45`：RadiosPreferences（飛航）、
  BluetoothManager（藍牙）、MobileWiFi C API（Wi-Fi，dlsym）、
  DNDStateService / DNDModeAssertionService（勿擾，仲要借用系統控制中心
  嘅 client identifier）、AVSystemController（音量）。全部係 iOS 12 實測；
  iPadOS 15 嘅 class/selector/entitlement 要求好可能唔同，係最大風險。
- 開其他 App / 保活：LSApplicationWorkspace（`miniDuo.m:31`、
  `SoloLibrary.h:10`）、FBSSystemService + BKSProcessAssertion
  （`miniDuo.m:52-68`，Spotify 保活）。
- 好彩嘅係：呢啲 call 大多有 respondsToSelector 檢查，失效時多數係
  「開關㩒唔郁」而唔係即刻 crash — 但未實測，唔保證。

### Entitlements / 簽名
- `entitlements.plist`：platform-application、no-container、
  frontboard/backboard launchapplications、wifi.manager-access、
  bluetooth.system、SCPreferences/SCDynamicStore 寫入、勿擾四項
  private client-identifiers。上游用 adhoc codesign；rootless
  （Dopamine）改用 `ldid -S entitlements.plist`，CI 已咁做。
- 呢啲 entitlement 喺 15.8.8 會唔會被 AMFI 接受，要裝機先知。

### Deployment target / arch
- 上游：`-target arm64-apple-ios12.0`、Info.plist MinimumOSVersion 12.0。
- 原型：`arm64-apple-ios15.0`、MinimumOSVersion 15.0（mini 4 上限 15.8.8，
  唔使再照顧 iOS 12；新 Xcode SDK 亦逐步放棄舊 target）。
- 版面寫死 1024×768 點（多處），同 mini 4 橫向邏輯解像度一致，唔使改。

### iOS 15 SDK 編譯風險（file:line）
- `SoloPages.h:5` MobileCoreServices — iOS 14 起 deprecated，macos-14
  runner 嘅 SDK 仍有；workflow 因此 pin macos-14，唔用 macos-latest。
  `miniDuo.m:2363` kUTTypeImage/kUTTypeMovie 同屬此類（deprecated，
  預期只係 warning）。
- `SoloControl.h:111` `statusBarOrientation` — iOS 13 起 deprecated，
  預期 warning，唔係 error。
- `SoloPlace.h:31,37` `[CLLocationManager authorizationStatus]` class
  method — iOS 14 起 deprecated，預期 warning。
- `SoloPages.h:288`、`SoloWidgets.h:137`
  `PHPhotoLibrary requestAuthorization:` 舊版 handler — deprecated，
  預期 warning；注意 iOS 14+ 有「有限照片」權限，行為可能同 iOS 12 唔同。
- 冇搵到 UIWebView / UIAlertView / NSURLConnection / AssetsLibrary
  呢類已移除 API。WebKit、EventKit、Photos 等都係現行 framework。
- 上游話開發時用 iPhoneOS 15.6 SDK 編 arm64 iOS 12，所以程式碼本身
  應該喺較新 SDK 編到；但 target 改 15.0 + 新 linker 仍可能有新 warning
  甚至 error，要等 CI 第一次 run 先知。

## 今次改咗咩（最小、唔影響編譯嘅改動）

1. 香港本地化：
   - 天氣預設地點台北 → 香港（22.32, 114.17）：`SoloPlace.h`、
     `config.example.json`（server 留空，唔附任何私人地址）。
   - 時鐘小工具標籤「台北」→「香港」：`SoloWidgets.h`。
   - 所有 `zh_TW` locale → `zh_HK`（miniDuo.m、SoloWidgets.h、
     SoloPages.h、SoloDays.h、SoloPlace.h、Info.plist）。
   - Info.plist 定位權限說明改廣東話「顯示你所在城市嘅天氣」；
     MinimumOSVersion 12.0 → 15.0。
   - 程式碼／設定檔已冇台北座標同 zh_TW 殘留（grep 驗證）。
2. Rootless 打包：`scripts/build-ci.sh [rootless|rootful]`、
   `packaging/DEBIAN/{control,postinst,prerm}`。rootless .deb
   （iphoneos-arm64）裝去 `/var/jb/Applications`；rootful .deb
   （iphoneos-arm）裝去 `/Applications` 做後備。兩者都附 .app zip。
   簽名改 ldid + entitlements。
3. GitHub Actions：`.github/workflows/build.yml` — macos-14、揀最新
   Xcode、brew 裝 ldid/dpkg、編兩個模式、上傳 artifacts。
   Workflow 冇任何私人資料、密碼、屋企 server 地址。
4. 日圓頁 stub：`jpy-stub.html`（未接駁、冇即時匯率）— 100円 = HK$
   大字、來源／更新時間欄、常用金額表、手動匯率計算機。下一步先至
   由 Windows 屋企 server 供應真匯率，再經 config.json pages 加入，
   或者核心穩定後做原生小工具。

## 未證明嘅嘢（要實機／CI 先知）
- CI 能否一次編譯成功（尤其 MobileCoreServices、linker、ldid）。
- 私有 API 喺 15.8.8 仲存唔存在：控制中心開關最危險，其次開 App、
  Spotify 保活、勿擾。
- Entitlements 喺 Dopamine rootless 會唔會被接受、App 能否以
  platform-application 身份喺 /var/jb/Applications 啟動。
- 權限彈窗（定位／行事曆／照片／相機）喺 iOS 15 嘅實際行為。
- 長時間開住嘅穩定性、耗電、燒屏防護（上游有閒置回主畫面邏輯，
  15.8.8 上未驗證）。

## 下一步（GitHub 連接後）
見 README_HK.md。簡單講：開 repo → push 呢個目錄 → Actions 手動
run「Build miniDuo HK prototype」→ 下載 artifact 入面嘅 rootless .deb。
編譯成功先至再傾越獄，唔好調轉次序。
