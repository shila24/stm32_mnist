# STM32H753ZI Docker開発環境

STM32H753ZIT6マイコン向けのDocker開発環境です。

## 🚀 クイックスタート

### 前提条件

- Docker Desktop (macOS/Windows) または Docker Engine (Linux)
- Git
- st-flash (macOSで書き込みを行う場合)

### セットアップ

```bash
# リポジトリをクローン
git clone --recursive https://github.com/your-org/stm32h753zi-project.git
cd stm32h753zi-project

# 初期化（最初に1回だけ実行）
make init
```

### 開発を始める

```bash
# macOS / CI環境
make dev

# Linux / WSL2（USB書き込み対応）
make dev-linux
```

### ビルドと書き込み

```bash
# ビルド
make build          # リリースビルド
make build-dbg      # デバッグビルド

# 書き込み
make flash          # Linux/WSL2
make flash-host     # macOS（ホスト側のst-flashを使用）
```

## 📁 プロジェクト構造

```
stm32h753zi-project/
├── docker/              # Dockerファイル
├── firmware/            # ファームウェアソースコード
│   ├── app/             # アプリケーション層（HAL非依存）
│   ├── bsp/             # BSP層（ボード依存）
│   ├── nn/              # NN推論コード
│   └── platformio.ini   # PlatformIO設定
├── nn/                  # NN学習環境
│   ├── models/          # 学習済みモデル
│   ├── training/        # 学習スクリプト
│   └── converter/       # TFLite変換ツール
├── sils/                # SILS（シミュレーション）
├── scripts/             # ユーティリティスクリプト
├── versions.yml         # バージョン定義（唯一の真実）
└── Makefile             # コマンドショートカット
```

## 🛠 主なコマンド

| コマンド | 説明 |
|---------|------|
| `make help` | ヘルプ表示 |
| `make init` | 初期セットアップ |
| `make dev` | 開発コンテナ起動（macOS/CI） |
| `make dev-linux` | 開発コンテナ起動（Linux/WSL2） |
| `make build` | リリースビルド |
| `make flash` | 書き込み（Linux/WSL2） |
| `make test` | ユニットテスト |
| `make sils` | SILS実行 |
| `make train` | NN学習 |
| `make convert` | TFLiteモデル変換 |

## ⚠️ OS別の制限事項

| OS | USB書き込み | 対応方法 |
|----|-------------|---------|
| macOS | ❌ 不可 | ホスト側の`st-flash`を使用 |
| Linux | ✅ 可能 | `make dev-linux`を使用 |
| WSL2 | ✅ 可能 | usbipd-win設定後、`make dev-linux`を使用 |
| CI | ❌ 不可 | ビルド・テストのみ |

## 📚 ドキュメント

詳細な手順は `docs/` ディレクトリを参照してください。

## 📝 ライセンス

[Your License Here]
