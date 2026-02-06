# M5Stack USB-Bluetooth Mouse Proxy

M5Stack に接続した USB マウス (またはトラックボール等) を Bluetooth マウスとして他の PC やタブレットに接続するためのブリッジプログラムです。

USB ホストとして USB マウスの入力を受け取り、ESP32 の Bluetooth (BLE) 機能を使ってマウス入力として再送信します。

## 特徴

- **USB to Bluetooth ブリッジ**: 有線の USB マウスを無線化できます。
- **マルチペアリング対応**: 3つの接続スロット (Slot 1-3) を切り替えて、最大3台のデバイスとペアリング情報を使い分けることができます。
- **マウスモード切替**: 接続する USB デバイスやホスト側の仕様に合わせて、3種類のレポート解析モードを切り替えられます。
    - Standard (8-bit): 一般的な互換マウス
    - Offset (Standard + 1 byte offset): 一部の特殊なマウス用
    - Hi-Res (16-bit): 高解像度マウス用
- **ステータス表示**: M5Stack の画面に現在のスロット、USB/BLE 接続状態、モードを表示します。

## 必要なハードウェア

- **M5Stack Core** (Basic / Gray 等)
- **M5Stack USB Module v1.2** (MAX3421E 搭載)
    - デフォルトピン設定: CS=5, INT=35

## 使い方

### ビルドと書き込み

このプロジェクトは Arduino 環境で開発されています。
依存ライブラリの管理やビルドを簡単にするために `build.ps1` スクリプトを用意していますが、**このスクリプトの実行には Windows 環境 (PowerShell) が必要です。**

**必須要件:**
- **Windows OS**
- [Arduino CLI](https://arduino.github.io/arduino-cli/latest/) がインストールされ、PATH が通っていること。

**手順:**

1. リポジトリをクローンまたはダウンロードします。
2. PowerShell で `build.ps1` を実行します。

```powershell
# ビルドのみ
.\build.ps1

# ビルドして書き込み (COMポートは適宜変更してください)
.\build.ps1 -Upload -Port COM3
```

スクリプトが自動的に必要な M5Stack ボード定義やライブラリ (M5Stack, USB Host Shield Library 2.0 等) をインストール・設定してビルドを行います。

### 操作方法

M5Stack のボタン A, B, C を使用して操作します。

- **ボタン A**: Slot 1 に切り替え
- **ボタン B**: Slot 2 に切り替え
- **ボタン C**: Slot 3 に切り替え

**モード切替:**
現在選択中の Slot のボタンをもう一度押すと、マウスの解析モード (Mode) が切り替わります。
(例: 現在 Slot 1 の時に ボタン A を押すと Mode が変わります)

- **Mode 0**: Std (8-bit)
- **Mode 1**: Std (Offset)
- **Mode 2**: Hi-Res (16-bit)

マウスが正しく動作しない場合は、このモードを切り替えて試してください。

## ライセンス

[MIT License](LICENSE)
