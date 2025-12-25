# Docker入門ガイド - STM32開発環境編

このドキュメントでは、Dockerの基本概念とこのプロジェクトでの使い方を解説します。
Makefile や YAML ファイルを書けなくても、この環境を使えるようになることを目標としています。

---

## 目次

1. [Dockerとは何か](#1-dockerとは何か)
2. [なぜDockerを使うのか](#2-なぜdockerを使うのか)
3. [基本概念の理解](#3-基本概念の理解)
4. [このプロジェクトでの使い方](#4-このプロジェクトでの使い方)
5. [OS別セットアップ手順](#5-os別セットアップ手順)
6. [トラブルシューティング](#6-トラブルシューティング)

---

## 1. Dockerとは何か

### 一言で言うと
Dockerは「どのパソコンでも同じ環境を再現できる」技術です。

### 身近な例えで理解する

**料理のレシピに例えると：**

| 従来の開発 | Docker開発 |
|-----------|-----------|
| 「必要な材料を自分で揃えてね」 | 「材料も調理器具も全部セットで届くよ」 |
| 人によって結果が変わる | 誰が作っても同じものができる |
| 環境構築に数時間〜数日 | コマンド1つで数分 |

**引っ越しに例えると：**

| 従来の開発 | Docker開発 |
|-----------|-----------|
| 新居に家具を1つずつ運ぶ | コンテナごと引っ越し |
| 設置に時間がかかる | 置いたらすぐ使える |

### 技術的には

Dockerは「コンテナ」という隔離された実行環境を提供します。
コンテナの中には、OS、ツール、ライブラリがすべて含まれています。

```
┌─────────────────────────────────────────┐
│             あなたのPC                    │
│  ┌─────────────────────────────────┐    │
│  │      Docker Desktop              │    │
│  │  ┌───────────┐ ┌───────────┐    │    │
│  │  │ コンテナA  │ │ コンテナB  │    │    │
│  │  │ Ubuntu    │ │ Ubuntu    │    │    │
│  │  │ ARM GCC   │ │ Python    │    │    │
│  │  │ PlatformIO│ │ TensorFlow│    │    │
│  │  └───────────┘ └───────────┘    │    │
│  └─────────────────────────────────┘    │
└─────────────────────────────────────────┘
```

---

## 2. なぜDockerを使うのか

### 問題：「自分の環境では動くんだけど...」

開発でよくある問題：
- 「Aさんのパソコンでは動くけど、Bさんのでは動かない」
- 「半年前のコードがビルドできなくなった」
- 「新人が環境構築で1週間ハマった」

### 解決：環境ごとパッケージ化

Dockerを使うと：
- **再現性**: 誰のPCでも同じ環境
- **バージョン固定**: ツールのバージョンを明示的に管理
- **隔離**: プロジェクトごとに独立した環境

### このプロジェクトでのメリット

| 従来の方法 | このプロジェクト |
|-----------|-----------------|
| ARM GCCを手動インストール | 最初から入っている |
| PlatformIOの設定に悩む | 設定済み |
| macOS/Windows/Linuxで手順が違う | 全部同じ |
| 「去年のバージョンが必要」で困る | versions.ymlで管理 |

---

## 3. 基本概念の理解

### 3つの重要な概念

| 概念 | 説明 | 例え |
|-----|------|------|
| **イメージ (Image)** | 環境の設計図 | 料理のレシピ |
| **コンテナ (Container)** | イメージから作った実行環境 | 出来上がった料理 |
| **ボリューム (Volume)** | データの保存場所 | 冷蔵庫（コンテナを消しても残る） |

### イメージとコンテナの関係

```
Dockerfile    →  イメージ  →  コンテナ
（設計書）       （型）       （実体）

class Animal  →  Animal  →  myDog = new Animal()
（クラス定義）    （クラス）    （インスタンス）
```

### このプロジェクトのファイル構成

```
docker/
├── Dockerfile.dev     ← 開発用イメージの設計書
├── Dockerfile.build   ← ビルド専用イメージの設計書
├── Dockerfile.test    ← テスト用イメージの設計書
└── Dockerfile.train   ← NN学習用イメージの設計書

docker-compose.yml     ← 複数コンテナの設定ファイル
docker-compose.linux.yml  ← Linux用の追加設定
```

### Docker Composeとは

複数のコンテナを一括管理するツールです。

**Composeがない場合：**
```bash
# 毎回長いコマンドを打つ
docker run -v $(pwd):/workspace -w /workspace/firmware \
    --env-file versions.env stm32-dev bash
```

**Composeがある場合：**
```bash
# 短いコマンドで済む
docker compose run --rm dev bash
```

---

## 4. このプロジェクトでの使い方

### 最初にやること（1回だけ）

```bash
# リポジトリをクローン
git clone --recursive https://github.com/your-org/stm32h753zi-project.git
cd stm32h753zi-project

# 初期化（これ1つで全部やってくれる）
make init
```

`make init` が内部でやっていること：
1. サブモジュール（TFLite-Microなど）の取得
2. バージョン設定ファイルの生成
3. 環境変数ファイルのコピー
4. Dockerイメージのビルド

### 日常の開発作業

#### 開発を始める

```bash
# macOSの場合
make dev

# Linux/WSL2の場合
make dev-linux
```

これでコンテナの中に入ります。プロンプトが変わったら成功です：

```bash
# ホスト側（自分のPC）
user@macbook:~/project$ make dev

# コンテナ内
root@container:/workspace/firmware#
```

#### ビルドする

```bash
# コンテナ内で
pio run -e debug    # デバッグビルド
pio run -e release  # リリースビルド

# または、ホスト側から直接
make build          # リリースビルド
make build-dbg      # デバッグビルド
```

#### 書き込み（フラッシュ）

```bash
# Linux/WSL2の場合（コンテナ内から）
pio run -e release -t upload

# macOSの場合（ホスト側から）
make flash-host
```

#### テストを実行

```bash
make test    # ユニットテスト
make sils    # SILS（シミュレーション）
```

### コンテナの終了

```bash
# コンテナ内で
exit

# または Ctrl+D
```

---

## 5. OS別セットアップ手順

### macOS

#### 1. 必要なソフトウェアをインストール

```bash
# Homebrewがなければインストール
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"

# Docker Desktopをインストール
brew install --cask docker

# ST-Link（書き込みツール）をインストール
brew install stlink

# yq（YAML処理ツール）- オプション
brew install yq
```

#### 2. Docker Desktopを起動

1. アプリケーションフォルダからDocker Desktopを起動
2. メニューバーにクジラアイコンが出るまで待つ
3. クジラが動いていたら起動中、静止したら準備完了

#### 3. プロジェクトをセットアップ

```bash
git clone --recursive https://github.com/your-org/stm32h753zi-project.git
cd stm32h753zi-project
make init
```

#### macOSの制限事項

⚠️ **重要**: macOSではDockerコンテナからUSBデバイスにアクセスできません。

| 作業 | 方法 |
|-----|------|
| ビルド | `make dev` → コンテナ内で `pio run` |
| 書き込み | `make flash-host`（ホスト側のst-flashを使用） |
| デバッグ | ホスト側でOpenOCDを起動 |

### Windows (WSL2)

#### 1. WSL2をインストール

PowerShellを管理者権限で開いて：
```powershell
wsl --install
```

再起動後、Ubuntuを設定。

#### 2. Docker Desktopをインストール

1. [Docker Desktop for Windows](https://www.docker.com/products/docker-desktop/)をダウンロード
2. インストーラーを実行
3. 「Use WSL 2 instead of Hyper-V」にチェック
4. インストール完了後、Docker Desktopを起動

#### 3. usbipd-win（USB転送ツール）をインストール

USB書き込みを行う場合のみ必要：

```powershell
# PowerShellで（管理者権限）
winget install usbipd
```

#### 4. WSL2内でセットアップ

```bash
# WSL2のターミナルで
git clone --recursive https://github.com/your-org/stm32h753zi-project.git
cd stm32h753zi-project
make init
```

#### 5. USB書き込みの準備（オプション）

```powershell
# PowerShellで、ST-Linkを接続した状態で
usbipd list                    # デバイス一覧を確認
usbipd bind --busid <BUSID>    # バインド
usbipd attach --wsl --busid <BUSID>  # WSL2にアタッチ
```

### Linux (Ubuntu/Debian)

#### 1. Dockerをインストール

```bash
# Docker Engineをインストール
curl -fsSL https://get.docker.com | sh

# 現在のユーザーをdockerグループに追加
sudo usermod -aG docker $USER

# グループを反映（再ログインでも可）
newgrp docker

# 動作確認
docker --version
```

#### 2. udevルールを設定（USB書き込み用）

```bash
# ST-Link用のルールを追加
sudo tee /etc/udev/rules.d/99-stlink.rules << 'EOF'
ATTRS{idVendor}=="0483", ATTRS{idProduct}=="3748", MODE="0666", GROUP="plugdev"
ATTRS{idVendor}=="0483", ATTRS{idProduct}=="374b", MODE="0666", GROUP="plugdev"
ATTRS{idVendor}=="0483", ATTRS{idProduct}=="374f", MODE="0666", GROUP="plugdev"
EOF

# ルールを反映
sudo udevadm control --reload-rules

# ユーザーをグループに追加
sudo usermod -aG plugdev,dialout $USER
```

#### 3. プロジェクトをセットアップ

```bash
git clone --recursive https://github.com/your-org/stm32h753zi-project.git
cd stm32h753zi-project
make init
```

---

## 6. トラブルシューティング

### よくあるエラーと対処法

#### 「Cannot connect to the Docker daemon」

**原因**: Docker Desktopが起動していない

**対処**:
- macOS/Windows: Docker Desktopを起動
- Linux: `sudo systemctl start docker`

#### 「permission denied while trying to connect to the Docker daemon socket」

**原因**: ユーザーがdockerグループに入っていない

**対処**:
```bash
sudo usermod -aG docker $USER
newgrp docker  # または再ログイン
```

#### 「no space left on device」

**原因**: Dockerのキャッシュが溜まっている

**対処**:
```bash
# 未使用のイメージ・コンテナを削除
docker system prune -a

# それでもダメなら
docker volume prune
```

#### 「firmware.bin not found」（書き込み時）

**原因**: ビルドしていない

**対処**:
```bash
make build  # まずビルド
make flash-host  # それから書き込み
```

#### 「USB device not found」（Linux/WSL2）

**原因**: udevルールの設定不足、またはデバイス未接続

**対処**:
1. ST-Linkが接続されているか確認
2. `lsusb` でデバイスが見えるか確認
3. udevルールを再確認
4. WSL2の場合は `usbipd attach` を実行

### 状態を確認するコマンド

```bash
# Dockerの状態確認
docker info

# コンテナ一覧
docker ps -a

# イメージ一覧
docker images

# バージョン確認
make check-versions
```

### 完全にやり直したい場合

```bash
# コンテナとボリュームを全削除
make clean-all

# イメージも削除して再ビルド
docker system prune -a
make init
```

---

## 付録：用語集

| 用語 | 説明 |
|-----|------|
| Docker Desktop | macOS/Windows用のDockerアプリケーション |
| Docker Engine | Linux用のDockerランタイム |
| Dockerfile | イメージの設計書（テキストファイル） |
| docker-compose.yml | 複数コンテナの構成定義ファイル |
| コンテナ | 隔離された実行環境 |
| イメージ | コンテナの元となるテンプレート |
| ボリューム | データ永続化のための仮想ディスク |
| マウント | ホストのフォルダをコンテナ内で見えるようにすること |
| PlatformIO | 組み込み開発のためのビルドツール |
| ST-Link | STM32マイコンの書き込み/デバッグ器 |

---

## まとめ

このプロジェクトでは、以下のコマンドだけ覚えればOKです：

```bash
make init              # 最初に1回（フルセットアップ）
make init-env          # 環境変数ファイルのみ作成
make docker-build-dev  # devコンテナのみビルド
make docker-build-all  # 全コンテナビルド
make dev               # 開発開始（macOS/CI）
make dev-linux         # 開発開始（Linux/WSL2）
make dev-up            # コンテナをバックグラウンド起動
make dev-attach        # 起動中のコンテナに接続
make dev-down          # コンテナを停止
make build             # ビルド
make flash-host        # 書き込み（macOS）
make flash             # 書き込み（Linux/WSL2）
make test              # テスト
```

Makefile や docker-compose.yml の中身を理解していなくても、これらのコマンドで開発を進められます。

### ARM64（Apple Silicon）対応

このプロジェクトはARM64環境（Apple Silicon Mac）でも動作します。
Dockerfile.devでシステムのARM GCCをPlatformIOが使用するように設定されています。
