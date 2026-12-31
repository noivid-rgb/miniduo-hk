# 伺服器格式

miniDuo 用 `config.json` 的 `server` 當開頭去要資料。全部是 JSON，少哪個就少哪一塊，不會當掉。`server/demo_server.py` 是照這份寫的完整範例。

## 密碼（可以不做）

- 除了 `/api/state`，沒登入的請求回 `401`，App 會跳出輸入密碼
- App 送 `POST /unlock`，內容 `key=<密碼>`（表單格式）。對了回 200 或 303，並給一個名叫 `desk` 的 cookie
- iOS 12 的網頁元件不送有 `SameSite` 的 cookie，App 會自己抄一份過去；cookie 名稱一定要是 `desk`

## 讀取（GET）

| 路徑 | 回傳 |
|---|---|
| `/api/state` | `source`、`title`、`artist`、`cover`（`/` 開頭或完整網址）、`playing`、`idle`。每 5 秒問一次 |
| `/api/ctl` | `vol`（0–100）、`muted`。每 15 秒問一次，控制中心開著時 5 秒 |
| `/api/news` | `market`: `[{name, pct}]`、`stories`: `[{title}]`，各取前三個。每 5 分鐘 |
| `/api/devices` | `items`: `[{id, name, ok, bat, ac, note, short, host}]`，取前三個。`bat` 是電量，`ac` 是有沒有接電，沒有電池的用 `short` 放短字；伺服器自己那台標 `host: true` |
| `/api/usage` | `t`（資料時間，Unix 秒）、`items`: `[{name, color, short: {pct, at}, week: {pct, at}}]`，取前兩個。`short` 是 5 小時額度，`week` 是每週，`at` 是重置時間 |
| `/api/wall` | `cards`: `[{id, title, cat, date, imgs, body}]`。`cat` 是剪輯、動態、平面、攝影、手作；`body` 用 `## 標題` 和 `- 條列`；`date` 是 `YYYY-MM-DD` |
| `/api/wall/<檔名>` | 圖片。App 會永久存著，圖換了檔名就要換 |
| `/`、`pages` 裡的路徑 | 一般網頁 |

## 控制（POST）

`/api/ctl?vol=35`、`/api/lamp?toggle=1`、`/api/prev`、`/api/next`、`/api/toggle`、`/api/scene?name=movie|work|sleep`。成功回 200。

## 自己的網頁

- 右緣 104 點是返回鍵和狀態環。網頁有 `<meta name="miniduo">` 就由自己讓開；沒有的話 App 會加右邊界
- App 裡打開時 `<html>` 會多一個 `miniduo` class
- 叫 iPad 播 Apple Music（iPad 要登入訂閱帳號）：

```js
webkit.messageHandlers.solo.postMessage({ ids: ["歌曲編號"], title: "歌名", mode: "play" })  // play、next、append
```

結果會呼叫網頁裡的 `toast(文字)`，有寫才會叫。

## 行程檔

放在 iPad 的 `/var/mobile/Library/miniDuo/events.json`。有這個檔案時行事曆只能看，沒有就用 iPad 自己的行事曆，可以新增和修改。

```json
{ "at": 1767225600, "ev": [ { "t": "標題", "loc": "地點", "note": "", "cal": "行事曆名稱", "all": false, "s": 1767232800, "e": 1767236400, "col": 689407 } ] }
```

時間都是 Unix 秒；`col` 是十進位的 RGB；`at` 是這份資料什麼時候抓的，超過一小時會標出來。

## Spotify 頁（要自己接 Spotify Web API）

iPad 上的 Spotify App 負責出聲，伺服器負責查資料和下指令。路徑都在 `/api/sp/` 底下，出錯時回 `{ "error": "給人看的話" }`。

一首歌：`{id, title, artist, album, cover, duration}`。專輯、歌手、播放清單：`{id, title, artist, cover, count}`。

| 路徑 | 回傳或作用 |
|---|---|
| `home` | `recent`、`artists`、`tracks` |
| `library?kind=playlists\|tracks\|albums\|artists&next=` | `items`、`next`（下一頁的記號，沒有就空字串） |
| `search?kind=track\|album\|artist\|playlist&q=&next=` | 同上 |
| `album?id=`、`playlist?id=`、`artist?id=` | `title`、`cover`、`tracks`、`next`；歌手另有 `name`、`albums`；看不到內容的清單給 `locked: true` |
| `now` | 一首歌的欄位，加 `playing`、`progress`、`duration`（毫秒）、`device`、`shuffle`、`repeat` |
| `queue` | `tracks` |
| POST `play?ids=…` 或 `play?ctx=album\|playlist&cid=…&first=…` | 播放 |
| POST `toggle?v=0\|1`、`next`、`previous`、`seek?v=毫秒`、`shuffle?v=`、`repeat?v=` | 控制 |

範例伺服器只回假資料，不會真的播放。

## 快捷鍵頁（Mac 接線）

App 在 iPad 的 `127.0.0.1:8799` 等連線，只有從 USB 轉過來的連得到。每則訊息是一行 JSON，Mac 端程式沒有附在這裡。

- 連上後 iPad 先送一行 `miniDuo`
- Mac → iPad：`{"apps":[{"b":"軟體代號","n":"名稱","i":"PNG 的 base64","buttons":[{"t":"名稱","k":"按鍵說明","i":"圖示"}]}]}`，每個軟體最多 20 顆
- Mac → iPad：`{"front":"目前軟體","running":["…"],"trusted":true}`；每 2 秒送 `{"ping":1}`，7 秒沒收到就當成拔線
- iPad → Mac：`{"b":"軟體","go":1}` 切過去、`{"b":"軟體","press":0}` 按第幾顆
