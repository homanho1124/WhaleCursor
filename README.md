# WhaleCursor 大肥魚 🐳

A portable 2D desktop cursor companion for Windows. A little blue-haired whale maid follows your pointer rather than replacing the normal system cursor.

Download the latest Windows x64 ZIP from the **Releases** page, extract it, and start `WhaleCursor9D.exe`. Exit an older version first. Right-click the notification-area icon for settings and action previews.

## Features

- Directional pointer companion, natural chase, park, and wander modes.
- Eight compass directions plus a neutral front view, with 126 unique directional artwork poses.
- Three-pose running gait, click, right click, drag, scroll, gentle and hard shakes, system-volume changes, foreground app changes, sleep and wake.
- Adjustable size, follow distance, opacity, and 30/60 FPS tracking.
- No network connection, installer, cursor replacement, or keyboard interception. Windows master-volume scalar and foreground process ID are used only to trigger local reactions.

## 動作與使用方法

大肥魚係 Windows 桌面滑鼠伴侶，會隨游標方向移動，有八個方向加正面造型。支援左／右鍵、拖拉、滾輪、輕晃開心、大力晃動暈低、音量變化、切換 App、睡覺及醒來。下載 Releases 嘅 ZIP，解壓後直接開 EXE。右鍵通知區圖示可以調整活動模式、大小、跟隨距離、透明度及預覽各種動作。

<details>
<summary>View all 126 direction and action poses / 動作圖鑑</summary>

![Nine-direction action sheet](docs/actions.png)

</details>

## Build and test

See [build instructions](src/BUILD.md). The source contains the original directional art sheets, asset packaging code, native C++17 motion/rendering engine and deterministic motion/gesture tests.

## Inspiration and acknowledgements / 參考專案

- [brocketdesign/cat-cursor](https://github.com/brocketdesign/cat-cursor) — interaction and directional pointer-following reference (no upstream license identified in the referenced checkout; not redistributed).
- [snowmanwa/CatCursor-Windows-rust](https://github.com/snowmanwa/CatCursor-Windows-rust) — Windows/Rust cursor companion and directional damping reference; MIT notice in [LICENSE-chasepaw.txt](LICENSE-chasepaw.txt).
- [0dusk0/paopao-cursor](https://github.com/0dusk0/paopao-cursor) — MIT-licensed natural pursuit controller, adapted into the C++ chase mode; original notice in [LICENSE-paopao.txt](LICENSE-paopao.txt).

WhaleCursor has its own artwork and implementation and is not an official build of any of the above projects. The third-party notices apply to the referenced or adapted MIT-licensed portions. No additional license grant for the original artwork or code is implied.
