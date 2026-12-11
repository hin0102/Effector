# SFiサウンド(PC アプリ)

エフェクタ(Raspberry Pi 4)からシリアルで届く音を、録って・重ねて・保存して遊ぶ Windows アプリ。
設計は `01_要件定義/`、`02_基本設計書/`、`03_詳細設計書/` を参照。

いまは **通信の試作**(詳細設計書 その 1)の分だけが入っている。

| 中身 | 場所 |
|---|---|
| パケットの決まり(Pi と共有) | `../../app/effector/link/sfi_protocol.*` |
| COM ポート(A-02) | `src/serial_port.*` |
| 受信(A-03) | `src/receiver.*` |
| 試作ツール sfi_probe | `tools/sfi_probe.cpp` |
| 試験 | `test/`、`../../app/effector/link/test/` |

## ビルド(Windows)

Visual Studio 2022 以降と CMake 3.20 以降。

```bat
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release
```

## 通信を確かめる(T-02)

1. エフェクタの `app/effector/Makefile` で `#DEFINE += -DLINK_TEST_TONE` の `#` を外してビルドし、SD カードに入れる(1kHz の試験音を送る)。
2. `cmdline.txt` から `logdev=ttyS1` を外す(シリアルは音声転送の専用)。
3. TTL-232R-3V3 を Pi につなぐ。送りと受けは交差させる。赤(5V)はつながない。線は 20cm 以下。
   - 黒(GND)→ Pi の GND(6 番ピン)
   - 橙(TXD)→ Pi の GPIO15 / RXD(10 番ピン)
   - 黄(RXD)→ Pi の GPIO14 / TXD(8 番ピン)
4. 次を実行する。

```bat
build\Release\sfi_probe --list
build\Release\sfi_probe COM5 10 out.wav
```

目安:AUDIO が 1 秒あたり 375 前後、抜け・CRC エラーが 0、`out.wav` がきれいな 1kHz。

### FTDI の待ち時間

FTDI のドライバは、初期設定では 16 ミリ秒ためてから PC に渡すため、表示がかくつく。
デバイスマネージャ → ポート(COM と LPT)→ USB Serial Port のプロパティ → ポートの設定 → 詳細設定 →
「待ち時間(msec)」を **2** にする。

## Linux・WSL で使うとき(開発用)

作品は Windows 用だが、開発用に Linux でもビルド・実行できる。

- ケーブルを挿すと `/dev/ttyUSB0` として出る(`sfi_probe --list` に出る)。出なければ `dmesg | tail` で `ftdi_sio` を確かめる。
- 開けないときは、自分をグループ dialout に入れてログインし直す。

```bash
sudo usermod -aG dialout $USER
```

- **WSL2** では、Windows に挿した USB はそのままでは Linux から見えない。Windows の PowerShell(管理者)で usbipd-win を入れて WSL につなぐ。

```powershell
winget install usbipd
usbipd list
usbipd bind --busid 1-4
usbipd attach --wsl --busid 1-4
```

  (`1-4` は `usbipd list` で FTDI の行に出る番号)。WSL を使わず、Windows 用にビルドした `sfi_probe.exe` で `COM5` などを開いてもよい。

## 開発用:Pi なしで試す(Linux・macOS)

`serial_port` には開発用の POSIX 版もある。`sfi_fakepi` はエフェクタと同じ `Link` で
擬似端末にパケットを送るので、Pi なしで受信側を試せる。

```bash
cmake -S . -B build && cmake --build build -j
./build/sfi_fakepi 30            # 擬似端末の名前(例 /dev/pts/3)が出る
./build/sfi_probe /dev/pts/3 10 out.wav
```
